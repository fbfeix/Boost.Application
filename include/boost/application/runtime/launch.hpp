// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_LAUNCH_HPP
#define APPLICATION_LAUNCH_HPP

#include "auto_handler.hpp"
#include "config.hpp"
#include "detect.hpp"
#include "platform.hpp"
#include "single_instance.hpp"
#include "termination.hpp"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>

namespace boost::application {

struct server_mode_t {
    explicit constexpr server_mode_t() = default;
};

inline constexpr server_mode_t server{};

struct launch_config {
    std::filesystem::path instance_lock;
    std::filesystem::path config_file;
    config_format format = config_format::ini;
    std::string config_text;
};

namespace detail {

inline std::atomic<int> signal_write_fd{-1};

inline void relay_signal(int signo) {
    const int fd = signal_write_fd.load(std::memory_order_acquire);
    if (fd < 0) {
        return;
    }
    const auto byte = static_cast<unsigned char>(signo);
    (void)::write(fd, &byte, 1);
}

// Process-wide handlers. A thread that already exists would still be eligible
// for SIGTERM, so blocking the signal on the calling thread is not enough.
class signal_session {
public:
    signal_session() {
        if (::pipe2(read_fd_, O_CLOEXEC | O_NONBLOCK) != 0) {
            throw std::system_error(errno, std::generic_category(), "pipe2");
        }
        signal_write_fd.store(read_fd_[1], std::memory_order_release);

        struct sigaction action = {};
        action.sa_handler = relay_signal;
        sigemptyset(&action.sa_mask);
        sigaddset(&action.sa_mask, SIGINT);
        sigaddset(&action.sa_mask, SIGTERM);
        sigaddset(&action.sa_mask, SIGHUP);
        action.sa_flags = SA_RESTART;

        const int error = install(action);
        if (error != 0) {
            release_pipe();
            throw std::system_error(error, std::generic_category(), "sigaction");
        }
        installed_ = true;
    }

    signal_session(const signal_session&) = delete;
    signal_session& operator=(const signal_session&) = delete;

    ~signal_session() {
        if (thread_.joinable()) {
            thread_.request_stop();
            thread_.join();
        }
        if (installed_) {
            ::sigaction(SIGINT, &previous_int_, nullptr);
            ::sigaction(SIGTERM, &previous_term_, nullptr);
            ::sigaction(SIGHUP, &previous_hup_, nullptr);
        }
        release_pipe();
    }

    template <class F>
    void arm(F&& on_signal) {
        thread_ = std::jthread([this, on_signal = std::forward<F>(on_signal)](std::stop_token stop) {
            while (!stop.stop_requested()) {
                pollfd ready {};
                ready.fd = read_fd_[0];
                ready.events = POLLIN;
                if (::poll(&ready, 1, 50) <= 0) {
                    continue;
                }
                unsigned char signo = 0;
                while (::read(read_fd_[0], &signo, 1) == 1) {
                    on_signal(static_cast<int>(signo));
                }
            }
        });
    }

private:
    int install(const struct sigaction& action) {
        if (::sigaction(SIGINT, &action, &previous_int_) != 0) {
            return errno;
        }
        if (::sigaction(SIGTERM, &action, &previous_term_) != 0) {
            const int error = errno;
            ::sigaction(SIGINT, &previous_int_, nullptr);
            return error;
        }
        if (::sigaction(SIGHUP, &action, &previous_hup_) != 0) {
            const int error = errno;
            ::sigaction(SIGINT, &previous_int_, nullptr);
            ::sigaction(SIGTERM, &previous_term_, nullptr);
            return error;
        }
        return 0;
    }

    void release_pipe() {
        signal_write_fd.store(-1, std::memory_order_release);
        for (int& fd : read_fd_) {
            if (fd >= 0) {
                ::close(fd);
                fd = -1;
            }
        }
    }

    int read_fd_[2] = {-1, -1};
    struct sigaction previous_int_ = {};
    struct sigaction previous_term_ = {};
    struct sigaction previous_hup_ = {};
    bool installed_ = false;
    std::jthread thread_;
};

template <class App>
bool accept_other_instance(App& app, context& ctx) {
    if (const auto handler = ctx.find<instance_running_handler>()) {
        return (*handler)();
    }
    if constexpr (has_instance_already_running<App>) {
        return app.instance_already_running();
    }
    return false;
}

template <class App>
bool accept_stop(App& app, context& ctx) {
    if (const auto handler = ctx.find<termination_handler>()) {
        return (*handler)();
    }
    if constexpr (has_stop<App>) {
        return app.stop();
    }
    return true;
}

template <class App>
void notify_reload(App& app, context& ctx) {
    if (const auto handler = ctx.find<reload_handler>()) {
        (*handler)();
        return;
    }
    if constexpr (has_reload<App>) {
        app.reload();
    }
}

template <class Platform, bool IsServer, class App>
int run(App& app, context& ctx, const launch_config& settings) {
    std::unique_ptr<single_instance> lock;
    if constexpr (Platform::process_lock) {
        if (!settings.instance_lock.empty()) {
            lock = std::make_unique<single_instance>(settings.instance_lock);
            if (!lock->acquired() && !accept_other_instance(app, ctx)) {
                return 0;
            }
        }
    }

    if (!settings.config_text.empty()) {
        ctx.exchange<config>(std::make_shared<config>(config::parse(settings.config_text, settings.format)));
    } else if (!settings.config_file.empty()) {
        ctx.exchange<config>(std::make_shared<config>(config::load(settings.config_file, settings.format)));
    } else if constexpr (IsServer) {
        ctx.exchange<config>(std::make_shared<config>());
    }

    if constexpr (IsServer && has_setup<App>) {
        app.setup(*ctx.find<config>());
    }

    auto termination = std::make_shared<termination_request>();
    ctx.exchange<termination_request>(termination);

    if constexpr (Platform::signals) {
        signal_session signals;
        signals.arm([&app, &ctx, termination](int signo) {
            if (signo == SIGHUP) {
                notify_reload(app, ctx);
                return;
            }
            if ((signo == SIGTERM || signo == SIGINT) && accept_stop(app, ctx)) {
                termination->request();
            }
        });
        return app();
    } else {
        return app();
    }
}

}  // namespace detail

// Runs app in this process. SIGTERM and SIGINT request stop when the
// application accepts it. SIGHUP calls reload and leaves the process running.
// Nothing here forks or changes the working directory. server calls setup
// with the loaded config before the application runs. wasm_platform skips
// signals and the process lock.
template <class Platform = native_platform, class App>
int launch(App& app, context& ctx, const launch_config& config = {}) {
    return detail::run<Platform, false>(app, ctx, config);
}

template <class Platform = native_platform, class App>
int launch(server_mode_t, App& app, context& ctx, const launch_config& config = {}) {
    return detail::run<Platform, true>(app, ctx, config);
}

}  // namespace boost::application

#endif

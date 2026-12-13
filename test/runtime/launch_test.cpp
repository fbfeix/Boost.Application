#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::filesystem::path make_lock_path(const char* name) {
    const auto dir = std::filesystem::temp_directory_path() /
                     ("application-launch-" + std::to_string(getpid()));
    std::filesystem::create_directories(dir);
    return dir / name;
}

void hold_lock_until_released(const std::filesystem::path& path, int ready_fd, int release_fd) {
    boost::application::single_instance lock(path);
    if (!lock.acquired()) {
        _exit(2);
    }
    const char ready = 1;
    if (write(ready_fd, &ready, 1) != 1) {
        _exit(3);
    }
    char release = 0;
    if (read(release_fd, &release, 1) < 0) {
        _exit(4);
    }
    _exit(0);
}

pid_t spawn_lock_holder(
    const std::filesystem::path& path, int ready_read, int ready_write, int release_read, int release_write) {
    const pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        // The child inherits both ends. Its copy of the release write end would
        // keep read() from seeing EOF when the parent closes its own copy.
        close(ready_read);
        close(release_write);
        hold_lock_until_released(path, ready_write, release_read);
    }
    return pid;
}

void wait_until_ready(int ready_fd) {
    char ready = 0;
    CHECK(read(ready_fd, &ready, 1) == 1);
}

int wait_child(pid_t pid) {
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

struct immediate {
    int code;
    pid_t pid;
    pid_t ppid;
    std::filesystem::path cwd;
    explicit immediate(int code) : code(code), pid(getpid()), ppid(getppid()), cwd(std::filesystem::current_path()) {}
    int operator()() { return code; }
};

struct waits_for_stop {
    boost::application::context* ctx = nullptr;
    std::atomic<bool>* ready = nullptr;
    explicit waits_for_stop(boost::application::context& ctx, std::atomic<bool>& ready) : ctx(&ctx), ready(&ready) {}
    int operator()() {
        ready->store(true);
        ctx->find<boost::application::termination_request>()->wait();
        return 7;
    }
};

struct ignores_first_stop {
    boost::application::context* ctx = nullptr;
    std::atomic<bool>* ready = nullptr;
    std::atomic<int>* calls = nullptr;
    ignores_first_stop(boost::application::context& ctx, std::atomic<bool>& ready, std::atomic<int>& calls)
        : ctx(&ctx), ready(&ready), calls(&calls) {}
    bool stop() {
        calls->fetch_add(1);
        return false;
    }
    int operator()() {
        ready->store(true);
        while (calls->load() == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return ctx->find<boost::application::termination_request>()->stop_requested() ? 1 : 0;
    }
};

struct counts_reload {
    boost::application::context* ctx = nullptr;
    std::atomic<bool>* ready = nullptr;
    std::atomic<int>* reloads = nullptr;
    counts_reload(boost::application::context& ctx, std::atomic<bool>& ready, std::atomic<int>& reloads)
        : ctx(&ctx), ready(&ready), reloads(&reloads) {}
    bool reload() {
        reloads->fetch_add(1);
        return true;
    }
    int operator()() {
        ready->store(true);
        while (reloads->load() == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return ctx->find<boost::application::termination_request>()->stop_requested() ? 1 : reloads->load();
    }
};

struct records_run {
    std::atomic<int>* runs = nullptr;
    explicit records_run(std::atomic<int>& runs) : runs(&runs) {}
    int operator()() {
        runs->fetch_add(1);
        return 4;
    }
};

struct continues_when_busy {
    std::atomic<int>* runs = nullptr;
    std::atomic<int>* conflicts = nullptr;
    continues_when_busy(std::atomic<int>& runs, std::atomic<int>& conflicts) : runs(&runs), conflicts(&conflicts) {}
    bool instance_already_running() {
        conflicts->fetch_add(1);
        return true;
    }
    int operator()() {
        runs->fetch_add(1);
        return 4;
    }
};

struct refuses_when_busy {
    std::atomic<int>* runs = nullptr;
    std::atomic<int>* conflicts = nullptr;
    refuses_when_busy(std::atomic<int>& runs, std::atomic<int>& conflicts) : runs(&runs), conflicts(&conflicts) {}
    bool instance_already_running() {
        conflicts->fetch_add(1);
        return false;
    }
    int operator()() {
        runs->fetch_add(1);
        return 4;
    }
};

template <class App>
int launch_and_signal(App& app, boost::application::context& ctx, int signo, std::atomic<bool>& ready) {
    std::thread killer([&ready, signo] {
        while (!ready.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        kill(getpid(), signo);
    });
    const int code = boost::application::launch(app, ctx);
    killer.join();
    return code;
}

void test_launch_stays_in_the_foreground() {
    const pid_t pid = getpid();
    const pid_t ppid = getppid();
    const auto cwd = std::filesystem::current_path();
    boost::application::context ctx;
    immediate app(5);
    CHECK(boost::application::launch(app, ctx) == 5);
    CHECK(getpid() == pid);
    CHECK(getppid() == ppid);
    CHECK(std::filesystem::current_path() == cwd);
    CHECK(app.pid == pid);
    CHECK(app.ppid == ppid);
    CHECK(app.cwd == cwd);
}

void test_sigterm_stops_twice() {
    for (int i = 0; i < 2; ++i) {
        boost::application::context ctx;
        std::atomic<bool> ready{false};
        waits_for_stop app(ctx, ready);
        std::thread killer([&ready] {
            while (!ready.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            kill(getpid(), SIGTERM);
        });
        CHECK(boost::application::launch(app, ctx) == 7);
        killer.join();
    }
}

void test_rejected_stop_does_not_request_the_token() {
    boost::application::context ctx;
    std::atomic<bool> ready{false};
    std::atomic<int> calls{0};
    ignores_first_stop app(ctx, ready, calls);
    CHECK(launch_and_signal(app, ctx, SIGTERM, ready) == 0);
    CHECK(calls.load() == 1);
}

void test_sighup_reloads_without_stopping() {
    boost::application::context ctx;
    std::atomic<bool> ready{false};
    std::atomic<int> reloads{0};
    counts_reload app(ctx, ready, reloads);
    CHECK(launch_and_signal(app, ctx, SIGHUP, ready) == 1);
}

void test_busy_lock_skips_the_application() {
    const auto path = make_lock_path("busy.lock");
    int ready_pipe[2];
    int release_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    CHECK(pipe(release_pipe) == 0);
    const pid_t holder = spawn_lock_holder(path, ready_pipe[0], ready_pipe[1], release_pipe[0], release_pipe[1]);
    close(ready_pipe[1]);
    close(release_pipe[0]);
    wait_until_ready(ready_pipe[0]);

    std::atomic<int> runs{0};
    records_run app(runs);
    boost::application::context ctx;
    boost::application::launch_config config;
    config.instance_lock = path;
    CHECK(boost::application::launch(app, ctx, config) == 0);
    CHECK(runs.load() == 0);

    close(release_pipe[1]);
    CHECK(wait_child(holder) == 0);
    close(ready_pipe[0]);
}

void test_callback_can_continue_despite_the_lock() {
    const auto path = make_lock_path("continue.lock");
    int ready_pipe[2];
    int release_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    CHECK(pipe(release_pipe) == 0);
    const pid_t holder = spawn_lock_holder(path, ready_pipe[0], ready_pipe[1], release_pipe[0], release_pipe[1]);
    close(ready_pipe[1]);
    close(release_pipe[0]);
    wait_until_ready(ready_pipe[0]);

    std::atomic<int> runs{0};
    std::atomic<int> conflicts{0};
    continues_when_busy plain(runs, conflicts);
    boost::application::context plain_ctx;
    boost::application::launch_config config;
    config.instance_lock = path;
    CHECK(boost::application::launch(plain, plain_ctx, config) == 4);
    CHECK(runs.load() == 1);
    CHECK(conflicts.load() == 1);

    runs.store(0);
    conflicts.store(0);
    boost::application::context wrapped_ctx;
    boost::application::auto_handler<continues_when_busy> wrapped(wrapped_ctx, runs, conflicts);
    CHECK(boost::application::launch(wrapped, wrapped_ctx, config) == 4);
    CHECK(runs.load() == 1);
    CHECK(conflicts.load() == 1);

    runs.store(0);
    conflicts.store(0);
    boost::application::context refused_ctx;
    refuses_when_busy refused(runs, conflicts);
    CHECK(boost::application::launch(refused, refused_ctx, config) == 0);
    CHECK(runs.load() == 0);
    CHECK(conflicts.load() == 1);

    close(release_pipe[1]);
    CHECK(wait_child(holder) == 0);
    close(ready_pipe[0]);
    std::filesystem::remove_all(path.parent_path());
}

}  // namespace

int main() {
    test_launch_stays_in_the_foreground();
    test_sigterm_stops_twice();
    test_rejected_stop_does_not_request_the_token();
    test_sighup_reloads_without_stopping();
    test_busy_lock_skips_the_application();
    test_callback_can_continue_despite_the_lock();
    return failures == 0 ? 0 : 1;
}

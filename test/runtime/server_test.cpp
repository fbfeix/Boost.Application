#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <atomic>
#include <csignal>
#include <filesystem>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

namespace {

struct counts_setup {
    int setups = 0;
    std::string port;
    void setup(const boost::application::config& cfg) {
        ++setups;
        if (const auto value = cfg.find("port")) {
            port = *value;
        }
    }
    int operator()() { return setups; }
};

struct reads_port {
    std::string port;
    void setup(const boost::application::config& cfg) { port = cfg.get("port"); }
    int operator()() { return std::stoi(port); }
};

}  // namespace

int main() {
    {
        counts_setup app;
        boost::application::context ctx;
        boost::application::launch_config config;
        config.config_text = "port=80\n";
        CHECK(boost::application::launch(app, ctx, config) == 0);
        CHECK(app.setups == 0);
        CHECK(boost::application::launch(boost::application::server, app, ctx, config) == 1);
        CHECK(app.port == "80");
    }
    {
        const char* texts[] = {"port=81\n", R"({"port": 82})", "<root><port>83</port></root>"};
        const boost::application::config_format formats[] = {
            boost::application::config_format::ini,
            boost::application::config_format::json,
            boost::application::config_format::xml,
        };
        for (int i = 0; i < 3; ++i) {
            reads_port app;
            boost::application::context ctx;
            boost::application::launch_config config;
            config.config_text = texts[i];
            config.format = formats[i];
            CHECK(boost::application::launch(boost::application::server, app, ctx, config) == 81 + i);
        }
    }
    {
        struct sigaction before = {};
        CHECK(::sigaction(SIGTERM, nullptr, &before) == 0);
        struct returns_four {
            int operator()() { return 4; }
        } app;
        boost::application::context ctx;
        CHECK(boost::application::launch<boost::application::wasm_platform>(app, ctx) == 4);
        struct sigaction after = {};
        CHECK(::sigaction(SIGTERM, nullptr, &after) == 0);
        CHECK(before.sa_handler == after.sa_handler);
    }
    {
        const auto path = std::filesystem::temp_directory_path() /
                          ("application-wasm-" + std::to_string(getpid())) / "instance.lock";
        std::filesystem::create_directories(path.parent_path());
        int ready_pipe[2];
        int release_pipe[2];
        CHECK(pipe(ready_pipe) == 0);
        CHECK(pipe(release_pipe) == 0);
        const pid_t holder = fork();
        CHECK(holder >= 0);
        if (holder == 0) {
            close(ready_pipe[0]);
            close(release_pipe[1]);
            boost::application::single_instance held(path);
            if (!held.acquired()) {
                _exit(2);
            }
            const char ready_byte = 1;
            if (write(ready_pipe[1], &ready_byte, 1) != 1) {
                _exit(3);
            }
            char release_byte = 0;
            if (read(release_pipe[0], &release_byte, 1) < 0) {
                _exit(4);
            }
            _exit(0);
        }
        close(ready_pipe[1]);
        close(release_pipe[0]);
        char ready_byte = 0;
        CHECK(read(ready_pipe[0], &ready_byte, 1) == 1);
        std::atomic<int> runs{0};
        struct runs_anyway {
            std::atomic<int>* runs = nullptr;
            explicit runs_anyway(std::atomic<int>& runs) : runs(&runs) {}
            int operator()() {
                runs->fetch_add(1);
                return 4;
            }
        } app(runs);
        boost::application::context ctx;
        boost::application::launch_config config;
        config.instance_lock = path;
        CHECK(boost::application::launch<boost::application::wasm_platform>(app, ctx, config) == 4);
        CHECK(runs.load() == 1);
        const char release_byte = 1;
        CHECK(write(release_pipe[1], &release_byte, 1) == 1);
        int status = 0;
        CHECK(waitpid(holder, &status, 0) == holder);
        close(ready_pipe[0]);
        close(release_pipe[1]);
        std::filesystem::remove_all(path.parent_path());
    }
    return failures == 0 ? 0 : 1;
}

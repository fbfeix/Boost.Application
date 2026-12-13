#include "check.hpp"

#include <boost/application.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::atomic<int> reloads{0};
int setups = 0;
std::string port;
const char* report_path = nullptr;

struct body {
    body(boost::application::context&) {}

    bool reload() {
        reloads.fetch_add(1);
        return true;
    }

    void setup(const boost::application::configuration& cfg) {
        ++setups;
        port = cfg.get("port");
    }

    int operator()() {
        std::atomic<bool> ready{false};
        std::thread killer([&ready] {
            while (!ready.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            kill(getpid(), SIGHUP);
        });
        ready.store(true);
        for (int i = 0; i < 2000 && reloads.load() == 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        killer.join();

        std::ofstream out(report_path);
        out << getpid() << ' ' << getppid() << ' ' << setups << ' ' << port << ' ' << reloads.load() << '\n';
        return 0;
    }
};

int run_server(const char* report) {
    report_path = report;
    boost::application::context ctx;
    ctx.insert<boost::application::configuration>(std::make_shared<boost::application::configuration>(
        boost::application::configuration::parse("port=80\n", boost::application::configuration_format::ini)));
    boost::application::auto_handler<body> app(ctx);
    return boost::application::launch<boost::application::server>(app, ctx);
}

void test_common_skips_setup() {
    boost::application::context ctx;
    ctx.insert<boost::application::configuration>(std::make_shared<boost::application::configuration>(
        boost::application::configuration::parse("port=81\n", boost::application::configuration_format::ini)));
    struct local_app {
        int setups = 0;
        void setup(const boost::application::configuration&) { ++setups; }
        int operator()() { return 7; }
    } app;
    CHECK(boost::application::launch<boost::application::common>(app, ctx) == 7);
    CHECK(app.setups == 0);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--server") {
        return run_server(argv[2]);
    }

    test_common_skips_setup();
    if (failures != 0) {
        return 1;
    }

    const auto report = std::filesystem::temp_directory_path() /
                        ("application-foreground-" + std::to_string(getpid()));
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        execl(argv[0], argv[0], "--server", report.c_str(), static_cast<char*>(nullptr));
        _exit(127);
    }

    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status));
    CHECK(WEXITSTATUS(status) == 0);

    std::ifstream in(report);
    pid_t seen_pid = 0;
    pid_t seen_ppid = 0;
    int seen_setups = 0;
    int seen_reloads = 0;
    std::string seen_port;
    in >> seen_pid >> seen_ppid >> seen_setups >> seen_port >> seen_reloads;
    CHECK(seen_pid == child);
    CHECK(seen_ppid == getpid());
    CHECK(seen_setups == 1);
    CHECK(seen_port == "80");
    CHECK(seen_reloads == 1);
    std::filesystem::remove(report);
    return failures == 0 ? 0 : 1;
}

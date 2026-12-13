#include "check.hpp"

#include <boost/application.hpp>
#include <boost/application/aspects/ini_config.hpp>

#if defined(PROGRAM_OPTIONS_VP_2003_05_19) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED)
#error server test pulled in a config source it does not call
#endif

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::atomic<int> reloads{0};
int setups = 0;
std::string port;
std::string setup_cwd;
const char* ready_path = nullptr;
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
        setup_cwd = std::filesystem::current_path().string();
    }

    int operator()() {
        {
            std::ofstream out(ready_path);
            out << getpid() << '\n'
                << getppid() << '\n'
                << std::filesystem::current_path().string() << '\n'
                << setup_cwd << '\n'
                << setups << '\n'
                << port << '\n';
        }

        for (int i = 0; i < 5000 && reloads.load() == 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        {
            std::ofstream out(report_path);
            out << reloads.load() << '\n';
        }
        return 0;
    }
};

int run_server(const char* ready, const char* report) {
    ready_path = ready;
    report_path = report;

    std::istringstream ini("port=80\n");
    boost::application::context ctx;
    ctx.insert<boost::application::configuration>(
        std::make_shared<boost::application::configuration>(
            boost::application::load(boost::application::ini_config{}, ini)));
    boost::application::auto_handler<body> app(ctx);
    return boost::application::launch<boost::application::server>(app, ctx);
}

void test_common_skips_setup() {
    std::istringstream ini("port=81\n");
    boost::application::context ctx;
    ctx.insert<boost::application::configuration>(
        std::make_shared<boost::application::configuration>(
            boost::application::load(boost::application::ini_config{}, ini)));

    struct local_app {
        int setups = 0;
        void setup(const boost::application::configuration&) { ++setups; }
        int operator()() { return 7; }
    } app;

    CHECK(boost::application::launch<boost::application::common>(app, ctx) == 7);
    CHECK(app.setups == 0);
}

bool wait_for_file(const std::filesystem::path& path, int attempts) {
    for (int i = 0; i < attempts; ++i) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(path, ec) && std::filesystem::file_size(path, ec) > 0) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

std::string read_line(std::istream& in) {
    std::string line;
    std::getline(in, line);
    return line;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--server") {
        return run_server(argv[2], argv[3]);
    }

    test_common_skips_setup();
    if (failures != 0) {
        return 1;
    }

    const auto ready = std::filesystem::temp_directory_path() /
                       ("application-daemon-ready-" + std::to_string(getpid()));
    const auto report = std::filesystem::temp_directory_path() /
                        ("application-daemon-report-" + std::to_string(getpid()));
    const std::string parent_cwd = std::filesystem::current_path().string();
    pid_t daemon_pid = 0;

    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        execl(argv[0], argv[0], "--server", ready.c_str(), report.c_str(),
              static_cast<char*>(nullptr));
        _exit(127);
    }

    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status));
    CHECK(WEXITSTATUS(status) == 0);

    const bool ready_seen = wait_for_file(ready, 3000);
    CHECK(ready_seen);
    if (ready_seen) {
        std::ifstream in(ready);
        const auto seen_pid = read_line(in);
        const auto seen_ppid = read_line(in);
        const auto seen_cwd = read_line(in);
        const auto seen_setup_cwd = read_line(in);
        const auto seen_setups = read_line(in);
        const auto seen_port = read_line(in);
        daemon_pid = static_cast<pid_t>(std::stoi(seen_pid));

        CHECK(daemon_pid != child);
        CHECK(std::stoi(seen_ppid) != static_cast<int>(getpid()));
        CHECK(std::stoi(seen_ppid) != static_cast<int>(child));
        CHECK(seen_cwd == "/");
        CHECK(seen_setup_cwd == parent_cwd);
        CHECK(seen_setup_cwd != seen_cwd);
        CHECK(seen_setups == "1");
        CHECK(seen_port == "80");

        if (daemon_pid > 0) {
            CHECK(kill(daemon_pid, SIGHUP) == 0);
        }
    }

    const bool report_seen = wait_for_file(report, 3000);
    CHECK(report_seen);
    if (report_seen) {
        std::ifstream in(report);
        CHECK(read_line(in) == "1");
    }

    if (daemon_pid > 0) {
        for (int i = 0; i < 2000 && kill(daemon_pid, 0) == 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (kill(daemon_pid, 0) == 0) {
            kill(daemon_pid, SIGKILL);
            CHECK(false);
        }
    }

    std::filesystem::remove(ready);
    std::filesystem::remove(report);
    return failures == 0 ? 0 : 1;
}

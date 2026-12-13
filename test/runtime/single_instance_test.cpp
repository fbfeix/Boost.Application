#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include <sys/wait.h>
#include <unistd.h>

namespace {

std::filesystem::path make_lock_path() {
    const auto dir = std::filesystem::temp_directory_path() /
                     ("application-lock-" + std::to_string(getpid()));
    std::filesystem::create_directories(dir);
    return dir / "instance.lock";
}

int child_status(pid_t pid) {
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status));
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

}  // namespace

int main() {
    const auto path = make_lock_path();
    {
        boost::application::single_instance first(path);
        CHECK(first.acquired());
    }
    {
        boost::application::single_instance second(path);
        CHECK(second.acquired());
    }

    {
        boost::application::single_instance held(path);
        CHECK(held.acquired());
        const pid_t pid = fork();
        CHECK(pid >= 0);
        if (pid == 0) {
            boost::application::single_instance again(path);
            _exit(again.acquired() ? 11 : 10);
        }
        CHECK(child_status(pid) == 10);
    }

    {
        const pid_t pid = fork();
        CHECK(pid >= 0);
        if (pid == 0) {
            boost::application::single_instance again(path);
            _exit(again.acquired() ? 10 : 11);
        }
        CHECK(child_status(pid) == 10);
    }

    std::filesystem::remove_all(path.parent_path());
    return failures == 0 ? 0 : 1;
}

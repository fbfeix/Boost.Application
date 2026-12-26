#include "check.hpp"

#include <boost/application/detail/posix/limit_single_instance_impl.hpp>

#include <boost/uuid/string_generator.hpp>

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

boost::uuids::uuid id() {
    return boost::uuids::string_generator()("01234567-89ab-cdef-0123-456789abcdef");
}

void test_lock_returns_after_the_holder_exits() {
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        boost::system::error_code error;
        boost::application::limit_single_instance_impl held;
        if (held.lock(id(), error) || error) {
            _exit(2);
        }
        _exit(0);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

    boost::system::error_code error;
    boost::application::limit_single_instance_impl again;
    CHECK(again.lock(id(), error) == false);
    CHECK(!error);
}

void test_lock_sees_a_live_holder() {
    int ready_pipe[2];
    int release_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    CHECK(pipe(release_pipe) == 0);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        close(ready_pipe[0]);
        close(release_pipe[1]);
        boost::system::error_code error;
        boost::application::limit_single_instance_impl held;
        if (held.lock(id(), error) || error) {
            _exit(2);
        }
        const char ready = 1;
        if (write(ready_pipe[1], &ready, 1) != 1) {
            _exit(3);
        }
        char release = 0;
        if (read(release_pipe[0], &release, 1) < 0) {
            _exit(4);
        }
        _exit(0);
    }
    close(ready_pipe[1]);
    close(release_pipe[0]);
    char ready = 0;
    CHECK(read(ready_pipe[0], &ready, 1) == 1);

    boost::system::error_code error;
    boost::application::limit_single_instance_impl blocked;
    CHECK(blocked.lock(id(), error) == true);
    CHECK(!error);

    const char release = 1;
    CHECK(write(release_pipe[1], &release, 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    close(ready_pipe[0]);
    close(release_pipe[1]);
}

// launch<server> takes the lock and forks twice afterwards. The parent leaves
// with _exit, and the daemon has to keep the lock.
void test_lock_survives_the_fork_of_its_holder() {
    int ready_pipe[2];
    int release_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    CHECK(pipe(release_pipe) == 0);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        close(ready_pipe[0]);
        close(release_pipe[1]);
        boost::system::error_code error;
        boost::application::limit_single_instance_impl held;
        if (held.lock(id(), error) || error) {
            _exit(2);
        }
        const pid_t daemon = fork();
        if (daemon != 0) {
            _exit(daemon < 0 ? 3 : 0);
        }
        char byte = 1;
        if (write(ready_pipe[1], &byte, 1) != 1) {
            _exit(4);
        }
        // Returns 0 at the end of file, also when the test process is gone.
        if (read(release_pipe[0], &byte, 1) < 0) {
            _exit(5);
        }
        // Before the pipe closes, so that its end of file proves the release.
        held.release();
        _exit(0);
    }
    close(ready_pipe[1]);
    close(release_pipe[0]);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    char byte = 0;
    CHECK(read(ready_pipe[0], &byte, 1) == 1);

    {
        boost::system::error_code error;
        boost::application::limit_single_instance_impl blocked;
        CHECK(blocked.lock(id(), error) == true);
        CHECK(!error);
    }

    close(release_pipe[1]);
    // The end of file arrives after the daemon released the lock.
    CHECK(read(ready_pipe[0], &byte, 1) == 0);
    close(ready_pipe[0]);

    boost::system::error_code error;
    boost::application::limit_single_instance_impl again;
    CHECK(again.lock(id(), error) == false);
    CHECK(!error);
}

void test_lock_is_exclusive_inside_one_process() {
    boost::system::error_code error;
    boost::application::limit_single_instance_impl first;
    boost::application::limit_single_instance_impl second;
    CHECK(first.lock(id(), error) == false);
    CHECK(second.lock(id(), error) == true);
    CHECK(!error);

    // A repeated lock() reports the instance and does not drop its lock.
    CHECK(first.lock(id(), error) == true);
    CHECK(first.is_another_instance_running());
    CHECK(second.lock(id(), error) == true);
    CHECK(!error);

    first.release();
    CHECK(!first.is_another_instance_running());
    CHECK(second.lock(id(), error) == false);
    CHECK(!error);
}

// restart() re-executes the program, which then takes the lock again.
void test_lock_is_not_inherited_by_exec() {
    boost::system::error_code error;
    boost::application::limit_single_instance_impl held;
    CHECK(held.lock(id(), error) == false);
    int ready_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        dup2(ready_pipe[1], 1);
        execl("/bin/sh", "sh", "-c", "echo; exec sleep 30", static_cast<char*>(nullptr));
        _exit(127);
    }
    char byte = 0;
    CHECK(read(ready_pipe[0], &byte, 1) == 1);
    held.release();

    boost::application::limit_single_instance_impl again;
    CHECK(again.lock(id(), error) == false);
    CHECK(!error);

    kill(child, SIGKILL);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    close(ready_pipe[0]);
    close(ready_pipe[1]);
}

}  // namespace

int main() {
    test_lock_returns_after_the_holder_exits();
    test_lock_sees_a_live_holder();
    test_lock_survives_the_fork_of_its_holder();
    test_lock_is_exclusive_inside_one_process();
    test_lock_is_not_inherited_by_exec();
    return failures == 0 ? 0 : 1;
}

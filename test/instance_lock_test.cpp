#include "check.hpp"

#include <boost/application/detail/posix/limit_single_instance_impl.hpp>

#include <boost/uuid/string_generator.hpp>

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

}  // namespace

int main() {
    test_lock_returns_after_the_holder_exits();
    test_lock_sees_a_live_holder();
    return failures == 0 ? 0 : 1;
}

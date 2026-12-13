#define BOOST_APPLICATION_WASM 1

#include "check.hpp"

#include <boost/application/aspects/path.hpp>
#include <boost/application/detail/posix/limit_single_instance_impl.hpp>

#include <boost/algorithm/string.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/lexical_cast.hpp>
#include <boost/uuid/string_generator.hpp>

#include <sys/wait.h>

#include <fcntl.h>
#include <unistd.h>

namespace {

boost::filesystem::path lock_path() {
    const auto id = boost::uuids::string_generator()("01234567-89ab-cdef-0123-456789abcdef");
    const std::string name = boost::algorithm::to_upper_copy(boost::lexical_cast<std::string>(id));
    return boost::filesystem::temp_directory_path() / ("boost.application." + name + ".lock");
}

}  // namespace

int main() {
    boost::system::error_code error;
    const auto location = boost::application::path().location(error);
    CHECK(!error);
    CHECK(location.empty());

    const auto path = lock_path();
    int ready_pipe[2];
    int release_pipe[2];
    CHECK(pipe(ready_pipe) == 0);
    CHECK(pipe(release_pipe) == 0);
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        close(ready_pipe[0]);
        close(release_pipe[1]);
        const int fd = ::open(path.c_str(), O_CREAT | O_RDWR, 0600);
        if (fd < 0) {
            _exit(2);
        }
        struct flock lock = {};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        if (::fcntl(fd, F_SETLK, &lock) != 0) {
            _exit(3);
        }
        const char ready = 1;
        if (write(ready_pipe[1], &ready, 1) != 1) {
            _exit(4);
        }
        char release = 0;
        if (read(release_pipe[0], &release, 1) < 0) {
            _exit(5);
        }
        _exit(0);
    }
    close(ready_pipe[1]);
    close(release_pipe[0]);
    char ready = 0;
    CHECK(read(ready_pipe[0], &ready, 1) == 1);

    boost::application::limit_single_instance_impl ignored;
    CHECK(ignored.lock(boost::uuids::string_generator()("01234567-89ab-cdef-0123-456789abcdef"), error) == false);
    CHECK(!error);

    const char release = 1;
    CHECK(write(release_pipe[1], &release, 1) == 1);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    close(ready_pipe[0]);
    close(release_pipe[1]);
    boost::filesystem::remove(path);
    return failures == 0 ? 0 : 1;
}

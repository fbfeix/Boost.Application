// Built with -O2 -Werror. glibc and GCC report an ignored result of write,
// chdir or dup only when they optimize, so the -O0 tests do not show it.
#include "check.hpp"
#include "daemon_child.hpp"

#include <boost/application.hpp>
#include <boost/application/aspects/ini_config.hpp>
#include <boost/application/aspects/json_config.hpp>
#include <boost/application/aspects/selfpipe.hpp>
#include <boost/application/aspects/update.hpp>
#include <boost/application/aspects/xml_config.hpp>

#include <cerrno>
#include <string>

#include <sys/stat.h>

namespace {

struct body {
    bool daemonized = false;

    int operator()() {
        struct stat null_device {};
        struct stat stream {};
        daemonized = stat("/dev/null", &null_device) == 0;
        for (int fd = 0; fd < 3; ++fd) {
            daemonized = daemonized && fstat(fd, &stream) == 0 &&
                         stream.st_rdev == null_device.st_rdev;
        }
        char directory[2];
        daemonized = daemonized && getcwd(directory, sizeof(directory)) != nullptr &&
                     std::string(directory) == "/";
        return 0;
    }
};

}  // namespace

int main() {
    {
        boost::application::selfpipe pipe;
        pipe.poke();
        char byte = 1;
        CHECK(read(pipe.read_fd(), &byte, 1) == 1);
        CHECK(byte == 0);

        // A full pipe already wakes the reader. poke() must not block or fail.
        errno = 0;
        for (int i = 0; i < 200000; ++i) {
            pipe.poke();
        }
        CHECK(errno == 0);
    }

    CHECK(result_from_daemon([] {
        boost::application::context ctx;
        body app;
        boost::system::error_code error;
        boost::application::launch<boost::application::server>(app, ctx, error);
        return !error && app.daemonized ? 1 : 0;
    }) == 1);
    return failures == 0 ? 0 : 1;
}

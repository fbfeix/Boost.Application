#include "check.hpp"
#include "daemon_child.hpp"

#include <boost/application.hpp>

#include <boost/uuid/random_generator.hpp>
#include <boost/uuid/uuid.hpp>

#include <memory>

namespace {

enum outcome { refused = 10, ran = 11, failed = 12 };

struct body {
    int started;
    int finish;
    bool called = false;

    int operator()() {
        called = true;
        if (started >= 0) {
            const char byte = 1;
            if (write(started, &byte, 1) != 1) {
                return 1;
            }
            char end = 0;
            // The test closes the other end when it is done with this server.
            if (read(finish, &end, 1) < 0) {
                return 1;
            }
        }
        return 0;
    }
};

int serve(const boost::uuids::uuid& id, int started, int finish) {
    boost::application::context ctx;
    ctx.insert<boost::application::limit_single_instance>(
        std::make_shared<boost::application::limit_single_instance_default_behaviour>(id));
    body app{started, finish};
    boost::system::error_code error;
    const int code = boost::application::launch<boost::application::server>(app, ctx, error);
    if (error || code != 0) {
        return failed;
    }
    return app.called ? ran : refused;
}

}  // namespace

int main() {
    const boost::uuids::uuid id = boost::uuids::random_generator()();
    int started[2];
    int finish[2];
    CHECK(pipe(started) == 0);
    CHECK(pipe(finish) == 0);

    const pid_t first = fork();
    CHECK(first >= 0);
    if (first == 0) {
        close(started[0]);
        close(finish[1]);
        _exit(serve(id, started[1], finish[0]) == ran ? 0 : 1);
    }
    close(started[1]);
    close(finish[0]);
    char byte = 0;
    CHECK(read(started[0], &byte, 1) == 1);
    int status = 0;
    CHECK(waitpid(first, &status, 0) == first);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

    CHECK(result_from_daemon([&] { return serve(id, -1, -1); }) == refused);

    close(finish[1]);
    CHECK(read(started[0], &byte, 1) == 0);
    close(started[0]);

    int again = refused;
    // The pipe can close a moment before the lock while the daemon exits.
    for (int i = 0; i < 2000 && again == refused; ++i) {
        again = result_from_daemon([&] { return serve(id, -1, -1); });
        if (again == refused) {
            usleep(1000);
        }
    }
    CHECK(again == ran);
    return failures == 0 ? 0 : 1;
}

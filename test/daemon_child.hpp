#ifndef APPLICATION_TEST_DAEMON_CHILD_HPP
#define APPLICATION_TEST_DAEMON_CHILD_HPP

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// launch<server> ends the calling process with _exit(0) and carries on in a
// daemon. A test that calls it directly therefore passes whatever happens.
// This runs the body in a child and hands back what the daemon returned.
// -1 means that no process reached the end of the body.
template <typename Body>
int result_from_daemon(Body body) {
    int result_pipe[2];
    if (pipe(result_pipe) != 0) {
        return -1;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(result_pipe[0]);
        close(result_pipe[1]);
        return -1;
    }
    if (child == 0) {
        close(result_pipe[0]);
        unsigned char result = 255;
        try {
            result = static_cast<unsigned char>(body());
        } catch (...) {
        }
        const ssize_t written = write(result_pipe[1], &result, 1);
        _exit(written == 1 ? 0 : 1);
    }
    close(result_pipe[1]);
    unsigned char result = 0;
    const ssize_t received = read(result_pipe[0], &result, 1);
    close(result_pipe[0]);
    int status = 0;
    waitpid(child, &status, 0);
    return received == 1 ? result : -1;
}

#endif

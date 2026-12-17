#include "check.hpp"

#include <boost/noncopyable.hpp>
#include <boost/application/aspects/wait_for_termination_request.hpp>

#include <unistd.h>

int main() {
    // proceed() has already written the self-pipe. alarm is only the hang limit.
    alarm(2);
    boost::application::wait_for_termination_request_default_behaviour request;
    request.proceed();
    request.wait();
    alarm(0);

    boost::system::error_code error;
    boost::application::selfpipe pipe(error);
    CHECK(!error);
    CHECK(pipe.read_fd() >= 0);
    CHECK(pipe.write_fd() >= 0);
    pipe.poke();
    return failures == 0 ? 0 : 1;
}

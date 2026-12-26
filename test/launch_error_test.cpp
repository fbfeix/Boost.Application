#include "check.hpp"

#include <boost/application.hpp>

#include <boost/system/system_error.hpp>

namespace {

// Stands for a server whose daemon could not be created.
struct failing_mode {
    template <typename Application, typename SignalManager>
    failing_mode(Application&, SignalManager&, boost::application::context&,
                 boost::system::error_code& error) {
        error = boost::system::errc::make_error_code(
            boost::system::errc::resource_unavailable_try_again);
    }

    int run() {
        ++runs;
        return 7;
    }

    static inline int runs = 0;
};

struct body {
    int operator()() { return 0; }
};

}  // namespace

int main() {
    {
        boost::application::context ctx;
        body app;
        boost::system::error_code error;
        CHECK(boost::application::launch<failing_mode>(app, ctx, error) == 0);
        CHECK(error == boost::system::errc::resource_unavailable_try_again);
        CHECK(failing_mode::runs == 0);
    }

    {
        boost::application::context ctx;
        body app;
        bool threw = false;
        try {
            boost::application::launch<failing_mode>(app, ctx);
        } catch (const boost::system::system_error& failure) {
            threw = failure.code() == boost::system::errc::resource_unavailable_try_again;
        }
        CHECK(threw);
        CHECK(failing_mode::runs == 0);
    }
    return failures == 0 ? 0 : 1;
}

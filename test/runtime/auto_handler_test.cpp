#include "check.hpp"

#include <boost/application/runtime/application.hpp>

namespace {

struct with_stop {
    int calls = 0;
    bool accept = false;
    bool stop() {
        ++calls;
        return accept;
    }
};

struct without_stop {
    int value = 4;
};

struct wrong_stop {
    void stop() {}
};

struct from_context {
    boost::application::context* seen = nullptr;
    explicit from_context(boost::application::context& ctx) : seen(&ctx) {}
};

struct both_constructors {
    int which = 0;
    both_constructors() : which(1) {}
    explicit both_constructors(boost::application::context&) : which(2) {}
};

struct with_reload_and_instance {
    int reloads = 0;
    int conflicts = 0;
    bool reload() {
        ++reloads;
        return true;
    }
    bool instance_already_running() {
        ++conflicts;
        return true;
    }
};

}  // namespace

int main() {
    {
        boost::application::context ctx;
        boost::application::auto_handler<with_stop> app(ctx);
        auto handler = ctx.find<boost::application::termination_handler>();
        CHECK(handler != nullptr);
        app.accept = false;
        CHECK((*handler)() == false);
        app.accept = true;
        CHECK((*handler)() == true);
        CHECK(app.calls == 2);
        CHECK(ctx.find<boost::application::reload_handler>() == nullptr);
    }
    {
        boost::application::context ctx;
        boost::application::auto_handler<without_stop> app(ctx);
        CHECK(app.value == 4);
        CHECK(ctx.find<boost::application::termination_handler>() == nullptr);
    }
    {
        boost::application::context ctx;
        boost::application::auto_handler<wrong_stop> app(ctx);
        CHECK(ctx.find<boost::application::termination_handler>() == nullptr);
        (void)app;
    }
    {
        boost::application::context ctx;
        boost::application::auto_handler<from_context> app(ctx);
        CHECK(app.seen == &ctx);
    }
    {
        boost::application::context ctx;
        boost::application::auto_handler<both_constructors> app(ctx);
        CHECK(app.which == 2);
    }
    {
        boost::application::context ctx;
        boost::application::auto_handler<with_reload_and_instance> app(ctx);
        CHECK((*ctx.find<boost::application::reload_handler>())() == true);
        CHECK((*ctx.find<boost::application::instance_running_handler>())() == true);
        CHECK(app.reloads == 1);
        CHECK(app.conflicts == 1);
    }
    return failures == 0 ? 0 : 1;
}

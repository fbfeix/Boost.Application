#include "check.hpp"

#include <boost/application/detail/ensure_single_instance.hpp>

#include <cerrno>
#include <memory>
#include <string>

namespace {

class fake_limit : public boost::application::limit_single_instance {
public:
    explicit fake_limit(bool another, bool fail = false)
        : another_(another)
        , fail_(fail) {}

    bool lock(boost::system::error_code& error) override {
        if (fail_) {
            error = boost::system::errc::make_error_code(boost::system::errc::permission_denied);
            return false;
        }
        return another_;
    }

    bool lock() override { return another_; }

    bool is_another_instance_running() override { return another_; }

    void release(bool) override {}

private:
    bool another_;
    bool fail_;
};

bool blocked(boost::application::context& ctx, boost::system::error_code& error) {
    return boost::application::detail::ensure_single_instance<boost::application::context>()(ctx, error);
}

void insert_limit(boost::application::context& ctx, std::shared_ptr<fake_limit> aspect) {
    ctx.insert<boost::application::limit_single_instance>(std::move(aspect));
}

struct global_guard {
    global_guard() { boost::application::global_context::create(); }
    ~global_guard() {
        boost::system::error_code error;
        boost::application::global_context::destroy(error);
    }
};

}  // namespace

int main() {
    {
        boost::application::context ctx;
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == false);
        CHECK(!error);
    }

    {
        boost::application::context ctx;
        insert_limit(ctx, std::make_shared<fake_limit>(false, true));
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == false);
        CHECK(error == boost::system::errc::permission_denied);
    }

    {
        boost::application::context ctx;
        insert_limit(ctx, std::make_shared<fake_limit>(false));
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == false);
        CHECK(!error);
    }

    {
        boost::application::context ctx;
        insert_limit(ctx, std::make_shared<fake_limit>(true));
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == true);
        CHECK(!error);
    }

    {
        boost::application::context ctx;
        const auto aspect = std::make_shared<fake_limit>(true);
        aspect->set([] { return true; });
        insert_limit(ctx, aspect);
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == false);
        CHECK(!error);
    }

    {
        boost::application::context ctx;
        const auto aspect = std::make_shared<fake_limit>(true);
        aspect->set([] { return false; });
        insert_limit(ctx, aspect);
        boost::system::error_code error;
        CHECK(blocked(ctx, error) == true);
        CHECK(!error);
    }

    {
        const global_guard guard;
        boost::system::error_code error;
        const auto ctx = boost::application::global_context::get();
        CHECK(boost::application::detail::ensure_single_instance<
                  boost::application::global_context_ptr>()(ctx, error) == false);
        CHECK(!error);
    }

    {
        boost::system::error_code error;
        const auto created = boost::application::global_context::create(error);
        CHECK(created);
        CHECK(!error);
        const auto again = boost::application::global_context::create(error);
        CHECK(!again);
        CHECK(error == boost::system::errc::file_exists);
        bool threw = false;
        try {
            boost::application::global_context::create();
        } catch (const boost::system::system_error& failure) {
            threw = std::string(failure.what()).find("global context is already created") != std::string::npos;
        }
        CHECK(threw);

        boost::application::global_context::destroy(error);
        CHECK(!error);
        boost::application::global_context::destroy(error);
        CHECK(error == boost::system::errc::bad_file_descriptor);
        threw = false;
        try {
            boost::application::global_context::destroy();
        } catch (const boost::system::system_error& failure) {
            threw = std::string(failure.what()).find("no global context to destroy") != std::string::npos;
        }
        CHECK(threw);

        const auto missing = boost::application::global_context::get(error);
        CHECK(!missing);
        CHECK(error == boost::system::errc::bad_file_descriptor);
        threw = false;
        try {
            boost::application::global_context::get();
        } catch (const boost::system::system_error& failure) {
            threw = std::string(failure.what()).find("there is no global context") != std::string::npos;
        }
        CHECK(threw);
    }

    errno = 0;
    CHECK(boost::application::last_error() == 0);
    CHECK(boost::application::last_error_code().value() == 0);

    return failures == 0 ? 0 : 1;
}

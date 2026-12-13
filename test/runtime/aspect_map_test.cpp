#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <stdexcept>
#include <string>

namespace {

struct marker {
    int value;
};

struct other {
    std::string name;
};

void test_insert_find_and_keep_first() {
    boost::application::context ctx;
    CHECK(ctx.empty());
    CHECK(ctx.size() == 0);

    auto first = std::make_shared<marker>(marker{1});
    CHECK(ctx.insert<marker>(first) == nullptr);
    CHECK(ctx.find<marker>() == first);
    CHECK(ctx.contains<marker>());
    CHECK(!ctx.empty());
    CHECK(ctx.size() == 1);

    auto second = std::make_shared<marker>(marker{2});
    CHECK(ctx.insert<marker>(second) == first);
    CHECK(ctx.find<marker>() == first);
    CHECK(ctx.find<marker>()->value == 1);
}

void test_types_do_not_collide() {
    boost::application::context ctx;
    auto mark = std::make_shared<marker>(marker{7});
    auto name = std::make_shared<other>(other{"a"});
    ctx.insert<marker>(mark);
    ctx.insert<other>(name);
    CHECK(ctx.size() == 2);
    CHECK(ctx.find<marker>()->value == 7);
    CHECK(ctx.find<other>()->name == "a");
    CHECK(ctx.find<std::string>() == nullptr);
}

void test_exchange_returns_previous() {
    boost::application::context ctx;
    auto first = std::make_shared<marker>(marker{1});
    auto second = std::make_shared<marker>(marker{2});
    CHECK(ctx.exchange<marker>(first) == nullptr);
    CHECK(ctx.exchange<marker>(second) == first);
    CHECK(ctx.find<marker>() == second);
}

void test_erase_and_clear() {
    boost::application::context ctx;
    auto mark = std::make_shared<marker>(marker{3});
    ctx.insert<marker>(mark);
    CHECK(ctx.erase<other>() == nullptr);
    CHECK(ctx.erase<marker>() == mark);
    CHECK(ctx.find<marker>() == nullptr);
    CHECK(ctx.erase<marker>() == nullptr);

    ctx.insert<marker>(mark);
    ctx.clear();
    CHECK(ctx.empty());
    CHECK(!ctx.contains<marker>());
}

void test_reject_empty_pointer() {
    boost::application::context ctx;
    bool rejected = false;
    try {
        ctx.insert<marker>(nullptr);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
    CHECK(ctx.empty());

    rejected = false;
    try {
        ctx.exchange<marker>(nullptr);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
}

void test_global_context_is_one_instance() {
    auto created = boost::application::global_context::create();
    CHECK(boost::application::global_context::get() == created);

    bool rejected = false;
    try {
        boost::application::global_context::create();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    CHECK(rejected);

    created->insert<marker>(std::make_shared<marker>(marker{9}));
    CHECK(boost::application::global_context::get()->find<marker>()->value == 9);

    boost::application::global_context::destroy();
    rejected = false;
    try {
        boost::application::global_context::get();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    CHECK(rejected);

    rejected = false;
    try {
        boost::application::global_context::destroy();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    CHECK(rejected);
}

}  // namespace

int main() {
    test_insert_find_and_keep_first();
    test_types_do_not_collide();
    test_exchange_returns_previous();
    test_erase_and_clear();
    test_reject_empty_pointer();
    test_global_context_is_one_instance();
    return failures == 0 ? 0 : 1;
}

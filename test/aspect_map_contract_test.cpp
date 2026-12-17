#include "check.hpp"

#include <boost/application/aspect_map.hpp>

#include <memory>

struct marker {
    int value;
};

int main() {
    boost::application::aspect_map aspects;
    CHECK(aspects.empty());

    auto first = std::make_shared<marker>(marker{1});
    auto second = std::make_shared<marker>(marker{2});
    CHECK(aspects.insert<marker>(first) == nullptr);
    CHECK(!aspects.empty());
    CHECK(aspects.insert<marker>(second) == first);
    CHECK(aspects.find<marker>()->value == 1);

    const auto previous = aspects.exchange<marker>(second);
    CHECK(previous != nullptr);
    CHECK(previous->value == 1);
    CHECK(aspects.find<marker>()->value == 2);

    aspects.erase<marker>();
    CHECK(aspects.erase<marker>() == nullptr);
    CHECK(aspects.empty());
    return failures == 0 ? 0 : 1;
}

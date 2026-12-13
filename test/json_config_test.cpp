#include "check.hpp"

#include <boost/application/aspects/json_config.hpp>

#if defined(PROGRAM_OPTIONS_VP_2003_05_19) \
    || defined(BOOST_PROPERTY_TREE_INI_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED)
#error json translation unit pulled in another config source
#endif

#include <sstream>
#include <stdexcept>

int main() {
    std::istringstream input(R"({"server":{"name":"demo"},"port":82})");
    const auto cfg = boost::application::load(boost::application::json_config{}, input);

    CHECK(cfg.get("server.name") == "demo");
    CHECK(cfg.get("port") == "82");
    CHECK(!cfg.find("server"));
    CHECK(!cfg.find("missing"));

    bool threw = false;
    try {
        cfg.get("missing");
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
    return failures == 0 ? 0 : 1;
}

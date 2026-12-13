#include "check.hpp"

#include <boost/application/aspects/ini_config.hpp>

#if defined(PROGRAM_OPTIONS_VP_2003_05_19) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED)
#error ini translation unit pulled in another config source
#endif

#include <sstream>
#include <stdexcept>

int main() {
    std::istringstream input("[server]\nname=demo\nport=80\n");
    const auto cfg = boost::application::load(boost::application::ini_config{}, input);

    CHECK(cfg.get("server.name") == "demo");
    CHECK(cfg.get("server.port") == "80");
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

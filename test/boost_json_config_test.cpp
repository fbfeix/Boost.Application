#include "check.hpp"

#include <boost/application/aspects/boost_json_config.hpp>
#include <boost/describe.hpp>

#if defined(BOOST_PROPERTY_TREE_INI_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED) \
    || defined(PROGRAM_OPTIONS_VP_2003_05_19)
#error Boost.JSON config pulled in another config source
#endif

#include <sstream>
#include <stdexcept>
#include <string>

namespace {

struct server_section {
    int port = 1;
    std::string name = "unset";
};
BOOST_DESCRIBE_STRUCT(server_section, (), (port, name))

struct app_config {
    server_section server;
    int retries = 3;
};
BOOST_DESCRIBE_STRUCT(app_config, (), (server, retries))

}  // namespace

int main() {
    app_config cfg;
    std::istringstream input(R"({"retries":4,"server":{"port":80,"name":"demo"}})");
    boost::application::load(boost::application::boost_json_config{}, input, cfg);
    CHECK(cfg.server.port == 80);
    CHECK(cfg.server.name == "demo");
    CHECK(cfg.retries == 4);

    app_config unchanged;
    std::istringstream missing(R"({"retries":4})");
    bool threw = false;
    try {
        boost::application::load(boost::application::boost_json_config{}, missing, unchanged);
    } catch (const std::exception&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(unchanged.server.port == 1);
    CHECK(unchanged.retries == 3);
    return failures == 0 ? 0 : 1;
}

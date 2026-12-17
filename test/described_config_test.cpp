#include "check.hpp"

#include <boost/application/aspects/ini_config.hpp>
#include <boost/application/aspects/json_config.hpp>
#include <boost/application/aspects/xml_config.hpp>
#include <boost/describe.hpp>

#if defined(BOOST_JSON_HPP) || defined(PROGRAM_OPTIONS_VP_2003_05_19)
#error property_tree config filled a class without staying out of Boost.JSON
#endif

#include <boost/property_tree/ptree.hpp>

#include <sstream>
#include <stdexcept>
#include <string>

namespace {

enum class gate { off, on };
BOOST_DESCRIBE_ENUM(gate, off, on)

struct server_section {
    int port = 1;
    std::string name = "unset";
    bool open = false;
    gate state = gate::off;
    double ratio = 0.5;
};
BOOST_DESCRIBE_STRUCT(server_section, (), (port, name, open, state, ratio))

struct app_config {
    server_section server;
    int retries = 3;
};
BOOST_DESCRIBE_STRUCT(app_config, (), (server, retries))

void check_filled(const app_config& cfg) {
    CHECK(cfg.server.port == 80);
    CHECK(cfg.server.name == "demo");
    CHECK(cfg.server.open);
    CHECK(cfg.server.state == gate::on);
    CHECK(cfg.server.ratio == 1.5);
    CHECK(cfg.retries == 4);
}

}  // namespace

int main() {
    {
        app_config cfg;
        std::istringstream input(
            "retries=4\n"
            "[server]\n"
            "port=80\n"
            "name=demo\n"
            "open=true\n"
            "state=on\n"
            "ratio=1.5\n");
        boost::application::load(boost::application::ini_config{}, input, cfg);
        check_filled(cfg);
    }

    {
        app_config cfg;
        std::istringstream input(
            R"({"retries":4,"server":{"port":80,"name":"demo","open":true,"state":"on","ratio":1.5}})");
        boost::application::load(boost::application::json_config{}, input, cfg);
        check_filled(cfg);
    }

    {
        app_config cfg;
        std::istringstream input(
            "<root><retries>4</retries><server>"
            "<port>80</port><name>demo</name><open>true</open>"
            "<state>on</state><ratio>1.5</ratio>"
            "</server></root>");
        boost::application::load(boost::application::xml_config{}, input, cfg);
        check_filled(cfg);
    }

    {
        server_section cfg;
        std::istringstream input("port=nope\n");
        bool threw = false;
        try {
            boost::application::load(boost::application::ini_config{}, input, cfg);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(cfg.port == 1);
        CHECK(cfg.name == "unset");
    }

    for (const char* token : {"0", "false", "False", "no"}) {
        server_section cfg;
        cfg.open = true;
        std::istringstream input(std::string("open=") + token + "\n");
        boost::application::load(boost::application::ini_config{}, input, cfg);
        CHECK(cfg.open == false);
    }

    {
        server_section cfg;
        cfg.open = true;
        std::istringstream input("open=maybe\n");
        bool threw = false;
        try {
            boost::application::load(boost::application::ini_config{}, input, cfg);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(cfg.open == true);
        CHECK(cfg.port == 1);
    }

    {
        server_section cfg;
        cfg.state = gate::on;
        std::istringstream input("state=sideways\n");
        bool threw = false;
        try {
            boost::application::load(boost::application::ini_config{}, input, cfg);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(cfg.state == gate::on);
        CHECK(cfg.name == "unset");
    }

    {
        app_config cfg;
        std::istringstream input("retries=9\n");
        boost::application::load(boost::application::ini_config{}, input, cfg);
        CHECK(cfg.retries == 9);
        CHECK(cfg.server.port == 1);
        CHECK(cfg.server.name == "unset");
        CHECK(cfg.server.open == false);
        CHECK(cfg.server.state == gate::off);
    }

    {
        boost::property_tree::ptree outer;
        outer.put("<xmlattr>.id", "1");
        boost::property_tree::ptree inner;
        inner.put("port", "80");
        outer.add_child("document", inner);
        server_section cfg;
        boost::application::detail::read_described(outer, cfg);
        CHECK(cfg.port == 80);
        CHECK(cfg.name == "unset");
    }

    {
        boost::property_tree::ptree both;
        both.put("left", "1");
        both.put("right", "2");
        server_section cfg;
        cfg.port = 7;
        boost::application::detail::read_described(both, cfg);
        CHECK(cfg.port == 7);
        CHECK(cfg.name == "unset");
    }

    return failures == 0 ? 0 : 1;
}

#include "check.hpp"

#include <boost/application/aspects/ini_config.hpp>
#include <boost/application/aspects/json_config.hpp>
#include <boost/application/aspects/xml_config.hpp>
#include <boost/describe.hpp>

#if defined(BOOST_JSON_HPP) || defined(PROGRAM_OPTIONS_VP_2003_05_19)
#error property_tree config filled a class without staying out of Boost.JSON
#endif


#include <fstream>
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

    // Only the XML document element is skipped. A name that is not a member
    // is ignored everywhere else, also when it is the only one.
    {
        app_config cfg;
        std::istringstream input(R"({"server":{"tls":{"port":443}}})");
        boost::application::load(boost::application::json_config{}, input, cfg);
        CHECK(cfg.server.port == 1);
    }

    {
        server_section cfg;
        std::istringstream input(R"({"admin":{"port":443}})");
        boost::application::load(boost::application::json_config{}, input, cfg);
        CHECK(cfg.port == 1);
    }

    {
        server_section cfg;
        std::istringstream input("[admin]\nport=99\n");
        boost::application::load(boost::application::ini_config{}, input, cfg);
        CHECK(cfg.port == 1);
    }

    {
        app_config cfg;
        std::istringstream input(
            "<root><server><tls><port>443</port></tls></server></root>");
        boost::application::load(boost::application::xml_config{}, input, cfg);
        CHECK(cfg.server.port == 1);
    }

    {
        server_section cfg;
        std::istringstream input(
            "<?xml version=\"1.0\"?><!-- before --><root id=\"1\">"
            "<!-- inside --><port>80</port></root><!-- after -->");
        boost::application::load(boost::application::xml_config{}, input, cfg);
        CHECK(cfg.port == 80);
        CHECK(cfg.name == "unset");
    }

    {
        // The document element is a member itself.
        app_config cfg;
        std::istringstream input("<server><port>80</port></server>");
        boost::application::load(boost::application::xml_config{}, input, cfg);
        CHECK(cfg.server.port == 80);
    }

    {
        server_section cfg;
        std::istringstream input("<root><left>1</left><right>2</right></root>");
        boost::application::load(boost::application::xml_config{}, input, cfg);
        CHECK(cfg.port == 1);
        CHECK(cfg.name == "unset");
    }

    // A file that cannot be opened is an error. An empty one is not.
    {
        server_section cfg;
        std::ifstream missing("/nonexistent/app.ini");
        bool threw = false;
        try {
            boost::application::load(boost::application::ini_config{}, missing, cfg);
        } catch (const boost::property_tree::ini_parser_error&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(cfg.port == 1);

        std::istringstream empty;
        boost::application::load(boost::application::ini_config{}, empty, cfg);
        CHECK(cfg.port == 1);
    }

    for (const auto load_missing : {
             +[](std::istream& input) { boost::application::load(boost::application::ini_config{}, input); },
             +[](std::istream& input) { boost::application::load(boost::application::json_config{}, input); },
             +[](std::istream& input) { boost::application::load(boost::application::xml_config{}, input); }}) {
        std::ifstream missing("/nonexistent/app");
        bool threw = false;
        try {
            load_missing(missing);
        } catch (const boost::property_tree::file_parser_error&) {
            threw = true;
        }
        CHECK(threw);
    }

    return failures == 0 ? 0 : 1;
}

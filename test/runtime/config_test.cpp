#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <stdexcept>
#include <string>

namespace {

void test_ini() {
    const auto cfg = boost::application::config::parse(
        "# comment\nport=80\n\n[server]\nname = demo\n", boost::application::config_format::ini);
    CHECK(cfg.get("port") == "80");
    CHECK(cfg.get("server.name") == "demo");
    CHECK(!cfg.find("missing").has_value());
}

void test_json() {
    const auto cfg = boost::application::config::parse(
        R"({"port": 80, "server": {"name": "demo"}, "enabled": true})",
        boost::application::config_format::json);
    CHECK(cfg.get("port") == "80");
    CHECK(cfg.get("server.name") == "demo");
    CHECK(cfg.get("enabled") == "true");
}

void test_xml() {
    const auto cfg = boost::application::config::parse(
        R"(<root><port>80</port><server><name>demo</name></server></root>)",
        boost::application::config_format::xml);
    CHECK(cfg.get("port") == "80");
    CHECK(cfg.get("server.name") == "demo");
}

void test_json_rejects_arrays() {
    bool rejected = false;
    try {
        boost::application::config::parse(R"({"ports": [80]})", boost::application::config_format::json);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
}

}  // namespace

int main() {
    test_ini();
    test_json();
    test_xml();
    test_json_rejects_arrays();
    return failures == 0 ? 0 : 1;
}

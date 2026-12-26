#include "check.hpp"

#include <boost/application/aspects/xml_config.hpp>

#if defined(PROGRAM_OPTIONS_VP_2003_05_19) \
    || defined(BOOST_PROPERTY_TREE_INI_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED)
#error xml translation unit pulled in another config source
#endif

#include <sstream>

int main() {
    std::istringstream input("<root>\n  <port>80</port>\n  <name>demo</name>\n</root>\n");
    const auto cfg = boost::application::load(boost::application::xml_config{}, input);

    CHECK(cfg.get("root.port") == "80");
    CHECK(cfg.get("root.name") == "demo");
    CHECK(!cfg.find("root"));
    CHECK(!cfg.find("port"));

    std::istringstream attributes("<root port=\"9\"/>");
    const auto only_attributes =
        boost::application::load(boost::application::xml_config{}, attributes);
    CHECK(!only_attributes.find("root.port"));
    CHECK(!only_attributes.find("root.<xmlattr>.port"));

    std::istringstream comments("<!-- a --><root><!-- b --><port>80</port></root>");
    const auto commented =
        boost::application::load(boost::application::xml_config{}, comments);
    CHECK(commented.get("root.port") == "80");
    CHECK(!commented.find("<xmlcomment>"));
    CHECK(!commented.find("root.<xmlcomment>"));
    return failures == 0 ? 0 : 1;
}

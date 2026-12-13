#include "check.hpp"

#include <boost/application/aspects/program_options.hpp>

#if defined(BOOST_PROPERTY_TREE_INI_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED)
#error program_options translation unit pulled in a file parser
#endif

#include <boost/program_options.hpp>

int main() {
    char program[] = "app";
    char flag[] = "--port";
    char value[] = "8080";
    char* argv[] = {program, flag, value};

    boost::program_options::options_description description("options");
    description.add_options()("port", boost::program_options::value<int>(), "listen port");

    boost::application::args arguments(3, argv);
    boost::program_options::variables_map variables;
    boost::application::load(
        boost::application::program_options_config{}, arguments, description, variables);
    CHECK(variables["port"].as<int>() == 8080);

    variables.clear();
    CHECK(variables.empty());
    return failures == 0 ? 0 : 1;
}

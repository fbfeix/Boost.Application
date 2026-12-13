#include "check.hpp"

#include <boost/application/runtime/program_options.hpp>

#include <boost/program_options.hpp>

#include <string>

int main() {
    char program[] = "app";
    char flag[] = "--port";
    char value[] = "8080";
    char* argv[] = {program, flag, value};

    boost::program_options::options_description description("options");
    description.add_options()("port", boost::program_options::value<int>(), "listen port");

    boost::application::args arguments(3, argv);
    boost::program_options::variables_map variables;
    boost::application::parse_command_line(arguments, description, variables);
    CHECK(variables["port"].as<int>() == 8080);
    return failures == 0 ? 0 : 1;
}

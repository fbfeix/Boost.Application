#include "check.hpp"

#include <fstream>
#include <sstream>
#include <string>

#ifndef SERVER_EXAMPLE_SOURCE
#error SERVER_EXAMPLE_SOURCE is the simple server example
#endif

int main() {
    std::ifstream input(SERVER_EXAMPLE_SOURCE);
    CHECK(input.good());
    std::ostringstream text;
    text << input.rdbuf();
    const std::string source = text.str();

    CHECK(source.find("program_options_config") != std::string::npos);
    CHECK(source.find("application_sha256") != std::string::npos);
    CHECK(source.find("parse_command_line") == std::string::npos);
    CHECK(source.find("<boost/application/aspects/program_options.hpp>") != std::string::npos);
    CHECK(source.find("<boost/application/aspects/update.hpp>") != std::string::npos);
    return failures == 0 ? 0 : 1;
}

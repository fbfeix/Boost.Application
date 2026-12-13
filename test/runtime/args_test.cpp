#include "check.hpp"

#include <boost/application/runtime/application.hpp>

#include <string>

int main() {
    char program[] = "app";
    char flag[] = "--port";
    char value[] = "9";
    char* argv[] = {program, flag, value};

    boost::application::args arguments(3, argv);
    CHECK(arguments.argc() == 3);
    CHECK(std::string(arguments.argv()[0]) == "app");
    CHECK(std::string(arguments.argv()[1]) == "--port");
    CHECK(arguments.arguments().at(2) == "9");
    CHECK(arguments.argv()[3] == nullptr);
    return failures == 0 ? 0 : 1;
}

// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.
//
// Optional. Include this only when Boost.Program_options is available.
// The rest of the runtime does not depend on it.

#ifndef BOOST_APPLICATION_RUNTIME_PROGRAM_OPTIONS_HPP
#define BOOST_APPLICATION_RUNTIME_PROGRAM_OPTIONS_HPP

#include "args.hpp"

#include <boost/program_options.hpp>

#include <vector>

namespace boost::application {

template <class Description, class Variables>
void parse_command_line(args& arguments, const Description& description, Variables& variables) {
    namespace options = boost::program_options;
    // command_line_parser wants const char* const*, which char** does not convert to.
    std::vector<const char*> view(static_cast<std::size_t>(arguments.argc()) + 1, nullptr);
    for (int index = 0; index < arguments.argc(); ++index) {
        view[static_cast<std::size_t>(index)] = arguments.argv()[index];
    }
    options::store(
        options::command_line_parser(arguments.argc(), view.data()).options(description).run(), variables);
    options::notify(variables);
}

}  // namespace boost::application

#endif

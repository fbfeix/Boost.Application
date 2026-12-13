// program_options.hpp -------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Optional. Include this only when Boost.Program_options is available.
// The rest of the library does not include it.

#ifndef BOOST_APPLICATION_PROGRAM_OPTIONS_ASPECT_HPP
#define BOOST_APPLICATION_PROGRAM_OPTIONS_ASPECT_HPP

#include <boost/application/aspects/args.hpp>

#include <boost/program_options.hpp>

#include <vector>

namespace boost { namespace application {

   // Parses arguments[1..argc). Boost.Program_options treats the vector as
   // the argument list without the program name.
   template <typename Description, typename Variables>
   void parse_command_line(args& arguments, const Description& description,
      Variables& variables)
   {
      std::vector<args::string_type> values = arguments.arg_vector();
      if (!values.empty())
         values.erase(values.begin());

      namespace options = boost::program_options;
      options::store(
         options::command_line_parser(values).options(description).run(),
         variables);
      options::notify(variables);
   }

}} // boost::application

#endif

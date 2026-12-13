// program_options.hpp -------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Include this only when the call site passes program_options_config.
// Boost.Program_options is not included by any other header.

#ifndef BOOST_APPLICATION_PROGRAM_OPTIONS_ASPECT_HPP
#define BOOST_APPLICATION_PROGRAM_OPTIONS_ASPECT_HPP

#include <boost/application/aspects/args.hpp>

#include <boost/program_options.hpp>

#include <vector>

namespace boost { namespace application {

   // Compile-time tag. Passing it to load() is what pulls this function in.
   struct program_options_config {};

   // Fills variables from arguments[1..argc). The map stays mutable; copy the
   // values out if the application wants them fixed. Description is the
   // caller's options_description, so the set of options is not baked in here.
   template <typename Description, typename Variables>
   void load(program_options_config, args& arguments, const Description& description,
      Variables& variables)
   {
      std::vector<args::string_type> values = arguments.arg_vector();
      if (!values.empty()) {
         values.erase(values.begin());
      }

      namespace options = boost::program_options;
      options::store(
         options::command_line_parser(values).options(description).run(),
         variables);
      options::notify(variables);
   }

}} // boost::application

#endif

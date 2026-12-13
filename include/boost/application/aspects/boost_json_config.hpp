// boost_json_config.hpp -----------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Include this only for Boost.JSON. PropertyTree, INI, XML and Program_options
// stay out of the translation unit. Link boost_json.

#ifndef BOOST_APPLICATION_BOOST_JSON_CONFIG_HPP
#define BOOST_APPLICATION_BOOST_JSON_CONFIG_HPP

#include <boost/application/detail/described_config.hpp>
#include <boost/json.hpp>

#include <istream>
#include <sstream>
#include <type_traits>
#include <utility>

namespace boost { namespace application {

   struct boost_json_config {};

   // Boost.JSON value_to. Every described member must be present, and extra
   // keys are an error. Numbers keep their JSON type. On failure cfg is left
   // unchanged.
   template <typename Config>
   auto load(boost_json_config, std::istream& input, Config& cfg)
      -> std::enable_if_t<detail::is_described_config<Config>::value>
   {
      std::ostringstream text;
      text << input.rdbuf();
      cfg = boost::json::value_to<Config>(boost::json::parse(text.str()));
   }

}} // boost::application

#endif

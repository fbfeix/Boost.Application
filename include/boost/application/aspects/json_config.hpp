// json_config.hpp -----------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_APPLICATION_JSON_CONFIG_HPP
#define BOOST_APPLICATION_JSON_CONFIG_HPP

#include <boost/application/detail/configuration_from_ptree.hpp>
#include <boost/application/detail/described_from_ptree.hpp>
#include <boost/property_tree/json_parser.hpp>

#include <istream>
#include <type_traits>

namespace boost { namespace application {

   struct json_config {};

   inline configuration load(json_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_json(input, tree);
      return detail::configuration_from_ptree(tree);
   }

   // PropertyTree JSON. Numbers and booleans arrive as text and are converted
   // into the described members. Boost.JSON lives in boost_json_config.hpp.
   template <typename Config>
   auto load(json_config, std::istream& input, Config& cfg)
      -> std::enable_if_t<detail::is_described_config<Config>::value>
   {
      detail::commit_described(cfg, [&](Config& updated) {
         boost::property_tree::ptree tree;
         boost::property_tree::read_json(input, tree);
         detail::read_described(tree, updated);
      });
   }

}} // boost::application

#endif

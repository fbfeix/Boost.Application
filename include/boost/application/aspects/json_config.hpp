// json_config.hpp -----------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_APPLICATION_JSON_CONFIG_HPP
#define BOOST_APPLICATION_JSON_CONFIG_HPP

#include <boost/application/detail/configuration_from_ptree.hpp>
#include <boost/property_tree/json_parser.hpp>

#include <istream>

namespace boost { namespace application {

   struct json_config {};

   inline configuration load(json_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_json(input, tree);
      return detail::configuration_from_ptree(tree);
   }

}} // boost::application

#endif

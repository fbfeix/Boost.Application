// ini_config.hpp ------------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Include this only for INI. XML, JSON and Program_options stay out of the
// translation unit.

#ifndef BOOST_APPLICATION_INI_CONFIG_HPP
#define BOOST_APPLICATION_INI_CONFIG_HPP

#include <boost/application/detail/configuration_from_ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>

#include <istream>

namespace boost { namespace application {

   struct ini_config {};

   inline configuration load(ini_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_ini(input, tree);
      return detail::configuration_from_ptree(tree);
   }

}} // boost::application

#endif

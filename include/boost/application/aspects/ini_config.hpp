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
#include <boost/application/detail/described_from_ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>

#include <istream>
#include <type_traits>

namespace boost { namespace application {

   struct ini_config {};

   inline configuration load(ini_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_ini(input, tree);
      return detail::configuration_from_ptree(tree);
   }

   // Config is a class marked with BOOST_DESCRIBE_STRUCT. Missing keys keep
   // the value already stored in cfg. The member name is the key.
   template <typename Config>
   auto load(ini_config, std::istream& input, Config& cfg)
      -> std::enable_if_t<detail::is_described_config<Config>::value>
   {
      detail::commit_described(cfg, [&](Config& updated) {
         boost::property_tree::ptree tree;
         boost::property_tree::read_ini(input, tree);
         detail::read_described(tree, updated);
      });
   }

}} // boost::application

#endif

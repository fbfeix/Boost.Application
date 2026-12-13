// xml_config.hpp ------------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_APPLICATION_XML_CONFIG_HPP
#define BOOST_APPLICATION_XML_CONFIG_HPP

#include <boost/application/detail/configuration_from_ptree.hpp>
#include <boost/application/detail/described_from_ptree.hpp>
#include <boost/property_tree/xml_parser.hpp>

#include <istream>
#include <type_traits>

namespace boost { namespace application {

   struct xml_config {};

   inline configuration load(xml_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_xml(
         input, tree, boost::property_tree::xml_parser::trim_whitespace);
      return detail::configuration_from_ptree(tree);
   }

   // A single document element that is not itself a member is skipped, so
   // <root><port>80</port></root> fills a class that has port.
   template <typename Config>
   auto load(xml_config, std::istream& input, Config& cfg)
      -> std::enable_if_t<detail::is_described_config<Config>::value>
   {
      detail::commit_described(cfg, [&](Config& updated) {
         boost::property_tree::ptree tree;
         boost::property_tree::read_xml(
            input, tree, boost::property_tree::xml_parser::trim_whitespace);
         detail::read_described(tree, updated);
      });
   }

}} // boost::application

#endif

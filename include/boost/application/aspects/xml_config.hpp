// xml_config.hpp ------------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_APPLICATION_XML_CONFIG_HPP
#define BOOST_APPLICATION_XML_CONFIG_HPP

#include <boost/application/detail/configuration_from_ptree.hpp>
#include <boost/property_tree/xml_parser.hpp>

#include <istream>

namespace boost { namespace application {

   struct xml_config {};

   inline configuration load(xml_config, std::istream& input)
   {
      boost::property_tree::ptree tree;
      boost::property_tree::read_xml(
         input, tree, boost::property_tree::xml_parser::trim_whitespace);
      return detail::configuration_from_ptree(tree);
   }

}} // boost::application

#endif

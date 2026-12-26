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

   namespace detail {

      inline boost::property_tree::ptree read_xml_tree(std::istream& input)
      {
         namespace parser = boost::property_tree::xml_parser;
         boost::property_tree::ptree tree;
         parser::read_xml(input, tree, parser::trim_whitespace | parser::no_comments);
         return tree;
      }

      // The content of the document element, unless that element is a member.
      template <typename Config>
      const boost::property_tree::ptree& document_content(
         const boost::property_tree::ptree& tree)
      {
         using members = describe::describe_members<Config,
            describe::mod_public | describe::mod_inherited>;
         bool is_member = false;
         boost::mp11::mp_for_each<members>([&](auto descriptor) {
            is_member = is_member || tree.count(descriptor.name) != 0;
         });
         return is_member || tree.empty() ? tree : tree.front().second;
      }

   } // detail

   inline configuration load(xml_config, std::istream& input)
   {
      return detail::configuration_from_ptree(detail::read_xml_tree(input));
   }

   // The document element is skipped unless it is itself a member, so
   // <root><port>80</port></root> fills a class that has port.
   template <typename Config>
   auto load(xml_config, std::istream& input, Config& cfg)
      -> std::enable_if_t<detail::is_described_config<Config>::value>
   {
      detail::commit_described(cfg, [&](Config& updated) {
         const boost::property_tree::ptree tree = detail::read_xml_tree(input);
         detail::read_described(detail::document_content<Config>(tree), updated);
      });
   }

}} // boost::application

#endif

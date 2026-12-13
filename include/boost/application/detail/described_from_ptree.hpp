// described_from_ptree.hpp -------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Fills a BOOST_DESCRIBE_STRUCT class from a property_tree. Included only by
// the INI, JSON and XML headers. Boost.JSON uses its own value_to path.

#ifndef BOOST_APPLICATION_DESCRIBED_FROM_PTREE_HPP
#define BOOST_APPLICATION_DESCRIBED_FROM_PTREE_HPP

#include <boost/application/detail/described_config.hpp>
#include <boost/describe.hpp>
#include <boost/describe/enum_from_string.hpp>
#include <boost/mp11/algorithm.hpp>
#include <boost/property_tree/ptree.hpp>

#include <charconv>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace boost { namespace application { namespace detail {

   template <typename T>
   void read_described(const boost::property_tree::ptree& tree, T& out);

   inline bool parse_bool(const std::string& text)
   {
      if (text == "1" || text == "true" || text == "True" || text == "yes") {
         return true;
      }
      if (text == "0" || text == "false" || text == "False" || text == "no") {
         return false;
      }
      throw std::invalid_argument(text);
   }

   template <typename T>
   T parse_number(const std::string& text)
   {
      T value{};
      const char* const begin = text.data();
      const char* const end = begin + text.size();
      std::from_chars_result result{};
      if constexpr (std::is_integral_v<T>) {
         result = std::from_chars(begin, end, value);
      } else {
         result = std::from_chars(begin, end, value, std::chars_format::general);
      }
      if (result.ec != std::errc() || result.ptr != end) {
         throw std::invalid_argument(text);
      }
      return value;
   }

   template <typename T>
   void read_value(const boost::property_tree::ptree& node, T& member)
   {
      if constexpr (describe::has_describe_members<T>::value) {
         read_described(node, member);
      } else if constexpr (describe::has_describe_enumerators<T>::value) {
         if (!describe::enum_from_string(node.data().c_str(), member)) {
            throw std::invalid_argument(node.data());
         }
      } else if constexpr (std::is_same_v<T, std::string>) {
         member = node.data();
      } else if constexpr (std::is_same_v<T, bool>) {
         member = parse_bool(node.data());
      } else if constexpr (std::is_arithmetic_v<T>) {
         member = parse_number<T>(node.data());
      } else {
         static_assert(sizeof(T) == 0, "this config member has no conversion");
      }
   }

   template <typename T>
   const boost::property_tree::ptree& unwrap_document(
      const boost::property_tree::ptree& tree)
   {
      using members = describe::describe_members<T, describe::mod_public | describe::mod_inherited>;
      bool matched = false;
      boost::mp11::mp_for_each<members>([&](auto descriptor) {
         if (tree.get_child_optional(std::string(descriptor.name))) {
            matched = true;
         }
      });
      if (matched) {
         return tree;
      }

      const boost::property_tree::ptree* only = nullptr;
      int count = 0;
      for (const auto& child : tree) {
         if (child.first == "<xmlattr>") {
            continue;
         }
         ++count;
         only = &child.second;
      }
      if (count == 1 && only != nullptr) {
         return *only;
      }
      return tree;
   }

   template <typename T>
   void read_described(const boost::property_tree::ptree& tree, T& out)
   {
      const boost::property_tree::ptree& node = unwrap_document<T>(tree);
      using members = describe::describe_members<T, describe::mod_public | describe::mod_inherited>;
      boost::mp11::mp_for_each<members>([&](auto descriptor) {
         const auto child = node.get_child_optional(std::string(descriptor.name));
         if (!child) {
            return;
         }
         read_value(*child, out.*descriptor.pointer);
      });
   }

   template <typename Config, typename Reader>
   void commit_described(Config& cfg, Reader reader)
   {
      Config updated = cfg;
      reader(updated);
      cfg = std::move(updated);
   }

}}} // boost::application::detail

#endif

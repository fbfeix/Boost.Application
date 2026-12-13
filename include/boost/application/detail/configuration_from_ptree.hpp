// configuration_from_ptree.hpp ----------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_APPLICATION_CONFIGURATION_FROM_PTREE_HPP
#define BOOST_APPLICATION_CONFIGURATION_FROM_PTREE_HPP

#include <boost/application/aspects/configuration.hpp>
#include <boost/property_tree/ptree.hpp>

namespace boost { namespace application { namespace detail {

   inline void flatten_ptree(const boost::property_tree::ptree& tree,
      const std::string& prefix, configuration& out)
   {
      for (const auto& child : tree) {
         if (child.first == "<xmlattr>") {
            continue;
         }
         const std::string key = prefix.empty() ? child.first : prefix + "." + child.first;
         if (!child.second.data().empty()) {
            out.set(key, child.second.data());
         }
         flatten_ptree(child.second, key, out);
      }
   }

   inline configuration configuration_from_ptree(const boost::property_tree::ptree& tree)
   {
      configuration parsed;
      flatten_ptree(tree, std::string(), parsed);
      return parsed;
   }

}}} // boost::application::detail

#endif

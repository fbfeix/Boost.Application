// configuration.hpp --------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Flat result of a config file. The parsers are not here. Each format lives
// in its own header and is compiled only when that header is included and
// load() for its tag is called:
//
//   aspects/ini_config.hpp
//   aspects/json_config.hpp          (PropertyTree JSON, flat string map)
//   aspects/xml_config.hpp
//   aspects/boost_json_config.hpp    (Boost.JSON into a described class)
//   aspects/program_options.hpp
//
// The three PropertyTree headers and Boost.JSON also fill a class marked
// with BOOST_DESCRIBE_STRUCT when load() is given that object.

#ifndef BOOST_APPLICATION_CONFIGURATION_ASPECT_HPP
#define BOOST_APPLICATION_CONFIGURATION_ASPECT_HPP

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace boost { namespace application {

   class configuration {
   public:
      void set(std::string key, std::string value) {
         values_[std::move(key)] = std::move(value);
      }

      std::optional<std::string> find(std::string_view key) const {
         const auto it = values_.find(std::string(key));
         if (it == values_.end()) {
            return std::nullopt;
         }
         return it->second;
      }

      std::string get(std::string_view key) const {
         const auto value = find(key);
         if (!value) {
            throw std::out_of_range(std::string(key));
         }
         return *value;
      }

   private:
      std::map<std::string, std::string> values_;
   };

}} // boost::application

#endif

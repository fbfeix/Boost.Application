// sha256_nettle.hpp ----------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// Included only by sha256_select.hpp when Nettle supplies the digest.

#ifndef BOOST_APPLICATION_SHA256_NETTLE_HPP
#define BOOST_APPLICATION_SHA256_NETTLE_HPP

#include <nettle/sha2.h>

#include <array>
#include <cstdint>
#include <string_view>

namespace boost { namespace application {

   struct nettle_sha256_t {
      std::array<std::uint8_t, 32> operator()(std::string_view data) const {
         std::array<std::uint8_t, 32> out{};
         static const std::uint8_t empty = 0;
         const auto* bytes = data.data() == nullptr
            ? &empty
            : reinterpret_cast<const std::uint8_t*>(data.data());
         sha256_ctx context;
         sha256_init(&context);
         sha256_update(&context, data.size(), bytes);
         sha256_digest(&context, out.size(), out.data());
         return out;
      }
   };

}} // boost::application

#endif

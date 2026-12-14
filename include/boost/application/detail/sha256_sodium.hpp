// sha256_sodium.hpp ----------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// Included only by sha256_select.hpp when libsodium supplies the digest.
// crypto_hash_sha256 does not require sodium_init.

#ifndef BOOST_APPLICATION_SHA256_SODIUM_HPP
#define BOOST_APPLICATION_SHA256_SODIUM_HPP

#include <sodium.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace boost { namespace application {

   struct sodium_sha256_t {
      std::array<std::uint8_t, 32> operator()(std::string_view data) const {
         std::array<std::uint8_t, 32> out{};
         static const unsigned char empty = 0;
         const auto* bytes = data.data() == nullptr
            ? &empty
            : reinterpret_cast<const unsigned char*>(data.data());
         if (crypto_hash_sha256(out.data(), bytes, data.size()) != 0) {
            throw std::runtime_error("libsodium SHA-256 failed");
         }
         return out;
      }
   };

}} // boost::application

#endif

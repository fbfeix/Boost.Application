// sha256_openssl.hpp ---------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// Included only by sha256_select.hpp when OpenSSL supplies the digest.

#ifndef BOOST_APPLICATION_SHA256_OPENSSL_HPP
#define BOOST_APPLICATION_SHA256_OPENSSL_HPP

#include <openssl/sha.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace boost { namespace application {

   struct openssl_sha256_t {
      std::array<std::uint8_t, 32> operator()(std::string_view data) const {
         std::array<std::uint8_t, 32> out{};
         static const unsigned char empty = 0;
         const auto* bytes = data.data() == nullptr
            ? &empty
            : reinterpret_cast<const unsigned char*>(data.data());
         if (SHA256(bytes, data.size(), out.data()) == nullptr) {
            throw std::runtime_error("OpenSSL SHA-256 failed");
         }
         return out;
      }
   };

}} // boost::application

#endif

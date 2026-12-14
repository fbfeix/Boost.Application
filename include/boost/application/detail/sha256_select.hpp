// sha256_select.hpp ---------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// The update package always stores SHA-256. Which implementation produces
// those 32 bytes is a compile-time choice of this translation unit.
// application_sha256 is that choice: an empty constexpr function object.
// pack and install are templates on the object passed in. Omitting it uses
// application_sha256. Another empty type, such as openssl_sha256_t{},
// instantiates only that backend.
//
// An explicit macro wins. At most one of these may be defined:
//   BOOST_APPLICATION_SHA256_BUILTIN
//   BOOST_APPLICATION_SHA256_OPENSSL
//   BOOST_APPLICATION_SHA256_SODIUM
//   BOOST_APPLICATION_SHA256_NETTLE
// The named backend header is included even when the application has not
// included it yet.
//
// With no explicit macro, a crypto library already included in this
// translation unit is used. A header-only library cannot see the link line,
// so "already included" means the library's header guard or version macro is
// already defined. A header that only exists on disk is ignored.
//
// Order: OpenSSL (OPENSSL_VERSION_NUMBER), libsodium (SODIUM_VERSION_STRING,
// sodium_H or crypto_hash_sha256_H), Nettle (NETTLE_SHA2_H_INCLUDED).
// If none of those is included, builtin_sha256_t is the choice.
//
// Every translation unit that includes the update header has to select the
// same type for application_sha256. The variable is inline.

#ifndef BOOST_APPLICATION_SHA256_SELECT_HPP
#define BOOST_APPLICATION_SHA256_SELECT_HPP

#if (defined(BOOST_APPLICATION_SHA256_BUILTIN) \
     + defined(BOOST_APPLICATION_SHA256_OPENSSL) \
     + defined(BOOST_APPLICATION_SHA256_SODIUM) \
     + defined(BOOST_APPLICATION_SHA256_NETTLE)) > 1
#error Define only one of BOOST_APPLICATION_SHA256_BUILTIN, BOOST_APPLICATION_SHA256_OPENSSL, BOOST_APPLICATION_SHA256_SODIUM or BOOST_APPLICATION_SHA256_NETTLE
#endif

#if defined(BOOST_APPLICATION_SHA256_BUILTIN)
#include <boost/application/detail/sha256.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_BUILTIN 1
#elif defined(BOOST_APPLICATION_SHA256_OPENSSL)
#include <boost/application/detail/sha256_openssl.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_OPENSSL 1
#elif defined(BOOST_APPLICATION_SHA256_SODIUM)
#include <boost/application/detail/sha256_sodium.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_SODIUM 1
#elif defined(BOOST_APPLICATION_SHA256_NETTLE)
#include <boost/application/detail/sha256_nettle.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_NETTLE 1
#elif defined(OPENSSL_VERSION_NUMBER)
#include <boost/application/detail/sha256_openssl.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_OPENSSL 1
#elif defined(SODIUM_VERSION_STRING) || defined(sodium_H) || defined(crypto_hash_sha256_H)
#include <boost/application/detail/sha256_sodium.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_SODIUM 1
#elif defined(NETTLE_SHA2_H_INCLUDED)
#include <boost/application/detail/sha256_nettle.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_NETTLE 1
#else
#include <boost/application/detail/sha256.hpp>
#define BOOST_APPLICATION_SHA256_BACKEND_BUILTIN 1
#endif

namespace boost { namespace application {

#if defined(BOOST_APPLICATION_SHA256_BACKEND_BUILTIN)
   using sha256_backend = builtin_sha256_t;
#elif defined(BOOST_APPLICATION_SHA256_BACKEND_OPENSSL)
   using sha256_backend = openssl_sha256_t;
#elif defined(BOOST_APPLICATION_SHA256_BACKEND_SODIUM)
   using sha256_backend = sodium_sha256_t;
#elif defined(BOOST_APPLICATION_SHA256_BACKEND_NETTLE)
   using sha256_backend = nettle_sha256_t;
#endif

   inline constexpr sha256_backend application_sha256{};

}} // boost::application

#endif

#include "check.hpp"

#include <sodium.h>

#include <boost/application/detail/update_package.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_SODIUM
#error an included libsodium must supply the update hash
#endif
#ifdef BOOST_APPLICATION_SHA256_HPP
#error the built-in SHA-256 was compiled next to libsodium
#endif
#if defined(OPENSSL_VERSION_NUMBER) || defined(NETTLE_SHA2_H_INCLUDED)
#error libsodium translation unit pulled in another crypto library
#endif

#include "digest_hex.hpp"

#include <string_view>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::detail::sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);
    unsigned char direct[32];
    const unsigned char text[] = {'a', 'b', 'c'};
    if (crypto_hash_sha256(direct, text, 3) != 0) {
        return 2;
    }
    const auto via = boost::application::detail::sha256(std::string_view("abc"));
    for (std::size_t i = 0; i < via.size(); ++i) {
        CHECK(via[i] == direct[i]);
    }
    const auto package = boost::application::pack(boost::application::full_update{}, std::string_view("abc"));
    for (std::size_t i = 0; i < 32; ++i) {
        CHECK(static_cast<unsigned char>(package[6 + i]) == direct[i]);
    }
    return failures == 0 ? 0 : 1;
}

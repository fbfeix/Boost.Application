#include "check.hpp"

#include <nettle/sha2.h>
#include <openssl/evp.h>

#include <boost/application/detail/update_package.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_OPENSSL
#error OpenSSL must win when OpenSSL and Nettle are both included
#endif
#ifdef BOOST_APPLICATION_SHA256_HPP
#error the built-in SHA-256 was compiled when OpenSSL is included
#endif

#include "digest_hex.hpp"

#include <openssl/sha.h>

#include <array>
#include <string_view>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::detail::sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);
    std::array<unsigned char, 32> direct{};
    if (SHA256(reinterpret_cast<const unsigned char*>("abc"), 3, direct.data()) == nullptr) {
        return 2;
    }
    const auto via = boost::application::detail::sha256(std::string_view("abc"));
    for (std::size_t i = 0; i < via.size(); ++i) {
        CHECK(via[i] == direct[i]);
    }
    return failures == 0 ? 0 : 1;
}

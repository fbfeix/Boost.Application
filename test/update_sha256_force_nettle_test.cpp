#define BOOST_APPLICATION_SHA256_NETTLE

#include "check.hpp"

#include <type_traits>

#include <nettle/sha2.h>
#include <openssl/evp.h>

#include <boost/application/detail/update_package.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_NETTLE
#error BOOST_APPLICATION_SHA256_NETTLE must win over an included OpenSSL
#endif
static_assert(std::is_same_v<std::remove_const_t<decltype(boost::application::application_sha256)>,
                             boost::application::nettle_sha256_t>);
#ifdef BOOST_APPLICATION_SHA256_HPP
#error the built-in SHA-256 was compiled for an explicit Nettle backend
#endif

#include "digest_hex.hpp"

#include <array>
#include <string_view>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::application_sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);
    std::array<uint8_t, SHA256_DIGEST_SIZE> direct{};
    const uint8_t text[] = {'a', 'b', 'c'};
    sha256_ctx context;
    sha256_init(&context);
    sha256_update(&context, 3, text);
    sha256_digest(&context, direct.size(), direct.data());
    const auto via = boost::application::application_sha256(std::string_view("abc"));
    for (std::size_t i = 0; i < via.size(); ++i) {
        CHECK(via[i] == direct[i]);
    }
    return failures == 0 ? 0 : 1;
}

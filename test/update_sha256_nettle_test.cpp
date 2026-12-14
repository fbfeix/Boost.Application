#include "check.hpp"

#include <type_traits>

#include <nettle/sha2.h>

#include <boost/application/detail/update_package.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_NETTLE
#error an included Nettle must supply the update hash
#endif
static_assert(std::is_same_v<std::remove_const_t<decltype(boost::application::application_sha256)>,
                             boost::application::nettle_sha256_t>);
#ifdef BOOST_APPLICATION_SHA256_HPP
#error the built-in SHA-256 was compiled next to Nettle
#endif
#if defined(OPENSSL_VERSION_NUMBER) || defined(SODIUM_VERSION_STRING)
#error Nettle translation unit pulled in another crypto library
#endif

#include "digest_hex.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::application_sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);

    std::array<uint8_t, SHA256_DIGEST_SIZE> direct{};
    const std::string_view image = "abc";
    sha256_ctx context;
    sha256_init(&context);
    sha256_update(&context, image.size(), reinterpret_cast<const uint8_t*>(image.data()));
    sha256_digest(&context, direct.size(), direct.data());

    const auto via = boost::application::application_sha256(image);
    for (std::size_t i = 0; i < via.size(); ++i) {
        CHECK(via[i] == direct[i]);
    }

    const auto package = boost::application::pack(boost::application::full_update{}, image);
    for (std::size_t i = 0; i < direct.size(); ++i) {
        CHECK(static_cast<unsigned char>(package[6 + i]) == direct[i]);
    }
    return failures == 0 ? 0 : 1;
}

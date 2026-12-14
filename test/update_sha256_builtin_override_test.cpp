#define BOOST_APPLICATION_SHA256_BUILTIN

#include "check.hpp"

#include <type_traits>

#include <openssl/evp.h>

#include <boost/application/detail/update_package.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_BUILTIN
#error BOOST_APPLICATION_SHA256_BUILTIN must win over an included OpenSSL
#endif
static_assert(std::is_same_v<std::remove_const_t<decltype(boost::application::application_sha256)>,
                             boost::application::builtin_sha256_t>);
#ifndef BOOST_APPLICATION_SHA256_HPP
#error the explicit built-in backend must compile detail/sha256.hpp
#endif

#include "digest_hex.hpp"

#include <string_view>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::application_sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);
    const auto package = boost::application::pack(boost::application::full_update{}, std::string_view("abc"));
    CHECK(package.compare(0, 4, "BAUP") == 0);
    CHECK(static_cast<unsigned char>(package[6]) == 0xba);
    return failures == 0 ? 0 : 1;
}

#include "check.hpp"

#include <type_traits>

#include <openssl/evp.h>

#include <boost/application/aspects/update.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_OPENSSL
#error an included OpenSSL must supply the update hash
#endif
static_assert(std::is_same_v<std::remove_const_t<decltype(boost::application::application_sha256)>,
                             boost::application::openssl_sha256_t>);
#ifdef BOOST_APPLICATION_SHA256_HPP
#error the built-in SHA-256 was compiled next to OpenSSL
#endif
#if defined(NETTLE_SHA2_H_INCLUDED) || defined(SODIUM_VERSION_STRING)
#error OpenSSL translation unit pulled in another crypto library
#endif

#include "digest_hex.hpp"

#include <openssl/sha.h>

#include <boost/filesystem.hpp>

#include <array>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

#include <unistd.h>

namespace {

std::string hex_of(std::string_view text) {
    return digest_hex(boost::application::application_sha256(text));
}

}  // namespace

int main() {
    check_sha256_known_answers(hex_of);

    std::array<unsigned char, 32> direct{};
    const std::string_view image = "abc";
    if (SHA256(reinterpret_cast<const unsigned char*>(image.data()), image.size(), direct.data()) == nullptr) {
        return 2;
    }
    const auto via = boost::application::application_sha256(image);
    for (std::size_t i = 0; i < via.size(); ++i) {
        CHECK(via[i] == direct[i]);
    }

    const auto package = boost::application::pack(boost::application::full_update{}, image);
    CHECK(package.size() == boost::application::update_header_size + image.size());
    for (std::size_t i = 0; i < direct.size(); ++i) {
        CHECK(static_cast<unsigned char>(package[6 + i]) == direct[i]);
    }

    const auto directory = boost::filesystem::temp_directory_path() /
                           ("application-sha256-openssl-" + std::to_string(getpid()));
    boost::filesystem::create_directories(directory);
    const auto destination = directory / "app.bin";
    {
        std::ofstream output(destination, std::ios::binary);
        output << "old";
    }
    std::istringstream input(package);
    boost::application::install(boost::application::full_update{}, input, destination);
    std::ifstream written(destination, std::ios::binary);
    std::ostringstream text;
    text << written.rdbuf();
    CHECK(text.str() == image);
    boost::filesystem::remove_all(directory);
    return failures == 0 ? 0 : 1;
}

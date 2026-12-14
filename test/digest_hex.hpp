#ifndef APPLICATION_TEST_DIGEST_HEX_HPP
#define APPLICATION_TEST_DIGEST_HEX_HPP

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

inline std::string digest_hex(const std::array<std::uint8_t, 32>& digest) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out(digest.size() * 2, '0');
    for (std::size_t i = 0; i < digest.size(); ++i) {
        out[i * 2] = kHex[digest[i] >> 4];
        out[i * 2 + 1] = kHex[digest[i] & 0x0f];
    }
    return out;
}

inline void check_sha256_known_answers(std::string (*hex_of)(std::string_view)) {
    if (hex_of("abc") !=
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") {
        throw std::runtime_error("sha256(abc)");
    }
    if (hex_of("") !=
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") {
        throw std::runtime_error("sha256(empty)");
    }
}

#endif

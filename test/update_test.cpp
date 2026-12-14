#include "check.hpp"

#include <boost/application/aspects/update.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_BUILTIN
#error update without a crypto header must keep the built-in SHA-256
#endif
#if defined(OPENSSL_VERSION_NUMBER) || defined(NETTLE_SHA2_H_INCLUDED) \
    || defined(SODIUM_VERSION_STRING) || defined(sodium_H) \
    || defined(crypto_hash_sha256_H)
#error update translation unit pulled in a crypto library
#endif

#include <boost/application/detail/sha256.hpp>

#if defined(BOOST_PROPERTY_TREE_INI_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_JSON_PARSER_HPP_INCLUDED) \
    || defined(BOOST_PROPERTY_TREE_XML_PARSER_HPP_INCLUDED) \
    || defined(BOOST_JSON_HPP) \
    || defined(PROGRAM_OPTIONS_VP_2003_05_19)
#error update translation unit pulled in a config parser
#endif

#include <boost/filesystem.hpp>

#include <array>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {

std::string digest_hex(std::string_view text) {
    const auto digest = boost::application::application_sha256(text);
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out(digest.size() * 2, '0');
    for (std::size_t i = 0; i < digest.size(); ++i) {
        out[i * 2] = kHex[digest[i] >> 4];
        out[i * 2 + 1] = kHex[digest[i] & 0x0f];
    }
    return out;
}

std::string read_file(const boost::filesystem::path& path) {
    std::ifstream input(path.string(), std::ios::binary);
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

void write_file(const boost::filesystem::path& path, std::string_view text) {
    std::ofstream output(path.string(), std::ios::binary);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--restarted") {
        std::ofstream output(argv[2]);
        output << "ok\n";
        return 0;
    }

    static_assert(std::is_same_v<std::remove_const_t<decltype(boost::application::application_sha256)>,
                                 boost::application::builtin_sha256_t>);

    CHECK(digest_hex("abc") ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(digest_hex("") ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");

    struct fixed_sha256 {
        std::array<std::uint8_t, 32> operator()(std::string_view) const {
            std::array<std::uint8_t, 32> out{};
            out[0] = 0x5a;
            return out;
        }
    };
    const auto stamped = boost::application::pack(
        boost::application::full_update{}, std::string_view("abc"), fixed_sha256{});
    CHECK(static_cast<unsigned char>(stamped[6]) == 0x5a);
    const auto ordinary = boost::application::pack(
        boost::application::full_update{}, std::string_view("abc"));
    CHECK(static_cast<unsigned char>(ordinary[6]) == 0xba);

    const auto directory = boost::filesystem::temp_directory_path() /
                           ("application-update-" + std::to_string(getpid()));
    boost::filesystem::create_directories(directory);
    const auto destination = directory / "app.bin";
    const std::string current = "0123456789abcdefghij";
    const std::string next = "0123456789XYZ";
    write_file(destination, current);
    boost::filesystem::permissions(destination, boost::filesystem::owner_all);

    {
        const auto package = boost::application::pack(boost::application::full_update{}, next);
        CHECK(package.size() > 38);
        CHECK(package.compare(0, 4, "BAUP") == 0);
        CHECK(static_cast<unsigned char>(package[5]) == 1);
        std::istringstream input(package);
        boost::application::install(boost::application::full_update{}, input, destination);
        CHECK(read_file(destination) == next);
        const auto mode = boost::filesystem::status(destination).permissions();
        CHECK((mode & boost::filesystem::owner_exe) != 0);
    }

    write_file(destination, current);
    {
        std::string package = boost::application::pack(boost::application::full_update{}, next);
        package.back() = static_cast<char>(package.back() ^ 0x01);
        std::istringstream input(package);
        bool threw = false;
        try {
            boost::application::install(boost::application::full_update{}, input, destination);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(read_file(destination) == current);
    }

    {
        const auto package =
            boost::application::pack(boost::application::delta_update{}, current, next);
        CHECK(static_cast<unsigned char>(package[5]) == 2);
        std::istringstream input(package);
        boost::application::install(
            boost::application::delta_update{}, input, destination, destination);
        CHECK(read_file(destination) == next);
    }

    write_file(destination, "not-the-current-image");
    {
        const auto package =
            boost::application::pack(boost::application::delta_update{}, current, next);
        std::istringstream input(package);
        bool threw = false;
        try {
            boost::application::install(
                boost::application::delta_update{}, input, destination, destination);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(read_file(destination) == "not-the-current-image");
    }

    write_file(destination, current);
    {
        const auto package =
            boost::application::pack(boost::application::delta_update{}, current, std::string());
        std::istringstream input(package);
        boost::application::install(input, destination, destination);
        CHECK(read_file(destination).empty());
    }

    write_file(destination, current);
    {
        const auto package = boost::application::pack(boost::application::full_update{}, next);
        std::istringstream input(package);
        bool threw = false;
        try {
            boost::application::install(
                boost::application::delta_update{}, input, destination, destination);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(read_file(destination) == current);
    }

    {
        boost::application::context ctx;
        boost::application::update_service service(ctx);
        CHECK(service.executable() == boost::application::path{}.location());
    }

    const auto report = directory / "restarted.txt";
    const auto self = boost::filesystem::read_symlink("/proc/self/exe");
    const pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        boost::application::update_service service(
            self, {self.string(), "--restarted", report.string()});
        service.restart();
        _exit(127);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status));
    CHECK(WEXITSTATUS(status) == 0);
    CHECK(read_file(report) == "ok\n");

    boost::filesystem::remove_all(directory);
    return failures == 0 ? 0 : 1;
}

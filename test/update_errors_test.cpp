#include "check.hpp"

#include <boost/application/aspects/update.hpp>

#ifndef BOOST_APPLICATION_SHA256_BACKEND_BUILTIN
#error update without a crypto header must keep the built-in SHA-256
#endif

#include <boost/filesystem.hpp>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>

#include <sys/stat.h>
#include <unistd.h>

namespace {

template <typename Exception, typename Action>
void expect_message(const char* message, Action action) {
    bool matched = false;
    try {
        action();
    } catch (const Exception& error) {
        matched = std::string(error.what()).find(message) != std::string::npos;
        if (!matched) {
            std::cerr << "message: " << error.what() << "\n";
        }
    }
    CHECK(matched);
}

std::string package_bytes(unsigned char version, unsigned char kind, std::string_view payload) {
    std::string out = "BAUP";
    out.push_back(static_cast<char>(version));
    out.push_back(static_cast<char>(kind));
    out.append(32, '\0');
    out.append(payload);
    return out;
}

void append_u64(std::string& out, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        out.push_back(static_cast<char>((value >> shift) & 0xffu));
    }
}

void write_file(const boost::filesystem::path& path, std::string_view text) {
    std::ofstream output(path.string(), std::ios::binary);
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    CHECK(output.good());
}

std::string read_file(const boost::filesystem::path& path) {
    std::ifstream input(path.string(), std::ios::binary);
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

// Serves the given number of zero bytes and counts how many were taken.
class zeros : public std::streambuf {
public:
    explicit zeros(std::size_t size) : left_(size) {}
    std::size_t served() const { return served_; }

protected:
    int_type underflow() override {
        const std::size_t count = std::min(left_, sizeof(block_));
        if (count == 0) {
            return traits_type::eof();
        }
        left_ -= count;
        served_ += count;
        setg(block_, block_, block_ + count);
        return traits_type::to_int_type(block_[0]);
    }

private:
    char block_[4096] = {};
    std::size_t left_;
    std::size_t served_ = 0;
};

struct remove_directory {
    boost::filesystem::path path;
    ~remove_directory() { boost::filesystem::remove_all(path); }
};

struct restore_permissions {
    boost::filesystem::path path;
    boost::filesystem::perms mode;
    ~restore_permissions() { boost::filesystem::permissions(path, mode); }
};

}  // namespace

int main() {
    const auto directory = boost::filesystem::temp_directory_path() /
                           ("application-update-errors-" + std::to_string(getpid()));
    boost::filesystem::create_directories(directory);
    const remove_directory cleanup{directory};
    const auto destination = directory / "app.bin";
    const auto current = directory / "current.bin";
    write_file(destination, "stay");
    write_file(current, "stay");

    {
        std::istringstream input("nope");
        expect_message<std::invalid_argument>("not an update package", [&] {
            boost::application::install(boost::application::full_update{}, input, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        std::istringstream input(std::string(8, 'x'));
        expect_message<std::invalid_argument>("not an update package", [&] {
            boost::application::install(input, destination, current);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto bytes = package_bytes(9, 1, "x");
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("unsupported update version", [&] {
            boost::application::install(boost::application::full_update{}, input, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto bytes = package_bytes(1, 9, "x");
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("unknown update kind", [&] {
            boost::application::install(input, destination, current);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto bytes = package_bytes(1, 2, std::string(1, '\x01'));
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("truncated update", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, current, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        std::string payload(1, '\x02');
        append_u64(payload, 50);
        payload.push_back('Z');
        const auto bytes = package_bytes(1, 2, payload);
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("truncated update", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, current, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto bytes = package_bytes(1, 2, std::string(1, '\x09'));
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("unknown delta operation", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, current, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        std::string payload(1, '\x01');
        append_u64(payload, 1000);
        append_u64(payload, 1);
        const auto bytes = package_bytes(1, 2, payload);
        std::istringstream input(bytes);
        expect_message<std::invalid_argument>("delta copy is outside the current file", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, current, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto package =
            boost::application::pack(boost::application::full_update{}, std::string_view("hello"));
        std::istringstream input(package);
        expect_message<std::runtime_error>("update is larger than the limit", [&] {
            boost::application::install(boost::application::full_update{}, input, destination,
                                        boost::application::update_limits{1});
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        write_file(current, "");
        std::string payload(1, '\x02');
        append_u64(payload, 4);
        payload.append("abcd");
        const auto bytes = package_bytes(1, 2, payload);
        std::istringstream input(bytes);
        expect_message<std::runtime_error>("update is larger than the limit", [&] {
            boost::application::install(boost::application::delta_update{}, input, current, destination,
                                        boost::application::update_limits{1});
        });
        write_file(current, "stay");
        CHECK(read_file(destination) == "stay");
    }

    {
        std::istringstream input("BAUP");
        expect_message<std::runtime_error>("current file is missing", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, directory / "missing.bin", destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        write_file(current, "01234567");
        std::istringstream input("BAUP");
        expect_message<std::runtime_error>("current file is larger than the limit", [&] {
            boost::application::install(boost::application::delta_update{}, input, current, destination,
                                        boost::application::update_limits{3});
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        std::ifstream missing(directory / "absent-package");
        expect_message<std::runtime_error>("cannot read update", [&] {
            boost::application::install(boost::application::full_update{}, missing, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    {
        const auto blocked = directory / "blocked";
        write_file(blocked, "stay");
        const auto nested = blocked / "app.bin";
        const auto package =
            boost::application::pack(boost::application::full_update{}, std::string_view("hello"));
        std::istringstream input(package);
        expect_message<std::runtime_error>("cannot write update", [&] {
            boost::application::install(boost::application::full_update{}, input, nested);
        });
        CHECK(read_file(blocked) == "stay");
        CHECK(!boost::filesystem::exists(nested));
    }

    {
        // The limit holds while reading: the rest of the stream stays unread.
        zeros endless(64u * 1024u * 1024u);
        std::istream input(&endless);
        expect_message<std::runtime_error>("update is larger than the limit", [&] {
            boost::application::install(boost::application::full_update{}, input, destination,
                                        boost::application::update_limits{1024});
        });
        CHECK(endless.served() < 1024u * 1024u);
        CHECK(read_file(destination) == "stay");
    }

    {
        // An image of exactly max_bytes still fits, as a full and as a delta package.
        const std::string image(1024, 'n');
        const boost::application::update_limits limits{image.size()};
        const auto target = directory / "exact.bin";
        std::istringstream full(
            boost::application::pack(boost::application::full_update{}, image));
        boost::application::install(boost::application::full_update{}, full, target, limits);
        CHECK(read_file(target) == image);

        write_file(target, "x");
        std::istringstream delta(
            boost::application::pack(boost::application::delta_update{}, "x", image));
        boost::application::install(
            boost::application::delta_update{}, delta, target, target, limits);
        CHECK(read_file(target) == image);
    }

    {
        // Another user may have opened or linked the name in advance.
        const auto target = directory / "planted.bin";
        const auto victim = directory / "victim.bin";
        const auto old_name = directory / "planted.bin.baup-new";
        const auto package =
            boost::application::pack(boost::application::full_update{}, std::string_view("hello"));

        write_file(old_name, "");
        std::ofstream planted(old_name.string(), std::ios::binary);
        std::istringstream first(package);
        boost::application::install(boost::application::full_update{}, first, target);
        planted << "evil!";
        planted.close();
        CHECK(read_file(target) == "hello");

        boost::filesystem::remove(old_name);
        write_file(victim, "stay");
        boost::filesystem::create_symlink(victim, old_name);
        std::istringstream second(package);
        boost::application::install(boost::application::full_update{}, second, target);
        CHECK(read_file(victim) == "stay");
        CHECK(read_file(target) == "hello");
        boost::filesystem::remove(old_name);
    }

    {
        // The daemon runs with umask 0.
        const auto target = directory / "private.bin";
        const mode_t saved = umask(0);
        const auto temporary =
            boost::application::detail::write_temporary(target, "hello", boost::filesystem::owner_read);
        const auto unfinished =
            boost::application::detail::write_temporary(target, "", boost::filesystem::owner_all);
        umask(saved);
        CHECK(temporary != unfinished);
        CHECK(temporary.parent_path() == directory);
        CHECK(read_file(temporary) == "hello");
        CHECK(boost::filesystem::status(temporary).permissions() == boost::filesystem::owner_read);
        CHECK(boost::filesystem::status(unfinished).permissions() == boost::filesystem::owner_all);
        boost::filesystem::remove(temporary);
        boost::filesystem::remove(unfinished);
    }

    {
        // The rename fails on a directory. Nothing is left behind.
        const auto occupied = directory / "occupied";
        boost::filesystem::create_directories(occupied / "content");
        std::istringstream input(
            boost::application::pack(boost::application::full_update{}, std::string_view("hello")));
        bool threw = false;
        try {
            boost::application::install(boost::application::full_update{}, input, occupied);
        } catch (const std::exception&) {
            threw = true;
        }
        CHECK(threw);
        CHECK(boost::filesystem::is_directory(occupied / "content"));
    }

    for (const auto& entry : boost::filesystem::directory_iterator(directory)) {
        CHECK(entry.path().filename().string().find(".baup") == std::string::npos);
    }

    expect_message<std::runtime_error>("restart failed", [&] {
        boost::application::restart_process(directory / "missing-binary", {});
    });

    {
        const auto missing = directory / "missing-binary";
        boost::application::update_service service(missing, {missing.string(), "--flag"});
        CHECK(service.executable() == missing);
        expect_message<std::runtime_error>("restart failed", [&] { service.restart(); });
    }

    {
        write_file(current, "abcd");
        const auto saved = boost::filesystem::status(current).permissions();
        boost::filesystem::permissions(current, boost::filesystem::no_perms);
        const restore_permissions readable{current, saved};
        std::istringstream input("BAUP");
        expect_message<std::runtime_error>("cannot read current file", [&] {
            boost::application::install(
                boost::application::delta_update{}, input, current, destination);
        });
        CHECK(read_file(destination) == "stay");
    }

    boost::application::path located;
    boost::system::error_code location_error;
    CHECK(located.location(location_error) == located.location(location_error));
    CHECK(!location_error);
    CHECK(located.location() == located.location());

    const auto executable = boost::application::path{}.location();
    const auto mode = boost::filesystem::status(executable).permissions();
    // A successful execv replaces this process, so the failure has to happen here.
    boost::filesystem::permissions(executable, boost::filesystem::owner_read);
    const restore_permissions restored{executable, mode};

    {
        boost::application::context ctx;
        ctx.insert<boost::application::path>(std::make_shared<boost::application::path>());
        boost::application::update_service service(ctx);
        CHECK(service.executable() == executable);
        expect_message<std::runtime_error>("restart failed", [&] { service.restart(); });
    }

    {
        boost::application::context ctx;
        char program[] = "application";
        char flag[] = "--from-context";
        char* argv[] = {program, flag};
        ctx.insert<boost::application::args>(std::make_shared<boost::application::args>(2, argv));
        boost::application::update_service service(ctx);
        expect_message<std::runtime_error>("restart failed", [&] { service.restart(); });
    }

    {
        boost::application::context ctx;
        char* argv[] = {nullptr};
        ctx.insert<boost::application::args>(std::make_shared<boost::application::args>(0, argv));
        boost::application::update_service service(ctx);
        expect_message<std::runtime_error>("restart failed", [&] { service.restart(); });
    }

    return failures == 0 ? 0 : 1;
}

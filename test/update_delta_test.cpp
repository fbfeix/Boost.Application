#include "check.hpp"

#include <boost/application/aspects/update.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <random>
#include <string>
#include <string_view>

namespace {

std::size_t live = 0;
std::size_t peak = 0;
constexpr std::size_t kHeader = alignof(std::max_align_t);

}  // namespace

// Counts the heap that pack() uses. The size sits in front of every block.
void* operator new(std::size_t size) {
    void* const block = std::malloc(size + kHeader);
    if (block == nullptr) {
        throw std::bad_alloc();
    }
    *static_cast<std::size_t*>(block) = size;
    live += size;
    peak = std::max(peak, live);
    return static_cast<char*>(block) + kHeader;
}

void operator delete(void* pointer) noexcept {
    if (pointer == nullptr) {
        return;
    }
    void* const block = static_cast<char*>(pointer) - kHeader;
    live -= *static_cast<std::size_t*>(block);
    std::free(block);
}

void operator delete(void* pointer, std::size_t) noexcept { operator delete(pointer); }

namespace {

using boost::application::detail::apply_delta;
using boost::application::detail::delta_payload;

std::string random_bytes(std::mt19937& engine, std::size_t size) {
    std::string out(size, '\0');
    for (char& byte : out) {
        byte = static_cast<char>(engine() & 0xffu);
    }
    return out;
}

// Returns the payload size after checking that the delta rebuilds next.
std::size_t round_trip(std::string_view current, std::string_view next) {
    const std::string payload = delta_payload(current, next);
    CHECK(apply_delta(current, payload, {}) == next);
    // install() with max_bytes == next.size() has to accept the package.
    CHECK(payload.size() + boost::application::update_header_size <=
          boost::application::detail::package_limit(boost::application::update_kind_delta,
                                                    {next.size()}));
    return payload.size();
}

}  // namespace

// ctest stops this program after a minute. Comparing every pair of equal
// windows takes minutes for the inputs of the first block.
int main() {
    std::mt19937 engine(20261226);

    {
        const std::string zeros(1024u * 1024u, '\0');
        CHECK(round_trip(zeros, zeros) == 17);

        std::string changed = zeros;
        changed[changed.size() / 2] = 'x';
        CHECK(round_trip(zeros, changed) < 100);
        CHECK(round_trip(changed, zeros) < 100);

        std::string pattern;
        while (pattern.size() < 1024u * 1024u) {
            pattern += "0123456789abcdef";
        }
        CHECK(round_trip(pattern, pattern.substr(5)) < 100);
    }

    {
        const std::string current = random_bytes(engine, 1024u * 1024u);
        std::string next = current;
        next.insert(1000, "inserted");
        next.erase(500000, 77);
        next[900000] = static_cast<char>(next[900000] ^ 1);
        const std::size_t before = live;
        peak = live;
        CHECK(delta_payload(current, next).size() < 200);
        CHECK(peak - before < 16u * current.size());
    }

    {
        // Code with zero padding, as in an executable.
        const std::string head = random_bytes(engine, 5000);
        const std::string tail = random_bytes(engine, 5000);
        const std::string current = head + std::string(100000, '\0') + tail;
        const std::string next = head + "new" + std::string(100000, '\0') + tail;
        CHECK(round_trip(current, next) < 200);
    }

    // Short alphabets give many equal windows and many short matches.
    for (int round = 0; round < 300; ++round) {
        const unsigned alphabet = 1u + engine() % 4u;
        std::string current(engine() % 600u, '\0');
        for (char& byte : current) {
            byte = static_cast<char>('a' + engine() % alphabet);
        }
        std::string next = current;
        for (int edit = 0; edit < 4 && !next.empty(); ++edit) {
            const std::size_t at = engine() % next.size();
            next.erase(at, engine() % 20u);
            next.insert(std::min(at, next.size()), random_bytes(engine, engine() % 20u));
        }
        round_trip(current, next);
    }

    {
        // The worst case: 8 shared bytes, one new byte, and so on.
        std::string current;
        std::string next;
        for (int i = 0; i < 2000; ++i) {
            const std::string shared = random_bytes(engine, 8);
            current += shared + "ab";
            next += shared + "c";
        }
        CHECK(round_trip(current, next) > 2 * next.size());
    }

    round_trip("", "");
    round_trip("", "abc");
    round_trip("abc", "");
    round_trip("1234567", "1234567");
    CHECK(round_trip("12345678", "12345678") == 17);
    return failures == 0 ? 0 : 1;
}

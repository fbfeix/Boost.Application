// update_package.hpp --------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// Package layout, little-endian:
//   4 bytes  "BAUP"
//   1 byte   version = 1
//   1 byte   kind: 1 full, 2 delta
//   32 bytes SHA-256 of the file that install() writes
//   payload
//
// A delta payload is a sequence of operations:
//   1, uint64 offset, uint64 length   copy those bytes from the current file
//   2, uint64 length, bytes           insert those bytes

#ifndef BOOST_APPLICATION_UPDATE_PACKAGE_HPP
#define BOOST_APPLICATION_UPDATE_PACKAGE_HPP

#include <boost/application/detail/sha256_select.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace boost { namespace application {

   struct full_update {};
   struct delta_update {};

   inline constexpr unsigned char update_kind_full = 1;
   inline constexpr unsigned char update_kind_delta = 2;
   inline constexpr std::size_t update_header_size = 38;

   // max_bytes bounds the installed file and the current file. It also bounds
   // the package while it is read, see detail::package_limit.
   struct update_limits {
      std::size_t max_bytes = 64u * 1024u * 1024u;
   };

}} // boost::application

namespace boost { namespace application { namespace detail {

   // The largest package that can still install a file of max_bytes. A copy
   // costs 17 bytes and stands for 8 or more, an insert adds 9 to its bytes.
   // Alternating them at worst triples the size, plus one last insert.
   inline std::size_t package_limit(unsigned char kind, update_limits limits) {
      const std::size_t factor = kind == update_kind_delta ? 3u : 1u;
      const std::size_t extra = update_header_size + (kind == update_kind_delta ? 9u : 0u);
      constexpr std::size_t most = static_cast<std::size_t>(-1);
      if (limits.max_bytes > (most - extra) / factor) {
         return most;
      }
      return limits.max_bytes * factor + extra;
   }

   inline void append_u64(std::string& out, std::uint64_t value) {
      for (int shift = 0; shift < 64; shift += 8) {
         out.push_back(static_cast<char>((value >> shift) & 0xffu));
      }
   }

   inline std::uint64_t read_u64(const char*& cursor, const char* end) {
      if (static_cast<std::size_t>(end - cursor) < 8u) {
         throw std::invalid_argument("truncated update");
      }
      std::uint64_t value = 0;
      for (int shift = 0; shift < 64; shift += 8) {
         value |= static_cast<std::uint64_t>(static_cast<unsigned char>(*cursor++)) << shift;
      }
      return value;
   }

   template <class Hash>
   std::string package_with_payload(unsigned char kind, std::string_view payload, std::string_view image,
      const Hash& hash)
   {
      static_assert(std::is_invocable_r_v<std::array<std::uint8_t, 32>, const Hash&, std::string_view>);
      const std::array<std::uint8_t, 32> digest = hash(image);
      std::string out;
      out.reserve(update_header_size + payload.size());
      out.append("BAUP");
      out.push_back(static_cast<char>(1));
      out.push_back(static_cast<char>(kind));
      out.append(reinterpret_cast<const char*>(digest.data()), digest.size());
      out.append(payload);
      return out;
   }

   inline std::uint64_t window_key(std::string_view text, std::size_t offset) {
      std::uint64_t key = 0;
      for (int shift = 0; shift < 64; shift += 8) {
         key |= static_cast<std::uint64_t>(static_cast<unsigned char>(text[offset])) << shift;
         ++offset;
      }
      return key;
   }

   // Every 8-byte window of the current file, chained by hash. Two flat arrays
   // of 32-bit offsets keep the memory at a small multiple of the file. The
   // chains start with the lowest offset, which leaves the most room to match
   // in a run of equal bytes. Bytes past 4 GiB are not indexed; pack() then
   // inserts them.
   class window_index {
   public:
      static constexpr std::uint32_t none = 0xffffffffu;

      explicit window_index(std::string_view text) {
         const std::size_t windows = text.size() < 8u ? 0u :
            std::min<std::size_t>(text.size() - 7u, none);
         while ((std::size_t(1) << bits_) < windows / 2u) {
            ++bits_;
         }
         first_.assign(std::size_t(1) << bits_, none);
         next_.resize(windows);
         for (std::size_t offset = windows; offset-- > 0;) {
            std::uint32_t& head = first_[bucket(window_key(text, offset))];
            next_[offset] = head;
            head = static_cast<std::uint32_t>(offset);
         }
      }

      std::uint32_t first(std::uint64_t key) const {
         return first_[bucket(key)];
      }

      std::uint32_t next(std::uint32_t offset) const {
         return next_[offset];
      }

   private:
      std::size_t bucket(std::uint64_t key) const {
         return static_cast<std::size_t>((key * 0x9e3779b97f4a7c15u) >> (64 - bits_));
      }

      int bits_ = 1;
      std::vector<std::uint32_t> first_;
      std::vector<std::uint32_t> next_;
   };

   inline void append_insert(std::string& payload, std::string_view bytes) {
      if (bytes.empty()) {
         return;
      }
      payload.push_back(static_cast<char>(2));
      append_u64(payload, static_cast<std::uint64_t>(bytes.size()));
      payload.append(bytes);
   }

   inline std::string delta_payload(std::string_view current, std::string_view next) {
      // Bounds the work per position. A file with many equal windows, such as
      // zero padding, would otherwise compare every pair of them.
      constexpr int max_candidates = 64;
      const window_index index(current);

      std::string payload;
      std::size_t insert_at = 0;
      std::size_t cursor = 0;
      std::size_t copied_from = 0;
      std::size_t copied_to = 0;

      while (cursor < next.size()) {
         std::size_t best_offset = 0;
         std::size_t best_length = 0;
         const auto consider = [&](std::size_t offset) {
            const std::size_t room = std::min(next.size() - cursor, current.size() - offset);
            if (room <= best_length) {
               return;
            }
            std::size_t length = 0;
            while (length < room && next[cursor + length] == current[offset + length]) {
               ++length;
            }
            if (length > best_length) {
               best_length = length;
               best_offset = offset;
            }
         };

         if (cursor + 8u <= next.size()) {
            // Most edits keep the distance between the two files, so the
            // place after the last copy comes first.
            const std::size_t aligned = copied_from + (cursor - copied_to);
            if (aligned < current.size()) {
               consider(aligned);
            }
            std::uint32_t offset = index.first(window_key(next, cursor));
            for (int tried = 0; offset != window_index::none && tried < max_candidates; ++tried) {
               if (cursor + best_length == next.size()) {
                  break;
               }
               consider(offset);
               offset = index.next(offset);
            }
         }

         if (best_length >= 8u) {
            append_insert(payload, next.substr(insert_at, cursor - insert_at));
            payload.push_back(static_cast<char>(1));
            append_u64(payload, static_cast<std::uint64_t>(best_offset));
            append_u64(payload, static_cast<std::uint64_t>(best_length));
            cursor += best_length;
            insert_at = cursor;
            copied_from = best_offset + best_length;
            copied_to = cursor;
         } else {
            ++cursor;
         }
      }
      append_insert(payload, next.substr(insert_at));
      return payload;
   }

   inline void require_room(std::size_t have, std::uint64_t add, std::size_t max_bytes) {
      if (add > max_bytes || have > max_bytes - static_cast<std::size_t>(add)) {
         throw std::runtime_error("update is larger than the limit");
      }
   }

   inline std::string apply_delta(std::string_view current, std::string_view payload, update_limits limits) {
      const char* cursor = payload.data();
      const char* end = payload.data() + payload.size();
      std::string output;
      while (cursor < end) {
         const unsigned char op = static_cast<unsigned char>(*cursor++);
         if (op == 1) {
            const std::uint64_t offset = read_u64(cursor, end);
            const std::uint64_t length = read_u64(cursor, end);
            if (offset > current.size() || length > current.size() - offset) {
               throw std::invalid_argument("delta copy is outside the current file");
            }
            require_room(output.size(), length, limits.max_bytes);
            output.append(current.data() + static_cast<std::size_t>(offset), static_cast<std::size_t>(length));
         } else if (op == 2) {
            const std::uint64_t length = read_u64(cursor, end);
            if (length > static_cast<std::uint64_t>(end - cursor)) {
               throw std::invalid_argument("truncated update");
            }
            require_room(output.size(), length, limits.max_bytes);
            output.append(cursor, static_cast<std::size_t>(length));
            cursor += static_cast<std::size_t>(length);
         } else {
            throw std::invalid_argument("unknown delta operation");
         }
      }
      return output;
   }

   template <class Hash>
   std::string image_from_package(std::string_view package, unsigned char expected_kind,
      std::string_view current, update_limits limits, const Hash& hash)
   {
      static_assert(std::is_invocable_r_v<std::array<std::uint8_t, 32>, const Hash&, std::string_view>);
      if (package.size() < update_header_size || package.compare(0, 4, "BAUP") != 0) {
         throw std::invalid_argument("not an update package");
      }
      if (static_cast<unsigned char>(package[4]) != 1) {
         throw std::invalid_argument("unsupported update version");
      }
      const unsigned char kind = static_cast<unsigned char>(package[5]);
      if (expected_kind != 0 && kind != expected_kind) {
         throw std::invalid_argument("unexpected update kind");
      }
      std::array<std::uint8_t, 32> expected{};
      for (std::size_t i = 0; i < expected.size(); ++i) {
         expected[i] = static_cast<unsigned char>(package[6 + i]);
      }

      const std::string_view payload = package.substr(update_header_size);
      std::string image;
      if (kind == update_kind_full) {
         require_room(0, payload.size(), limits.max_bytes);
         image.assign(payload);
      } else if (kind == update_kind_delta) {
         image = apply_delta(current, payload, limits);
      } else {
         throw std::invalid_argument("unknown update kind");
      }

      if (hash(image) != expected) {
         throw std::runtime_error("update hash does not match");
      }
      return image;
   }

}}} // boost::application::detail

namespace boost { namespace application {

   template <class Hash>
   std::string pack(full_update, std::string_view image, const Hash& hash) {
      return detail::package_with_payload(update_kind_full, image, image, hash);
   }

   inline std::string pack(full_update, std::string_view image) {
      return pack(full_update{}, image, application_sha256);
   }

   template <class Hash>
   std::string pack(delta_update, std::string_view current, std::string_view next, const Hash& hash) {
      return detail::package_with_payload(update_kind_delta, detail::delta_payload(current, next), next, hash);
   }

   inline std::string pack(delta_update, std::string_view current, std::string_view next) {
      return pack(delta_update{}, current, next, application_sha256);
   }

}} // boost::application

#endif

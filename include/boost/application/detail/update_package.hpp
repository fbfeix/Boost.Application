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

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace boost { namespace application {

   struct full_update {};
   struct delta_update {};

   inline constexpr unsigned char update_kind_full = 1;
   inline constexpr unsigned char update_kind_delta = 2;
   inline constexpr std::size_t update_header_size = 38;
   // The operation byte and the length in front of inserted bytes.
   inline constexpr std::size_t update_insert_header_size = 9;

   // max_bytes bounds the installed file, the current file and the package
   // payload. A payload may exceed it by update_insert_header_size: that is a
   // delta that inserts the whole file.
   struct update_limits {
      std::size_t max_bytes = 64u * 1024u * 1024u;
   };

}} // boost::application

namespace boost { namespace application { namespace detail {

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

   inline std::string delta_payload(std::string_view current, std::string_view next) {
      std::unordered_map<std::uint64_t, std::vector<std::size_t>> index;
      if (current.size() >= 8u) {
         index.reserve(current.size() - 7u);
         for (std::size_t offset = 0; offset + 8u <= current.size(); ++offset) {
            index[window_key(current, offset)].push_back(offset);
         }
      }

      std::string payload;
      std::size_t insert_at = 0;
      std::size_t cursor = 0;
      const auto emit_insert = [&](std::size_t from, std::size_t to) {
         if (from == to) {
            return;
         }
         payload.push_back(static_cast<char>(2));
         append_u64(payload, static_cast<std::uint64_t>(to - from));
         payload.append(next.data() + from, to - from);
      };

      while (cursor < next.size()) {
         std::size_t best_offset = 0;
         std::size_t best_length = 0;
         if (cursor + 8u <= next.size()) {
            const auto found = index.find(window_key(next, cursor));
            if (found != index.end()) {
               for (const std::size_t offset : found->second) {
                  std::size_t length = 8u;
                  while (cursor + length < next.size() && offset + length < current.size() &&
                         next[cursor + length] == current[offset + length]) {
                     ++length;
                  }
                  if (length > best_length) {
                     best_length = length;
                     best_offset = offset;
                  }
               }
            }
         }
         if (best_length >= 8u) {
            emit_insert(insert_at, cursor);
            payload.push_back(static_cast<char>(1));
            append_u64(payload, static_cast<std::uint64_t>(best_offset));
            append_u64(payload, static_cast<std::uint64_t>(best_length));
            cursor += best_length;
            insert_at = cursor;
         } else {
            ++cursor;
         }
      }
      emit_insert(insert_at, next.size());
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

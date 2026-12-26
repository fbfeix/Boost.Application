// update.hpp ----------------------------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2026 Felix Astner
//
// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------
//
// Full and delta updates. Include this only in the translation unit that
// installs a package. The bytes come from the caller (a file, a download,
// a neighbour). install() checks the SHA-256 in the package, writes a
// temporary file next to the destination, and renames it into place.
// A failing check leaves the destination unchanged.
//
// The SHA-256 finds damage. It does not prove who built the package: whoever
// can change the package can change the hash. Check a signature of the package
// bytes before install() when they come over a network.
//
// application_sha256 is the compile-time digest. It is a constexpr function
// object. pack and install take that object; the default overloads pass
// application_sha256. An explicit BOOST_APPLICATION_SHA256_* macro wins.
// Otherwise OpenSSL, libsodium or Nettle is used when that header is already
// included in this translation unit. builtin_sha256_t is the fallback.
// Every translation unit that includes this header has to select the same type.
//
// update_service reads the executable path and the args aspect from the
// context. restart() replaces the running process with that executable.

#ifndef BOOST_APPLICATION_UPDATE_HPP
#define BOOST_APPLICATION_UPDATE_HPP

#include <boost/application/aspects/args.hpp>
#include <boost/application/aspects/path.hpp>
#include <boost/application/config.hpp>
#include <boost/application/context.hpp>
#include <boost/application/detail/update_package.hpp>

#include <boost/filesystem/operations.hpp>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <istream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(BOOST_POSIX_API)
#   include <fcntl.h>
#   include <stdlib.h>
#   include <sys/stat.h>
#   include <unistd.h>
#elif defined(BOOST_WINDOWS_API)
#   include <process.h>
#endif

namespace boost { namespace application { namespace detail {

#if defined(BOOST_POSIX_API)
   // Creates a new file beside the destination. mkstemp picks an unused name,
   // does not follow a link, and opens with mode 0600 whatever the umask is.
   // The daemon runs with umask 0: another user who could open the file here
   // would be able to change it after the hash was checked.
   inline filesystem::path write_temporary(const filesystem::path& destination,
      std::string_view bytes, filesystem::perms mode)
   {
      std::string name = destination.string() + ".baup-XXXXXX";
      const int fd = ::mkstemp(name.data());
      if (fd < 0) {
         throw std::runtime_error("cannot write update");
      }
      ::fcntl(fd, F_SETFD, FD_CLOEXEC);

      const char* cursor = bytes.data();
      std::size_t left = bytes.size();
      bool written = true;
      while (written && left > 0) {
         const ssize_t count = ::write(fd, cursor, left);
         if (count > 0) {
            cursor += count;
            left -= static_cast<std::size_t>(count);
         } else if (count == 0 || errno != EINTR) {
            written = false;
         }
      }
      written = written && ::fchmod(fd, static_cast<mode_t>(mode)) == 0;
      written = written && ::fsync(fd) == 0;
      written = ::close(fd) == 0 && written;
      if (!written) {
         ::unlink(name.c_str());
         throw std::runtime_error("cannot write update");
      }
      return name;
   }
#else
   inline filesystem::path write_temporary(const filesystem::path& destination,
      std::string_view bytes, filesystem::perms mode)
   {
      filesystem::path temporary = destination;
      temporary += filesystem::unique_path(".baup-%%%%%%%%%%%%");
      std::ofstream output(temporary.string(), std::ios::binary | std::ios::trunc);
      if (!output) {
         throw std::runtime_error("cannot write update");
      }
      output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
      output.close();
      boost::system::error_code error;
      if (output) {
         filesystem::permissions(temporary, mode, error);
      }
      if (!output || error) {
         filesystem::remove(temporary, error);
         throw std::runtime_error("cannot write update");
      }
      return temporary;
   }
#endif

   inline void replace_file(const filesystem::path& destination, std::string_view bytes) {
      filesystem::perms mode =
         filesystem::owner_read | filesystem::owner_write | filesystem::owner_exe;
      boost::system::error_code exists_error;
      if (filesystem::exists(destination, exists_error) && !exists_error) {
         mode = filesystem::status(destination).permissions();
      }

      const filesystem::path temporary = write_temporary(destination, bytes, mode);
      boost::system::error_code error;
      filesystem::rename(temporary, destination, error);
      if (error) {
         boost::system::error_code remove_error;
         filesystem::remove(temporary, remove_error);
         throw filesystem::filesystem_error("cannot replace file", temporary, destination, error);
      }
   }

   // Stops as soon as the package cannot fit any more. The bytes may come from
   // a download, so the sender does not decide how much memory is used.
   inline std::string read_package(std::istream& input, update_limits limits) {
      if (!input && !input.eof()) {
         throw std::runtime_error("cannot read update");
      }
      std::string bytes;
      std::vector<char> block(64u * 1024u);
      const auto fill = [&](std::size_t size) {
         return static_cast<std::size_t>(input.rdbuf()->sgetn(
            block.data(), static_cast<std::streamsize>(size)));
      };

      bytes.assign(block.data(), fill(update_header_size));
      if (bytes.size() < update_header_size) {
         return bytes;
      }
      const std::size_t limit =
         package_limit(static_cast<unsigned char>(bytes[5]), limits);
      for (;;) {
         const std::size_t count = fill(block.size());
         if (count == 0) {
            return bytes;
         }
         if (count > limit - bytes.size()) {
            throw std::runtime_error("update is larger than the limit");
         }
         bytes.append(block.data(), count);
      }
   }

   inline std::string read_limited(const filesystem::path& path, std::size_t max_bytes) {
      if (!filesystem::is_regular_file(path)) {
         throw std::runtime_error("current file is missing");
      }
      const auto size = filesystem::file_size(path);
      if (size > max_bytes) {
         throw std::runtime_error("current file is larger than the limit");
      }
      std::ifstream input(path.string(), std::ios::binary);
      std::string text(static_cast<std::size_t>(size), '\0');
      if (!text.empty()) {
         input.read(text.data(), static_cast<std::streamsize>(text.size()));
      }
      if (static_cast<std::size_t>(input.gcount()) != text.size()) {
         throw std::runtime_error("cannot read current file");
      }
      return text;
   }

   inline filesystem::path executable_from(context& ctx) {
      const csbl::shared_ptr<path> located = ctx.find<path>();
      if (located) {
         return located->location();
      }
      return path().location();
   }

   template <typename Char>
   std::string argument_bytes(const std::basic_string<Char>& text) {
      std::string out;
      out.resize(text.size());
      for (std::size_t i = 0; i < text.size(); ++i) {
         out[i] = static_cast<char>(text[i]);
      }
      return out;
   }

   inline std::vector<std::string> arguments_from(context& ctx, const filesystem::path& executable) {
      const csbl::shared_ptr<args> values = ctx.find<args>();
      std::vector<std::string> arguments;
      if (!values) {
         arguments.push_back(executable.string());
         return arguments;
      }
      const auto stored = values->arg_vector();
      arguments.reserve(stored.size());
      for (const auto& argument : stored) {
         arguments.push_back(argument_bytes(argument));
      }
      if (arguments.empty()) {
         arguments.push_back(executable.string());
      }
      return arguments;
   }

}}} // boost::application::detail

namespace boost { namespace application {

   template <class Hash>
   void install(full_update, std::istream& package, const filesystem::path& destination,
      const Hash& hash, update_limits limits = {})
   {
      const std::string bytes = detail::read_package(package, limits);
      const std::string image = detail::image_from_package(bytes, update_kind_full, {}, limits, hash);
      detail::replace_file(destination, image);
   }

   inline void install(full_update, std::istream& package, const filesystem::path& destination,
      update_limits limits = {})
   {
      install(full_update{}, package, destination, application_sha256, limits);
   }

   template <class Hash>
   void install(delta_update, std::istream& package, const filesystem::path& current,
      const filesystem::path& destination, const Hash& hash, update_limits limits = {})
   {
      const std::string bytes = detail::read_package(package, limits);
      const std::string source = detail::read_limited(current, limits.max_bytes);
      const std::string image = detail::image_from_package(bytes, update_kind_delta, source, limits, hash);
      detail::replace_file(destination, image);
   }

   inline void install(delta_update, std::istream& package, const filesystem::path& current,
      const filesystem::path& destination, update_limits limits = {})
   {
      install(delta_update{}, package, current, destination, application_sha256, limits);
   }

   // Kind is taken from the package. current is read only for a delta.
   template <class Hash>
   void install(std::istream& package, const filesystem::path& destination,
      const filesystem::path& current, const Hash& hash, update_limits limits = {})
   {
      const std::string bytes = detail::read_package(package, limits);
      if (bytes.size() < update_header_size) {
         throw std::invalid_argument("not an update package");
      }
      std::string source;
      if (static_cast<unsigned char>(bytes[5]) == update_kind_delta) {
         source = detail::read_limited(current, limits.max_bytes);
      }
      const std::string image = detail::image_from_package(bytes, 0, source, limits, hash);
      detail::replace_file(destination, image);
   }

   inline void install(std::istream& package, const filesystem::path& destination,
      const filesystem::path& current, update_limits limits = {})
   {
      install(package, destination, current, application_sha256, limits);
   }

   inline void restart_process(const filesystem::path& executable, const std::vector<std::string>& arguments) {
      std::vector<std::string> owned = arguments;
      if (owned.empty()) {
         owned.push_back(executable.string());
      }
      std::vector<char*> argv;
      argv.reserve(owned.size() + 1u);
      for (std::string& argument : owned) {
         argv.push_back(argument.data());
      }
      argv.push_back(nullptr);

#if defined(BOOST_POSIX_API)
      ::execv(executable.c_str(), argv.data());
      throw std::runtime_error(std::string("restart failed: ") + std::strerror(errno));
#elif defined(BOOST_WINDOWS_API)
      ::_execv(executable.string().c_str(), argv.data());
      throw std::runtime_error(std::string("restart failed: ") + std::strerror(errno));
#else
      (void)argv;
      throw std::runtime_error("restart is not available on this platform");
#endif
   }

   // Holds the executable path and the argument vector. install() replaces
   // that executable. restart() re-executes it.
   class update_service {
   public:
      explicit update_service(context& ctx)
         : executable_(detail::executable_from(ctx))
         , arguments_(detail::arguments_from(ctx, executable_))
      {
      }

      update_service(filesystem::path executable, std::vector<std::string> arguments)
         : executable_(std::move(executable))
         , arguments_(std::move(arguments))
      {
      }

      const filesystem::path& executable() const {
         return executable_;
      }

      void install(std::istream& package, update_limits limits = {}) const {
         boost::application::install(package, executable_, executable_, limits);
      }

      void restart() const {
         restart_process(executable_, arguments_);
      }

   private:
      filesystem::path executable_;
      std::vector<std::string> arguments_;
   };

}} // boost::application

#endif

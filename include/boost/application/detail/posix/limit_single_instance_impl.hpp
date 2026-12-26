// limit_single_instance_impl.hpp --------------------------------------------//
// -----------------------------------------------------------------------------

// Copyright 2011-2012 Renato Tegon Forti

// Distributed under the Boost Software License, Version 1.0.
// See http://www.boost.org/LICENSE_1_0.txt

// -----------------------------------------------------------------------------

// Revision History
// 03-02-2012 dd-mm-yyyy - Initial Release

// -----------------------------------------------------------------------------

#ifndef BOOST_APPLICATION_IMPL_POSIX_LIMIT_SINGLE_INSTANCE_IMPL_HPP
#define BOOST_APPLICATION_IMPL_POSIX_LIMIT_SINGLE_INSTANCE_IMPL_HPP

#include <boost/application/config.hpp>
#include <boost/application/base_type.hpp>

#include <boost/algorithm/string.hpp>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <boost/lexical_cast.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/filesystem/operations.hpp>

#include <cerrno>
#include <cstdlib>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace boost { namespace application {

   template <typename CharType>
   class limit_single_instance_impl_ : noncopyable
   {

   public:

      typedef CharType char_type;
      typedef std::basic_string<char_type> string_type;

      limit_single_instance_impl_()
         : another_instance_(false)
         , fd_(-1)
      {
      }

      ~limit_single_instance_impl_()
      {
         release();
      }

      // Returns true when an instance already holds the lock. That includes
      // this object: a second lock() reports the instance it holds itself.
      //
      // flock belongs to the open file, not to the process. The daemon of
      // server mode inherits it across both forks, and a second descriptor in
      // the same process conflicts. A fcntl lock does neither. O_CLOEXEC lets
      // a re-executed program take the lock again.
      bool lock(const uuids::uuid& instance_id, boost::system::error_code &ec)
      {
#if BOOST_APPLICATION_WASM
         (void)instance_id;
         (void)ec;
         another_instance_ = false;
         return false;
#else
         if (fd_ >= 0) {
            another_instance_ = true;
            return true;
         }

         another_instance_ = false;
         name_ =
            boost::to_upper_copy(boost::lexical_cast<string_type>(instance_id));
         const boost::filesystem::path path =
            boost::filesystem::temp_directory_path() /
            (string_type("boost.application.") + name_ + ".lock");

         const int fd = ::open(path.c_str(),
            O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
         if (fd < 0) {
            ec = last_error_code();
            return false;
         }

         int locked;
         do {
            locked = ::flock(fd, LOCK_EX | LOCK_NB);
         } while (locked != 0 && errno == EINTR);

         if (locked == 0) {
            fd_ = fd;
            return false;
         }

         const int error = errno;
         ::close(fd);
         if (error == EWOULDBLOCK) {
            another_instance_ = true;
            return true;
         }

         ec = boost::system::error_code(error, boost::system::system_category());
         return false;
#endif
      }

      void release(bool force = false)
      {
         (void)force;
         if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
         }
         another_instance_ = false;
      }

      bool is_another_instance_running()
      {
         return another_instance_;
      }

   private:

      string_type name_;
      bool another_instance_;
      int fd_;
   };


   typedef limit_single_instance_impl_<character_types::char_type> limit_single_instance_impl;

}} // boost::application

#endif // BOOST_APPLICATION_IMPL_POSIX_LIMIT_SINGLE_INSTANCE_IMPL_HPP


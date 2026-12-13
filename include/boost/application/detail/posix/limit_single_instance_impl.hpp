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
#include <unistd.h>

namespace boost { namespace application {

   template <typename CharType>
   class limit_single_instance_impl_ : noncopyable
   {

   public:

      typedef CharType char_type;
      typedef std::basic_string<char_type> string_type;

      limit_single_instance_impl_()
         : owns_lock_(false)
         , fd_(-1)
      {
      }

      ~limit_single_instance_impl_()
      {
         release();
      }

      // Returns true when another process already holds the lock.
      bool lock(const uuids::uuid& instance_id, boost::system::error_code &ec)
      {
#if BOOST_APPLICATION_WASM
         (void)instance_id;
         (void)ec;
         owns_lock_ = false;
         return false;
#else
         name_ =
            boost::to_upper_copy(boost::lexical_cast<string_type>(instance_id));
         const boost::filesystem::path path =
            boost::filesystem::temp_directory_path() /
            (string_type("boost.application.") + name_ + ".lock");

         fd_ = ::open(path.c_str(), O_CREAT | O_RDWR, 0600);
         if (fd_ < 0) {
            ec = last_error_code();
            owns_lock_ = false;
            return false;
         }

         struct flock lock = {};
         lock.l_type = F_WRLCK;
         lock.l_whence = SEEK_SET;
         if (::fcntl(fd_, F_SETLK, &lock) == 0) {
            owns_lock_ = false;
            return false;
         }

         const int error = errno;
         ::close(fd_);
         fd_ = -1;
         if (error == EAGAIN || error == EACCES) {
            owns_lock_ = true;
            return true;
         }

         ec = boost::system::error_code(error, boost::system::system_category());
         owns_lock_ = false;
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
         owns_lock_ = false;
      }

      bool is_another_instance_running()
      {
         return owns_lock_;
      }

   private:

      string_type name_;
      bool owns_lock_;
      int fd_;
   };


   typedef limit_single_instance_impl_<character_types::char_type> limit_single_instance_impl;

}} // boost::application

#endif // BOOST_APPLICATION_IMPL_POSIX_LIMIT_SINGLE_INSTANCE_IMPL_HPP


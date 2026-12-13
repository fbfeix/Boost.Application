// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_SINGLE_INSTANCE_HPP
#define APPLICATION_SINGLE_INSTANCE_HPP

#include <filesystem>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>

namespace boost::application {

// Advisory record lock. The kernel drops it when this process exits, including
// after a crash. One live single_instance per file per process: closing any
// descriptor to the file releases the lock.
class single_instance {
public:
    explicit single_instance(const std::filesystem::path& path) {
        fd_ = ::open(path.c_str(), O_CREAT | O_RDWR, 0600);
        if (fd_ < 0) {
            throw std::system_error(errno, std::generic_category(), "single_instance");
        }

        struct flock lock = {};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        if (::fcntl(fd_, F_SETLK, &lock) == 0) {
            acquired_ = true;
            return;
        }

        const int error = errno;
        ::close(fd_);
        fd_ = -1;
        if (error != EAGAIN && error != EACCES) {
            throw std::system_error(error, std::generic_category(), "single_instance");
        }
    }

    single_instance(const single_instance&) = delete;
    single_instance& operator=(const single_instance&) = delete;

    ~single_instance() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }

    bool acquired() const noexcept { return acquired_; }

private:
    int fd_ = -1;
    bool acquired_ = false;
};

}  // namespace boost::application

#endif

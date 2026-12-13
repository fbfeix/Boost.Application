// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_PATH_HPP
#define APPLICATION_PATH_HPP

#include "platform.hpp"

#include <filesystem>
#include <optional>
#include <system_error>

namespace boost::application {

template <class Platform = native_platform>
std::optional<std::filesystem::path> executable_path() {
    if constexpr (!Platform::executable_symlink) {
        return std::nullopt;
    } else {
        std::error_code error;
        const std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", error);
        if (error) {
            throw std::system_error(error, "executable_path");
        }
        return path;
    }
}

}  // namespace boost::application

#endif

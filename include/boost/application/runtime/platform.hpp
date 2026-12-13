// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_APPLICATION_RUNTIME_PLATFORM_HPP
#define BOOST_APPLICATION_RUNTIME_PLATFORM_HPP

namespace boost::application {

struct linux_platform {
    static constexpr bool signals = true;
    static constexpr bool process_lock = true;
    static constexpr bool executable_symlink = true;
};

// No process signals, no advisory file lock, no /proc/self/exe.
struct wasm_platform {
    static constexpr bool signals = false;
    static constexpr bool process_lock = false;
    static constexpr bool executable_symlink = false;
};

#if defined(__EMSCRIPTEN__) || defined(__wasm__)
using native_platform = wasm_platform;
#else
using native_platform = linux_platform;
#endif

}  // namespace boost::application

#endif

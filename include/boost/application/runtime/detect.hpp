// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_DETECT_HPP
#define APPLICATION_DETECT_HPP

#include "config.hpp"

#include <concepts>

namespace boost::application {

template <class T>
concept has_stop = requires(T& app) {
    { app.stop() } -> std::convertible_to<bool>;
};

template <class T>
concept has_reload = requires(T& app) {
    { app.reload() } -> std::convertible_to<bool>;
};

template <class T>
concept has_instance_already_running = requires(T& app) {
    { app.instance_already_running() } -> std::convertible_to<bool>;
};

template <class T>
concept has_setup = requires(T& app, const config& cfg) { app.setup(cfg); };

}  // namespace boost::application

#endif

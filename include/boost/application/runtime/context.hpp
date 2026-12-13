// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_CONTEXT_HPP
#define APPLICATION_CONTEXT_HPP

#include "aspect_map.hpp"

#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace boost::application {

class context : public aspect_map {};

// One process-wide context. The static pointer lives on the type, so a
// second kind of context would get its own instance.
class global_context : public aspect_map {
public:
    static std::shared_ptr<global_context> create() {
        std::lock_guard lock(state::mutex);
        if (state::ptr) {
            throw std::logic_error("global context already exists");
        }
        state::ptr.reset(new global_context());
        return state::ptr;
    }

    static std::shared_ptr<global_context> get() {
        std::lock_guard lock(state::mutex);
        if (!state::ptr) {
            throw std::logic_error("global context does not exist");
        }
        return state::ptr;
    }

    static void destroy() {
        std::lock_guard lock(state::mutex);
        if (!state::ptr) {
            throw std::logic_error("global context does not exist");
        }
        state::ptr.reset();
    }

private:
    global_context() = default;

    struct state {
        static inline std::shared_ptr<global_context> ptr{};
        static inline std::mutex mutex{};
    };
};

}  // namespace boost::application

#endif

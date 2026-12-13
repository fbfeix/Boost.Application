// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_HANDLER_HPP
#define APPLICATION_HANDLER_HPP

#include <functional>
#include <stdexcept>
#include <utility>

namespace boost::application {

struct termination_tag {};
struct reload_tag {};
struct instance_running_tag {};

// The tag is the aspect key. The same storage serves stop, reload and the
// single-instance decision because the map distinguishes them by type.
template <class Tag>
class callback_aspect {
public:
    explicit callback_aspect(std::function<bool()> callback) : callback_(std::move(callback)) {
        if (!callback_) {
            throw std::invalid_argument("callback is empty");
        }
    }

    bool operator()() const { return callback_(); }

private:
    std::function<bool()> callback_;
};

using termination_handler = callback_aspect<termination_tag>;
using reload_handler = callback_aspect<reload_tag>;
using instance_running_handler = callback_aspect<instance_running_tag>;

}  // namespace boost::application

#endif

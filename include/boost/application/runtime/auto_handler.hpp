// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_AUTO_HANDLER_HPP
#define APPLICATION_AUTO_HANDLER_HPP

#include "context.hpp"
#include "detect.hpp"
#include "handler.hpp"

#include <memory>
#include <type_traits>
#include <utility>

namespace boost::application {
namespace detail {

template <class Application>
struct bound_to_context : Application {
    template <class... Args>
    explicit bound_to_context(context& ctx, Args&&... args)
        : Application(ctx, std::forward<Args>(args)...) {}
};

template <class Application>
struct bound_without_context : Application {
    template <class... Args>
    explicit bound_without_context(context&, Args&&... args)
        : Application(std::forward<Args>(args)...) {}
};

template <class Application>
using application_base = std::conditional_t<
    std::is_constructible_v<Application, context&>,
    bound_to_context<Application>,
    bound_without_context<Application>>;

}  // namespace detail

// Registers stop, reload and instance_already_running when the application
// has them. if constexpr drops the call for a missing method, so that method
// is never instantiated.
template <class Application>
class auto_handler : public detail::application_base<Application> {
public:
    template <class... Args>
    explicit auto_handler(context& ctx, Args&&... args)
        : detail::application_base<Application>(ctx, std::forward<Args>(args)...) {
        bind(ctx);
    }

private:
    void bind(context& ctx) {
        if constexpr (has_stop<Application>) {
            ctx.insert<termination_handler>(std::make_shared<termination_handler>(
                [this] { return static_cast<Application*>(this)->stop(); }));
        }
        if constexpr (has_reload<Application>) {
            ctx.insert<reload_handler>(std::make_shared<reload_handler>(
                [this] { return static_cast<Application*>(this)->reload(); }));
        }
        if constexpr (has_instance_already_running<Application>) {
            ctx.insert<instance_running_handler>(std::make_shared<instance_running_handler>(
                [this] { return static_cast<Application*>(this)->instance_already_running(); }));
        }
    }
};

}  // namespace boost::application

#endif

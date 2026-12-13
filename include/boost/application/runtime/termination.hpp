// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_TERMINATION_HPP
#define APPLICATION_TERMINATION_HPP

#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace boost::application {

class termination_request {
public:
    void wait() {
        std::unique_lock lock(mutex_);
        cv_.wait(lock, [this] { return source_.stop_requested(); });
    }

    void request() {
        {
            std::lock_guard lock(mutex_);
            source_.request_stop();
        }
        cv_.notify_all();
    }

    std::stop_token token() const { return source_.get_token(); }

    bool stop_requested() const { return source_.stop_requested(); }

private:
    std::stop_source source_;
    std::mutex mutex_;
    std::condition_variable cv_;
};

}  // namespace boost::application

#endif

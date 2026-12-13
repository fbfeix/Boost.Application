// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_APPLICATION_RUNTIME_ARGS_HPP
#define BOOST_APPLICATION_RUNTIME_ARGS_HPP

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace boost::application {

// Owns the argument strings. argv() stays valid until this object is moved.
class args {
public:
    args(int argc, char** argv) {
        if (argc < 0) {
            throw std::invalid_argument("argc");
        }
        values_.reserve(static_cast<std::size_t>(argc));
        for (int index = 0; index < argc; ++index) {
            values_.emplace_back(argv[index] != nullptr ? argv[index] : "");
        }
        rebuild();
    }

    args(const args&) = delete;
    args& operator=(const args&) = delete;

    args(args&& other) noexcept : values_(std::move(other.values_)) {
        rebuild();
        other.argv_.clear();
    }

    args& operator=(args&& other) noexcept {
        values_ = std::move(other.values_);
        rebuild();
        other.argv_.clear();
        return *this;
    }

    int argc() const { return static_cast<int>(values_.size()); }

    char** argv() { return argv_.data(); }

    const std::vector<std::string>& arguments() const { return values_; }

private:
    void rebuild() {
        argv_.clear();
        argv_.reserve(values_.size() + 1);
        for (std::string& value : values_) {
            argv_.push_back(value.data());
        }
        argv_.push_back(nullptr);
    }

    std::vector<std::string> values_;
    std::vector<char*> argv_;
};

}  // namespace boost::application

#endif

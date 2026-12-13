// Copyright 2026 Felix Astner
// Distributed under the Boost Software License, Version 1.0.

#ifndef APPLICATION_ASPECT_MAP_HPP
#define APPLICATION_ASPECT_MAP_HPP

#include <memory>
#include <mutex>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <utility>

namespace boost::application {

// One entry per type. The map keeps a type-erased pointer and casts it back
// on find. insert keeps the first value; exchange replaces it and returns
// the previous one.
class aspect_map {
public:
    template <class T>
    std::shared_ptr<T> find() const {
        std::lock_guard lock(mutex_);
        const auto it = aspects_.find(key<T>());
        if (it == aspects_.end()) {
            return nullptr;
        }
        return std::static_pointer_cast<T>(it->second);
    }

    template <class T>
    bool contains() const {
        return static_cast<bool>(find<T>());
    }

    template <class T>
    std::shared_ptr<T> insert(std::shared_ptr<T> aspect) {
        require_present(aspect);
        std::lock_guard lock(mutex_);
        const auto it = aspects_.find(key<T>());
        if (it != aspects_.end()) {
            return std::static_pointer_cast<T>(it->second);
        }
        aspects_.emplace(key<T>(), aspect);
        return nullptr;
    }

    template <class T>
    std::shared_ptr<T> exchange(std::shared_ptr<T> aspect) {
        require_present(aspect);
        std::lock_guard lock(mutex_);
        std::shared_ptr<T> previous;
        const auto it = aspects_.find(key<T>());
        if (it != aspects_.end()) {
            previous = std::static_pointer_cast<T>(it->second);
            aspects_.erase(it);
        }
        aspects_.emplace(key<T>(), std::move(aspect));
        return previous;
    }

    template <class T>
    std::shared_ptr<T> erase() {
        std::lock_guard lock(mutex_);
        const auto it = aspects_.find(key<T>());
        if (it == aspects_.end()) {
            return nullptr;
        }
        auto previous = std::static_pointer_cast<T>(it->second);
        aspects_.erase(it);
        return previous;
    }

    std::size_t size() const {
        std::lock_guard lock(mutex_);
        return aspects_.size();
    }

    bool empty() const {
        std::lock_guard lock(mutex_);
        return aspects_.empty();
    }

    void clear() {
        std::lock_guard lock(mutex_);
        aspects_.clear();
    }

private:
    template <class T>
    static std::type_index key() {
        return std::type_index(typeid(T));
    }

    static void require_present(const std::shared_ptr<void>& aspect) {
        if (!aspect) {
            throw std::invalid_argument("aspect is empty");
        }
    }

    mutable std::mutex mutex_;
    std::unordered_map<std::type_index, std::shared_ptr<void>> aspects_;
};

}  // namespace boost::application

#endif

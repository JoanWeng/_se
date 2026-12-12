#pragma once

#include <engine/Types.h>

#include <memory>
#include <utility>

namespace engine {

template<typename T>
class ResourceCache;

// 資產 Handle:資源釋放後,所有副本都會變成無效(IsValid() == false)。
template<typename T>
class Handle {
public:
    Handle() = default;

    bool IsValid() const {
        const auto token = m_Alive.lock();
        return token && *token && m_Resource != nullptr;
    }

    explicit operator bool() const { return IsValid(); }

    T* Get() const { return IsValid() ? m_Resource.get() : nullptr; }
    Ref<T> GetRef() const { return IsValid() ? m_Resource : nullptr; }

    T* operator->() const { return Get(); }
    T& operator*() const { return *Get(); }

    u64 GetID() const { return m_ID; }

    bool operator==(const Handle& other) const {
        return m_ID == other.m_ID && m_Resource == other.m_Resource;
    }
    bool operator!=(const Handle& other) const { return !(*this == other); }

private:
    template<typename>
    friend class ResourceCache;

    Handle(Ref<T> resource, std::shared_ptr<bool> alive, u64 id)
        : m_Resource(std::move(resource)), m_Alive(alive), m_ID(id) {}

    Ref<T> m_Resource;
    std::weak_ptr<bool> m_Alive;
    u64 m_ID = 0;
};

} // namespace engine

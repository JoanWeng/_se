#pragma once

#include <engine/Types.h>
#include <engine/resource/Handle.h>

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine {

// 以字串 key 快取資源:相同 key 只會呼叫 loader 一次。
template<typename T>
class ResourceCache {
public:
    using Loader = std::function<Ref<T>(const std::string& key)>;

    struct Stats {
        u32 Loads = 0; // loader 實際執行次數
        u32 Hits = 0;  // 命中快取的次數
    };

    ResourceCache() = default;
    explicit ResourceCache(Loader loader) : m_Loader(std::move(loader)) {}

    void SetLoader(Loader loader) { m_Loader = std::move(loader); }

    Handle<T> Load(const std::string& key) {
        const auto existing = m_KeyToID.find(key);
        if (existing != m_KeyToID.end()) {
            ++m_Stats.Hits;
            return m_ByID.at(existing->second).ResourceHandle;
        }

        if (!m_Loader) {
            return {};
        }

        Ref<T> resource = m_Loader(key);
        if (!resource) {
            return {};
        }

        auto alive = std::make_shared<bool>(true);
        Handle<T> handle(resource, alive, m_NextID++);

        Entry entry;
        entry.Key = key;
        entry.Alive = std::move(alive);
        entry.ResourceHandle = handle;

        m_KeyToID.emplace(key, handle.GetID());
        m_ByID.emplace(handle.GetID(), std::move(entry));

        ++m_Stats.Loads;
        return handle;
    }

    // 釋放後 Handle 失效;其他持有同資源的 Handle 副本也會一起失效。
    bool Release(Handle<T> handle) {
        const auto entry = m_ByID.find(handle.GetID());
        if (entry == m_ByID.end() || !handle.IsValid()) {
            return false;
        }

        *entry->second.Alive = false;
        m_KeyToID.erase(entry->second.Key);
        m_ByID.erase(entry);
        return true;
    }

    void Clear() {
        for (auto& [id, entry] : m_ByID) {
            (void)id;
            *entry.Alive = false;
        }
        m_KeyToID.clear();
        m_ByID.clear();
    }

    bool IsLoaded(const std::string& key) const {
        return m_KeyToID.find(key) != m_KeyToID.end();
    }

    u32 GetResourceCount() const { return static_cast<u32>(m_ByID.size()); }
    const Stats& GetStats() const { return m_Stats; }
    void ResetStats() { m_Stats = {}; }

    // 回傳資源對應的 key;Handle 無效或不在快取中時回傳空字串。
    std::string GetKey(Handle<T> handle) const {
        if (!handle.IsValid()) {
            return {};
        }
        const auto entry = m_ByID.find(handle.GetID());
        if (entry == m_ByID.end()) {
            return {};
        }
        return entry->second.Key;
    }

    // 依 key 排序的 key 列表(除錯/測試用)。
    std::vector<std::string> GetKeys() const {
        std::vector<std::string> keys;
        keys.reserve(m_KeyToID.size());
        for (const auto& [key, id] : m_KeyToID) {
            (void)id;
            keys.push_back(key);
        }
        return keys;
    }

private:
    struct Entry {
        std::string Key;
        std::shared_ptr<bool> Alive;
        Handle<T> ResourceHandle;
    };

    Loader m_Loader;
    std::unordered_map<std::string, u64> m_KeyToID;
    std::unordered_map<u64, Entry> m_ByID;
    u64 m_NextID = 1;
    Stats m_Stats;
};

} // namespace engine

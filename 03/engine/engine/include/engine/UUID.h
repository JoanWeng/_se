#pragma once

#include <engine/Types.h>

#include <string>

namespace engine {

// 64-bit 隨機識別碼,供 Entity 的 ID component 與未來場景序列化使用。
class UUID {
public:
    UUID() = default;
    explicit UUID(u64 value) : m_Value(value) {}

    static UUID Generate();
    static UUID FromString(const std::string& text);

    u64 GetValue() const { return m_Value; }
    std::string ToString() const;

    bool operator==(const UUID& other) const { return m_Value == other.m_Value; }
    bool operator!=(const UUID& other) const { return !(*this == other); }

private:
    u64 m_Value = 0;
};

} // namespace engine

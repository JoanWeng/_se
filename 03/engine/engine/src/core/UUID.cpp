#include <engine/UUID.h>

#include <cstdio>
#include <random>

namespace engine {

UUID UUID::Generate() {
    // 每個執行緒只初始化一次,避免每次建立 Entity 都開啟 random_device。
    static thread_local std::mt19937_64 generator(std::random_device{}());
    static thread_local std::uniform_int_distribution<u64> distribution;

    u64 value = distribution(generator);
    if (value == 0) {
        value = 1;
    }
    return UUID(value);
}

std::string UUID::ToString() const {
    char buffer[17];
    std::snprintf(buffer, sizeof(buffer), "%016llx",
                  static_cast<unsigned long long>(m_Value));
    return std::string(buffer);
}

UUID UUID::FromString(const std::string& text) {
    try {
        return UUID(std::stoull(text, nullptr, 16));
    } catch (const std::exception&) {
        return UUID(0);
    }
}

} // namespace engine

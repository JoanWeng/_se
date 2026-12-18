#pragma once

#include <algorithm>

namespace engine {

// 編輯器 UI 依 1280x720 基準等比縮放:16:9 滿版、其他比例維持等比,限制在 0.75..3.0。
inline float ComputeUiScale(float width, float height) {
    if (width <= 0.0f || height <= 0.0f) {
        return 1.0f;
    }
    return std::clamp(std::min(width / 1280.0f, height / 720.0f), 0.75f, 3.0f);
}

} // namespace engine

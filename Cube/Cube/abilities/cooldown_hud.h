#pragma once

#include "../cube.h"

inline std::string cooldownLabel(const std::string& label, float remaining, const char* ready = " READY") {
    if (remaining <= 0.0f) return label + ready;
    const int seconds = static_cast<int>(ceilf(remaining));
    return label + " " + std::to_string(seconds) + "S";
}

inline void drawCooldownRow(Batch2D& batch, int width, float scale, int row, const std::string& label,
                            float remaining, const char* ready = " READY") {
    const std::string text = cooldownLabel(label, remaining, ready);
    drawText(batch, width - textWidth(text, scale) - 12.0f * scale, row * scale, scale, text, glm::vec4(0.93f));
}

#pragma once

#include "cube.h"

inline bool hasSpecialAugment(SpecialAugment special) {
    return (stats.specialAugments & (1u << static_cast<unsigned>(special))) != 0;
}

inline float specialCooldown(float seconds) {
    if (seconds < 2.0f || !hasSpecialAugment(SpecialAugment::QuickReuse)) return seconds;
    return seconds - std::min(seconds * 0.20f, 2.0f);
}

inline float specialDuration(float seconds) {
    return hasSpecialAugment(SpecialAugment::Lingering) ? seconds * 1.30f : seconds;
}

inline float specialPush(float meters) {
    return hasSpecialAugment(SpecialAugment::Impact) ? meters * 1.35f : meters;
}

inline float specialRadius(float meters) {
    return hasSpecialAugment(SpecialAugment::Impact) ? meters * 1.20f : meters;
}

inline float specialTravel(float meters) {
    return hasSpecialAugment(SpecialAugment::Momentum) ? meters * 1.25f : meters;
}

inline float specialPrep(float seconds) {
    return hasSpecialAugment(SpecialAugment::QuickPrep) ? seconds * 0.75f : seconds;
}

inline glm::vec3 twinShotDirection(glm::vec3 direction) {
    const glm::vec3 cross = glm::cross(direction, glm::vec3(0, 1, 0));
    const glm::vec3 side = glm::dot(cross, cross) > 1e-6f ? glm::normalize(cross) : glm::vec3(1, 0, 0);
    return glm::normalize(direction + side * 0.025f);
}

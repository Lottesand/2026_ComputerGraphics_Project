// 능력 1 캡틴 아메리카: 테스트(tests.cpp)가 상태를 들여다보려고 여는 헤더. 다른 능력은 헤더 없이 cpp 하나로 충분하다
#pragma once
#include "../cube.h"

enum ShieldMode { SH_HELD = 0, SH_OUT, SH_WAIT, SH_BACK, SH_RICO, SH_HOME };

struct CapState {
    float meleeT = 0.0f, meleeCd = 0.0f;    // 근접 동작 남은 시간, 다음 공격까지
    int meleeSide = 0;                      // 0 오른손 방패(맨손이면 오른 주먹), 1 왼손 주먹
    bool guarding = false;
    float guardT = 0.0f, guardLock = 0.0f, guardRegen = 0.0f;
    int guardHits = 0;
    int shield = SH_HELD;
    glm::vec3 sPos{ 0.0f }, sDir{ 0, 0, -1 }, sStart{ 0.0f };
    float sTravel = 0.0f, sTime = 0.0f, spin = 0.0f;
    int bounces = 0;
    bool retToStart = true;
    float eCd = 0.0f, qCd = 0.0f;
};

extern CapState cap;
extern const int GUARD_MAX;
extern const float E_COOLDOWN, Q_COOLDOWN;
void capMelee();

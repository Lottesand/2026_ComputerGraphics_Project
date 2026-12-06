// 적 해금 (DESIGN.md 3절, 2026-12-06 확정): 적 종류는 방이 아니라 "지금까지 얻은 능력" 으로 정해진다.
//   시작은 ① 돌격병만. 능력마다 그 능력으로 상대하기 좋은 적 하나를 연다 (아래 표). 같은 적을 여는 능력을 둘째로 얻으면
//   그 적의 강화형이 섞이기 시작한다. 해금 상태는 방에 들어갈 때 찍어 두므로, 능력을 얻으면 "다음 방" 부터 바뀐다.
//   돌연변이(1.5배, HP 5)는 방 2개를 깬 뒤 웨이브마다 가끔 하나. 마리오(돌연변이를 여는 능력)를 얻으면 더 자주.
#include "cube.h"

// 능력(item 0..12) → 여는 적 (debugSpawnEnemy 번호: 2 사수 3 투척 4 저격 5 방패 6 드론 7 자폭 8 파랑 자폭 드론, 9 = 돌연변이)
static const int ABILITY_ENEMY[ITEM_COUNT] = {
    5,  // 1 캡틴: 방패병 (방패 던지기·튕기기로 뒤를 친다)
    6,  // 2 트레이서: 드론 (연사)
    2,  // 3 겐지: 사수 (튕겨내기)
    3,  // 4 스티브: 투척병 (골렘이 막는다)
    7,  // 5 도라에몽: 자폭병 (공기포로 밀어낸다)
    4,  // 6 야스오: 저격수 (바람 장막)
    9,  // 7 마리오: 돌연변이 (거대화로 밟는다)
    8,  // 8 프로존: 파랑 자폭 드론 (얼려 세운다)
    5,  // 9 포: 방패병 (배치기로 밀어 넘긴다)
    3,  // 10 해리: 투척병 (프로테고)
    4,  // 11 배그: 저격수 (저격 대 저격)
    7,  // 12 치이카와: 자폭병 (밀쳐 낸다)
    8,  // 13 오공: 파랑 자폭 드론 (늘린 봉)
};
static const char* ENEMY_NAME[10] = { "", "CHARGER", "GUNNER", "THROWER", "SNIPER", "SHIELD", "DRONE", "BOMBER", "KAMIKAZE DRONE", "MUTANT" };

static int unlockLevel[10] = { 0, 1 };      // 방에 들어올 때 찍은 값: 0 잠김, 1 풀림, 2 강화형도
static bool freshKind[10];                   // 이 방에서 처음 풀린 것 (첫 웨이브에 더 섞는다)

int enemyUnlockLevel(int k) { return k >= 0 && k < 10 ? unlockLevel[k] : 0; }

std::string refreshEnemyUnlocks() {
    int lv[10] = { 0, 1 };
    for (int i = 0; i < ITEM_COUNT; ++i)
        if (abilityObtained(i)) lv[ABILITY_ENEMY[i]] = std::min(2, lv[ABILITY_ENEMY[i]] + 1);
    std::string news;
    for (int k = 1; k < 10; ++k) {
        freshKind[k] = lv[k] > unlockLevel[k];
        if (freshKind[k]) news += (news.empty() ? "" : ", ") + std::string(lv[k] == 2 ? "ELITE " : "") + ENEMY_NAME[k];
        unlockLevel[k] = lv[k];
    }
    return news;
}

// 이번 웨이브의 적 count 개. 돌격병은 늘 조금 더 많고, 이 방에서 처음 풀린 적은 첫 웨이브에 세 배로 섞는다
std::vector<int> waveEnemyKinds(int wave, int count) {
    float w[9] = {};
    float total = 0.0f;
    for (int k = 1; k <= 8; ++k) {
        if (!unlockLevel[k]) continue;
        w[k] = (k == 1 ? 2.0f : 1.0f) * (freshKind[k] && wave == 1 ? 3.0f : 1.0f);
        total += w[k];
    }
    std::vector<int> ks;
    for (int i = 0; i < count; ++i) {
        float r = frand(0.0f, total);
        int k = 1;
        for (int j = 1; j <= 8; ++j) {
            if (w[j] <= 0.0f) continue;
            k = j;
            if ((r -= w[j]) < 0.0f) break;
        }
        ks.push_back(k);
    }
    return ks;
}

bool enemyEliteRoll(int k) { return k >= 1 && k <= 8 && unlockLevel[k] >= 2 && frand(0.0f, 1.0f) < 0.5f; }

// 웨이브마다 돌연변이가 하나 나올 확률: 깬 방 2개부터 5%, 방마다 1%씩 최대 15%. 마리오를 얻었으면 두 배
float mutantChance() {
    int cleared = 0;
    for (int c = 0; c < 27; ++c) cleared += c != HUB_CELL && roomCleared[c];
    if (cleared < 2) return 0.0f;
    return std::min(0.15f, 0.05f + 0.01f * (cleared - 2)) * (1.0f + unlockLevel[9]);
}

void resetEnemyUnlocks() {
    for (int k = 0; k < 10; ++k) { unlockLevel[k] = k == 1; freshKind[k] = false; }
}

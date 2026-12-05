// 증강: 방을 깰 때마다 3개 중 하나를 골라 이번 판 동안 플레이어를 영구 강화한다 (R 로 처음부터 하면 초기화)
#include "cube.h"

Stats stats;
std::vector<Augment> augments;      // 단계별로 펼친 전체 목록 (같은 계열은 I, II, III ... 순서)
std::vector<int> ownedAugments;     // 고른 순서
bool augPicking = false;
bool augPickupActive = false;       // 방을 깨면 나오는 증강 물체가 지금 방에 있는지
glm::vec3 augPickupPos(0.0f);
static bool clearedForAugments[27], specialReward[27];
static int combatClears = 0;
static bool augTaken[27];           // 그 방(칸)의 증강을 이미 받았는지. 방을 나갔다 와도 안 받았으면 다시 나온다
int augOffer[3] = { -1, -1, -1 }, augOfferCount = 0;
static std::vector<bool> augOffered;    // 한 번이라도 후보로 나왔는지 (안 나온 것부터 보여준다)

// 계열마다 단계 수와 한 단계의 효과. 단계는 앞 단계를 가져야 후보에 나온다
// 특수 계열은 전투 방 3, 6, 9번째 클리어 보상에 한 장씩 등장한다.
struct AugLine { const char* name; const char* desc; int tiers; bool skill; void (*apply)(Stats&); };

template<SpecialAugment special>
static void grantSpecial(Stats& stats) {
    stats.specialAugments |= 1u << static_cast<unsigned>(special);
}

static const AugLine LINES[] = {
    { "FIRE RATE", "FIRE RATE +10%", 5, false, [](Stats& s) { s.fireInterval *= 0.9f; } },
    { "BULLET SPEED", "BULLET SPEED +15%", 4, false, [](Stats& s) { s.bulletSpeed *= 1.15f; } },
    { "PIERCE", "BULLETS PIERCE +1 ENEMY", 3, false, [](Stats& s) { s.pierce += 1; } },
    { "MULTISHOT", "+1 BULLET PER SHOT", 3, false, [](Stats& s) { s.pellets += 1; } },
    { "MAX HP", "MAX HP +1 (AND HEAL 1)", 5, false, [](Stats& s) { s.maxHp += 1; } },
    { "MOVE SPEED", "MOVE SPEED +8%", 4, false, [](Stats& s) { s.moveMul *= 1.08f; } },
    { "SPRINT", "SPRINT SPEED +10%", 3, false, [](Stats& s) { s.sprintMul *= 1.1f; } },
    { "JUMP", "JUMP POWER +12%", 3, false, [](Stats& s) { s.jump *= 1.12f; } },
    { "FOCUS TIME", "BULLET TIME DRAINS 15% SLOWER", 4, false, [](Stats& s) { s.focusDrain *= 0.85f; } },
    { "FOCUS REGEN", "BULLET TIME REFILLS 20% FASTER", 3, false, [](Stats& s) { s.focusRegen *= 1.2f; } },
    { "WEB RANGE", "WEB RANGE +12%", 4, false, [](Stats& s) { s.grappleRange *= 1.12f; } },
    { "WEB DASH", "SWING DASH SPEED +12%", 4, false, [](Stats& s) { s.dash *= 1.12f; } },
    { "SWING POWER", "SWING BOOST +20%  MAX SPEED +10%", 3, false, [](Stats& s) { s.pump *= 1.2f; s.swingMax *= 1.1f; } },
    { "AIR CONTROL", "SWING STEERING +25%", 3, false, [](Stats& s) { s.steer *= 1.25f; } },
    { "RELEASE POP", "RELEASE LAUNCH +30%", 2, false, [](Stats& s) { s.releasePop *= 1.3f; } },
    { "RECOVERY", "HEAL 1 HP ON ROOM CLEAR", 2, false, [](Stats& s) { s.clearHeal += 1; } },
    { "VAMPIRE", "HEAL 1 HP EVERY N KILLS (12/9/6)", 3, false, [](Stats& s) { s.killsPerHeal = s.killsPerHeal == 0 ? 12 : s.killsPerHeal - 3; } },
    { "TWIN SHOT", "DOUBLE DIRECT HERO PROJECTILES. EXTRA SHOTS DEAL HALF DAMAGE.", 1, true, grantSpecial<SpecialAugment::TwinShot> },
    { "QUICK REUSE", "HERO COOLDOWNS OF 2S OR MORE: -20%, UP TO 2S OFF.", 1, true, grantSpecial<SpecialAugment::QuickReuse> },
    { "LINGERING", "HERO SUMMONS AND PLACED EFFECTS LAST 30% LONGER.", 1, true, grantSpecial<SpecialAugment::Lingering> },
    { "IMPACT", "HERO KNOCKBACK DISTANCE +35%. AREA ATTACK RADIUS +20%.", 1, true, grantSpecial<SpecialAugment::Impact> },
    { "MOMENTUM", "HERO MOVEMENT SKILLS TRAVEL 25% FARTHER.", 1, true, grantSpecial<SpecialAugment::Momentum> },
    { "QUICK PREP", "HERO HOLD AND CHARGE TIMES -25%.", 1, true, grantSpecial<SpecialAugment::QuickPrep> },
};
const int AUG_LINE_COUNT = (int)(sizeof(LINES) / sizeof(LINES[0]));

static const char* roman(int n) {
    static const char* r[] = { "", "I", "II", "III", "IV", "V", "VI" };
    return n >= 0 && n <= 6 ? r[n] : "?";
}

void initAugments() {
    augments.clear();
    for (int l = 0; l < AUG_LINE_COUNT; ++l)
        for (int t = 1; t <= LINES[l].tiers; ++t)
            augments.push_back({ std::string(LINES[l].name) + (LINES[l].skill ? "" : std::string(" ") + roman(t)), LINES[l].desc, l, t, LINES[l].skill });
    resetAugments();
}

void resetAugments() {
    stats = Stats{};
    combatClears = 0;
    std::fill_n(clearedForAugments, 27, false);
    std::fill_n(specialReward, 27, false);
    ownedAugments.clear();
    augOffered.assign(augments.size(), false);
    augPicking = false;
    augOfferCount = 0;
    augPickupActive = false;
    for (bool& t : augTaken) t = false;
}

// 깬 방에서 아직 증강을 안 받았으면 바닥의 빈 자리에 증강 물체를 놓는다.
// 바닥 가운데는 아래층으로 가는 포털 자리라 반지름 8 부터 바깥으로 찾는다
void recordAugmentClear(int cell) {
    if (cell < 0 || cell >= 27 || cell == HUB_CELL || clearedForAugments[cell]) return;
    clearedForAugments[cell] = true;
    ++combatClears;
    specialReward[cell] = combatClears <= 9 && combatClears % 3 == 0;
}

void placeAugmentPickup() {
    augPickupActive = currentCell != HUB_CELL && roomCleared[currentCell] && !augTaken[currentCell];
    if (!augPickupActive) return;
    augPickupPos = glm::vec3(8.0f, 0.0f, 0.0f);
    for (int ring = 0; ring < 7; ++ring) {
        bool found = false;
        for (int k = 0; k < 8 && !found; ++k) {
            float ang = k * PI * 0.25f + ring * 0.4f, rad = 8.0f + ring * 2.5f;
            glm::vec3 p(cosf(ang) * rad, 0.0f, sinf(ang) * rad);
            if (spotIsFree(p, 1.0f)) { augPickupPos = p; found = true; }
        }
        if (found) break;
    }
    augPickupPos.y = standHeightAt(augPickupPos, 0.6f);
}

bool nearAugmentPickup() {
    return augPickupActive && !player.dead && glm::length(player.pos + glm::vec3(0, 0.9f, 0) - (augPickupPos + glm::vec3(0, 1.2f, 0))) < 3.2f;
}

// F: 증강 물체 가까이에서 누르면 카드 3장을 연다
void tryInteract() {
    if (nearEncounter()) { collectEncounter(); return; }
    if (!nearAugmentPickup()) return;
    startAugmentPick();
    if (!augPicking) { augTaken[currentCell] = true; augPickupActive = false; }   // 더 고를 게 없음
}

int augLineTier(int line) {
    int t = 0;
    for (int i : ownedAugments) if (augments[i].line == line) t = std::max(t, augments[i].tier);
    return t;
}

const char* augLineName(int line) { return LINES[line].name; }
int augLineTiers(int line) { return LINES[line].tiers; }

// 방 클리어 직후: 가질 수 있는 것(안 가진 것 + 앞 단계 보유) 중 3개. 아직 후보로 안 나온 것을 먼저 고른다
static bool compatibleSpecial(int index) {
    // Hero IDs are one-based; inventory item IDs are zero-based.
    constexpr auto hero = [](int id) { return 1u << (id - 1); };
    constexpr unsigned eligible[] = {
        hero(3) | hero(4) | hero(5) | hero(7) | hero(8) | hero(10),
        hero(1) | hero(2) | hero(3) | hero(4) | hero(5) | hero(6) | hero(7) | hero(8) |
            hero(9) | hero(10) | hero(11) | hero(12) | hero(13),
        hero(4) | hero(5) | hero(6) | hero(8) | hero(10) | hero(12) | hero(13),
        hero(1) | hero(2) | hero(4) | hero(5) | hero(7) | hero(8) | hero(9) |
            hero(10) | hero(11) | hero(12) | hero(13),
        hero(2) | hero(3) | hero(5) | hero(6) | hero(7) | hero(8) | hero(9) | hero(10) | hero(12) | hero(13),
        hero(4) | hero(5) | hero(8) | hero(10) | hero(11) | hero(13)
    };
    const int special = augments[index].line - (AUG_LINE_COUNT - static_cast<int>(std::size(eligible)));
    for (int slot : invSlots)
        if (slot >= 0 && slot < ITEM_COUNT && (eligible[special] & (1u << slot))) return true;
    return false;
}

void startAugmentPick() {
    std::vector<int> fresh, seen, special, compatible;
    for (int i = 0; i < (int)augments.size(); ++i) {
        const Augment& a = augments[i];
        if (std::find(ownedAugments.begin(), ownedAugments.end(), i) != ownedAugments.end()) continue;
        if (augLineTier(a.line) != a.tier - 1) continue;
        if (a.skill) {
            if (!specialReward[currentCell]) continue;
            if (compatibleSpecial(i)) compatible.push_back(i);
            if (!augOffered[i]) special.push_back(i);
        } else {
            (augOffered[i] ? seen : fresh).push_back(i);
        }
    }
    std::shuffle(fresh.begin(), fresh.end(), rng);
    std::shuffle(seen.begin(), seen.end(), rng);
    fresh.insert(fresh.end(), seen.begin(), seen.end());
    if (!compatible.empty()) {
        std::shuffle(compatible.begin(), compatible.end(), rng);
        std::stable_partition(compatible.begin(), compatible.end(), [](int i) { return !augOffered[i]; });
        special = std::move(compatible);
    } else {
        std::shuffle(special.begin(), special.end(), rng);
    }
    augOfferCount = std::min(special.empty() ? 3 : 2, static_cast<int>(fresh.size()));
    std::copy_n(fresh.begin(), augOfferCount, augOffer);
    if (!special.empty()) {
        augOffer[augOfferCount++] = special.front();
    }
    for (int k = 0; k < augOfferCount; ++k) augOffered[augOffer[k]] = true;
    if (augOfferCount == 0) return;     // 더 고를 게 없으면 넘어간다
    augPicking = true;
    glfwSetInputMode(gWindow, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
}

void chooseAugment(int k) {
    if (!augPicking || k < 0 || k >= augOfferCount) return;
    int id = augOffer[k];
    int oldMax = stats.maxHp;
    LINES[augments[id].line].apply(stats);
    player.hp = std::min(stats.maxHp, player.hp + std::max(0, stats.maxHp - oldMax));
    ownedAugments.push_back(id);
    augPicking = false;
    augTaken[currentCell] = true;
    augPickupActive = false;
    bannerText = "AUGMENT - " + augments[id].name;
    bannerT = 2.5f;
    glfwSetInputMode(gWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    firstMouse = true;
}

// 카드 i 의 화면 사각형 (HUD 픽셀 좌표, y 위 방향). 그리기와 클릭 판정이 같이 쓴다
void augmentCardRect(int i, int w, int h, float& x, float& y, float& cw, float& ch) {
    float ui = h / 720.0f;
    cw = 300.0f * ui;
    ch = 190.0f * ui;
    float gap = 30.0f * ui, total = augOfferCount * cw + (augOfferCount - 1) * gap;
    x = w * 0.5f - total * 0.5f + i * (cw + gap);
    y = h * 0.5f - ch * 0.5f - 20.0f * ui;
}

int augmentCardAt(double fbX, double fbY, int w, int h) {
    for (int i = 0; i < augOfferCount; ++i) {
        float x, y, cw, ch;
        augmentCardRect(i, w, h, x, y, cw, ch);
        if (fbX >= x && fbX <= x + cw && fbY >= y && fbY <= y + ch) return i;
    }
    return -1;
}

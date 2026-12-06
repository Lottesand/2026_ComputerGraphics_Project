// 변신(능력) 시스템: 능력 등록·입력 전달, 랜덤 인카운터, 인벤토리 휠(C), 변신 해제(Z)
// 능력 하나하나는 abilities/ability_N.cpp 에 있다 (ABILITIES.md)
#include "cube.h"
#include <array>

int invSlots[8];                    // 휠 칸 (0 = 맨 위, 시계방향). -1 이면 빈 칸
int transformItem = -1;             // 지금 변신한 아이템 번호 (-1 = 기본 플레이어)
static bool itemObtained[ITEM_COUNT];
static bool itemInReserve[ITEM_COUNT];
static int combatRoomsCleared = 0;
static std::array<int, 27> encounterRewards;
int encounterNoticeCell = -1;
int reserveSelection = -1;
int encounterCell = -1, encounterItem = -1;
bool encounterPlaced = false;       // 인카운터 칸에 들어와 있어서 아이템이 바닥에 놓였는지
glm::vec3 encounterPos(0.0f);
float encounterBannerT = 0.0f;
bool wheelOpen = false;
int wheelSel = -1;
glm::vec2 wheelVec(0.0f);
static double cDownTime = -1.0;
float slideT = 0.0f;
glm::vec3 slideVel(0.0f);
bool abilityTestHold[AK_COUNT];

// ---------------- 능력 등록과 입력 ----------------
static AbilityDef& slot(int item) {
    static AbilityDef defs[ITEM_COUNT];     // 정적 초기화 순서와 상관없이 처음 쓸 때 만든다
    return defs[item];
}

bool registerAbility(const AbilityDef& d) {
    if (d.id < 1 || d.id > ITEM_COUNT) { std::cerr << "[ability] invalid ID: " << d.id << "\n"; return false; }
    if (slot(d.id - 1).id) std::cerr << "[ability] 같은 번호를 두 능력이 등록함: " << d.id << "\n";
    slot(d.id - 1) = d;
    return true;
}

const AbilityDef* findAbility(int item) {
    return item >= 0 && item < ITEM_COUNT && slot(item).id ? &slot(item) : nullptr;
}

const AbilityDef* curAbility() { return player.dead ? nullptr : findAbility(transformItem); }

const char* abilityName(int item) {
    const AbilityDef* d = findAbility(item);
    return d && d->name[0] ? d->name : "?";
}

static void (*pressFn(const AbilityDef* d, AbilityKey k))() {
    switch (k) {
    case AK_LMB: return d->lmb;
    case AK_RMB: return d->rmb;
    case AK_Q: return d->q;
    case AK_E: return d->e;
    case AK_SHIFT: return d->shift;
    default: return nullptr;
    }
}

bool abilityOwns(AbilityKey k) {
    const AbilityDef* d = curAbility();
    return d && (pressFn(d, k) || (k == AK_SHIFT && d->sprintSlide));
}

bool abilityHeld(AbilityKey k) {
    if (abilityTestHold[k]) return true;
    if (wheelOpen && (k == AK_LMB || k == AK_RMB)) return false;
    switch (k) {
    case AK_LMB: return glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    case AK_RMB: return glfwGetMouseButton(gWindow, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    case AK_Q: return glfwGetKey(gWindow, GLFW_KEY_Q) == GLFW_PRESS;
    case AK_E: return glfwGetKey(gWindow, GLFW_KEY_E) == GLFW_PRESS;
    case AK_SHIFT: return glfwGetKey(gWindow, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    default: return false;
    }
}

void abilityKey(AbilityKey k, bool down) {
    const AbilityDef* d = curAbility();
    if (!d) return;
    if (!down) { if (d->release && abilityOwns(k)) d->release(k); return; }
    if (auto f = pressFn(d, k)) f();
}

void abilityUpdate(float dt) {
    if (const AbilityDef* d = curAbility()) if (d->update) d->update(dt);
}

bool abilityBlocksHit(glm::vec3 incoming, Bullet* b) {
    const AbilityDef* d = curAbility();
    return d && d->onHit && d->onHit(incoming, b);
}

void resetTransform() {
    for (int& s : invSlots) s = -1;
    transformItem = -1;
    for (bool& o : itemObtained) o = false;
    for (bool& item : itemInReserve) item = false;
    reserveSelection = -1;
    combatRoomsCleared = 0;
    encounterRewards.fill(-1);
    encounterCell = encounterItem = encounterNoticeCell = -1;
    encounterPlaced = false;
    encounterBannerT = 0.0f;
    resetAbilityState();
}

void resetAbilityState() {
    wheelOpen = false;
    wheelSel = -1;
    cDownTime = -1.0;
    slideT = 0.0f;
    for (int i = 0; i < ITEM_COUNT; ++i)
        if (const AbilityDef* d = findAbility(i)) if (d->reset) d->reset();
}

bool abilityObtained(int item) { return item >= 0 && item < ITEM_COUNT && itemObtained[item]; }

void giveStartingAbility() {
    invSlots[0] = ITEM_CAPTAIN;
    itemObtained[ITEM_CAPTAIN] = true;
}

// ---------------- 랜덤 인카운터 ----------------
bool hasEncounterInRoom(int cell) {
    return cell >= 0 && cell < (int)encounterRewards.size() && encounterRewards[cell] >= 0;
}

void placeEncounter() {
    if (hasEncounterInRoom(currentCell)) {
        encounterCell = currentCell;
    } else if (!hasEncounterInRoom(encounterCell)) {
        const auto next = std::find_if(encounterRewards.begin(), encounterRewards.end(), [](int item) { return item >= 0; });
        encounterCell = next == encounterRewards.end() ? -1 : (int)(next - encounterRewards.begin());
    }
    encounterItem = encounterCell < 0 ? -1 : encounterRewards[encounterCell];
    encounterPlaced = encounterCell >= 0 && currentCell == encounterCell;
    if (!encounterPlaced) return;
    encounterPos = glm::vec3(10.0f, 0.0f, 10.0f);
    for (int k = 0; k < 120; ++k) {
        const float R = 23.0f * ROOM_FILL - 4.0f;     // 예전 전투 범위 안
        glm::vec3 p(frand(-R, R), 0.0f, frand(-R, R));
        // 바닥 가운데의 아래층 포털 자리는 피한다
        if (glm::length(glm::vec2(p.x, p.z)) > 8.0f && spotIsFree(p, 1.2f)) { encounterPos = p; break; }
    }
    encounterPos.y = standHeightAt(encounterPos, 0.6f);
}

void startEncounter(int cell, int item) {
    encounterRewards[cell] = item;
    encounterNoticeCell = cell;
    encounterBannerT = 6.0f;
    if (!encounterPlaced || currentCell == cell) {
        encounterCell = cell;
        placeEncounter();
    }
}

void recordAbilityRoomClear() {
    if (++combatRoomsCleared % 2 != 0) return;
    std::vector<int> pool;
    for (int i = 0; i < ITEM_COUNT; ++i) {
        if (i == ITEM_CAPTAIN || itemObtained[i] || !findAbility(i)) continue;
        if (std::find(encounterRewards.begin(), encounterRewards.end(), i) == encounterRewards.end())
            pool.push_back(i);
    }
    if (pool.empty()) return;
    int item = pool[std::min((int)pool.size() - 1, (int)frand(0.0f, (float)pool.size()))];
    int cell;
    do { cell = (int)frand(0.0f, 26.999f); }
    while (cell == HUB_CELL || cell == currentCell || hasEncounterInRoom(cell));
    startEncounter(cell, item);
}

bool nearEncounter() {
    return encounterPlaced && !player.dead && glm::length(player.pos + glm::vec3(0, 0.9f, 0) - (encounterPos + glm::vec3(0, 1.4f, 0))) < 3.2f;
}

void tryInteract() {
    if (nearEncounter()) collectEncounter();
}

void collectEncounter() {
    if (!encounterPlaced) return;
    const auto free = std::find(std::begin(invSlots), std::end(invSlots), -1);
    if (free == std::end(invSlots)) {
        bannerText = "WHEEL FULL - HOLD C, AIM AT A SLOT, RMB TO STOW";
        bannerT = 2.5f;
        return;
    }
    *free = encounterItem;
    itemObtained[encounterItem] = true;
    bannerText = std::string("OBTAINED - ") + abilityName(encounterItem) + "   [C] TRANSFORM";
    bannerT = 4.0f;
    encounterRewards[encounterCell] = -1;
    placeEncounter();
}

// 디버그: 인벤토리에 빈 칸이 있을 때 능력을 지급한다.
void debugGiveItem(int item) {
    if (!findAbility(item) || itemObtained[item]) return;
    const auto free = std::find(std::begin(invSlots), std::end(invSlots), -1);
    if (free == std::end(invSlots)) {
        bannerText = "WHEEL FULL - HOLD C, AIM AT A SLOT, RMB TO STOW";
        bannerT = 2.5f;
        return;
    }
    *free = item;
    itemObtained[item] = true;
    const auto pending = std::find(encounterRewards.begin(), encounterRewards.end(), item);
    if (pending != encounterRewards.end()) {
        *pending = -1;
        if (encounterItem == item) placeEncounter();
    }
    bannerText = std::string("DEBUG - ") + abilityName(item) + " ADDED   [C] TRANSFORM";
    bannerT = 2.5f;
}

// ---------------- 변신과 인벤토리 휠 ----------------
void equipItem(int item) {
    if (const AbilityDef* ability = curAbility(); ability && ability->canUnequip && !ability->canUnequip()) return;
    if (item < 0 || item == transformItem || !findAbility(item)) return;
    if (const AbilityDef* old = findAbility(transformItem)) if (old->unequip) old->unequip();
    transformItem = item;
    slideT = 0.0f;
    releaseGrapple();
    if (const AbilityDef* d = findAbility(item)) if (d->equip) d->equip();
    bannerText = std::string("TRANSFORM - ") + abilityName(item);
    bannerT = 2.5f;
    helpT = 8.0f;
}

void revertTransform() {
    if (const AbilityDef* ability = curAbility(); ability && ability->canUnequip && !ability->canUnequip()) return;
    if (transformItem < 0) return;
    if (const AbilityDef* d = findAbility(transformItem)) if (d->unequip) d->unequip();
    transformItem = -1;
    slideT = 0.0f;
    bannerText = "BACK TO NORMAL";
    bannerT = 1.5f;
}

void equipFirstItem() {
    for (int s : invSlots)
        if (s >= 0) { equipItem(s); return; }
}

void wheelScroll(int direction) {
    int item = reserveSelection < 0 ? (direction > 0 ? ITEM_COUNT - 1 : 0) : reserveSelection;
    for (int i = 0; i < ITEM_COUNT; ++i) {
        item = (item + direction + ITEM_COUNT) % ITEM_COUNT;
        if (itemInReserve[item]) {
            reserveSelection = item;
            return;
        }
    }
    reserveSelection = -1;
}

void editWheelSlot(bool remove) {
    if (!wheelOpen || wheelSel < 0 || player.dead) return;
    int& slotItem = invSlots[wheelSel];
    if (remove) {
        if (slotItem < 0) return;
        if (slotItem == transformItem) {
            revertTransform();
            if (slotItem == transformItem) {
                bannerText = "CANNOT STOW WHILE ABILITY IS ACTIVE";
                bannerT = 2.5f;
                return;
            }
        }
        itemInReserve[slotItem] = true;
        reserveSelection = slotItem;
        slotItem = -1;
    } else if (slotItem < 0 && reserveSelection >= 0) {
        slotItem = reserveSelection;
        itemInReserve[slotItem] = false;
        wheelScroll(1);
        wheelSel = -1;
    }
}

void cKeyDown() { cDownTime = glfwGetTime(); }

// 짧게 누르면 시계방향으로 맨 앞 아이템, 꾹 눌러 휠을 열었으면 마우스로 가리킨 칸
void cKeyUp() {
    if (wheelOpen) {
        if (wheelSel >= 0) equipItem(invSlots[wheelSel]);
        wheelOpen = false;
    } else if (cDownTime >= 0.0) {
        equipFirstItem();
    }
    cDownTime = -1.0;
}

void updateWheel() {
    if (cDownTime >= 0.0 && !wheelOpen && glfwGetTime() - cDownTime > 0.2) {
        wheelOpen = true;
        wheelVec = glm::vec2(0.0f);
        wheelSel = -1;
    }
}

// 휠이 열려 있는 동안 마우스 이동을 모아 방향으로 칸을 고른다 (맨 위 0, 시계방향)
void wheelMouse(double dx, double dy) {
    wheelVec += glm::vec2((float)dx, (float)-dy);
    float L = glm::length(wheelVec);
    if (L > 120.0f) wheelVec *= 120.0f / L;
    if (L < 30.0f) { wheelSel = -1; return; }
    float a = atan2f(wheelVec.x, wheelVec.y);
    if (a < 0.0f) a += 2.0f * PI;
    wheelSel = (int)((a + PI / 8.0f) / (PI / 4.0f)) % 8;
}

// 방을 옮기면 능력에 알리고(던진 방패는 손으로 등), 인카운터 아이템은 그 방이면 놓인다
void onEnterRoomTransform() {
    if (const AbilityDef* d = findAbility(transformItem)) if (d->enterRoom) d->enterRoom();
    slideT = 0.0f;
    placeEncounter();
}

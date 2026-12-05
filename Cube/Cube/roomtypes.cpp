// 방 전투 유형 (DESIGN.md 2절, 2026-12-06 확정): 칸마다 유형 하나. 방 파일은 건드리지 않고 이 표 하나로 정한다
//   공중전·물량전·스나이퍼전: 유형별 적 구성으로 웨이브 3개.  파쿠르: 공중의 큰 링을 다 지나면 클리어.
//   틱뎀: 옮겨 다니는 안전지대(원) 밖에 있으면 HP 가 깎인다. 그 안에서 웨이브 3개를 버틴다.
//   레이드는 방 유형이 아니라 허브 보스전에만 있다.
#include "cube.h"

static const RoomType ROOM_TYPE[27] = {
    RT_TICK,    RT_TICK,    RT_PARKOUR, RT_SWARM,   RT_SNIPER,  RT_SNIPER,  RT_PARKOUR, RT_AIR,    RT_SNIPER,   // 0~8
    RT_AIR,     RT_TICK,    RT_SNIPER,  RT_SWARM,   RT_NONE,    RT_SWARM,   RT_SWARM,   RT_PARKOUR, RT_SNIPER,   // 9~17 (13 = 허브)
    RT_AIR,     RT_AIR,     RT_TICK,    RT_SWARM,   RT_AIR,     RT_PARKOUR, RT_SWARM,   RT_PARKOUR, RT_AIR,      // 18~26
};

RoomType roomType(int cell) { return cell >= 0 && cell < 27 ? ROOM_TYPE[cell] : RT_NONE; }

// 이번 웨이브에 낼 적 (debugSpawnEnemy 번호: 1 돌격 2 사수 3 투척 4 저격 5 방패 6 드론 7 자폭 8 파랑 자폭 드론)
std::vector<int> roomWaveKinds(int cell, int w, int baseCount) {
    std::vector<int> ks;
    auto cycle = [&](std::initializer_list<int> pat, int n) {
        for (int i = 0; i < n; ++i) ks.push_back(pat.begin()[i % pat.size()]);
    };
    switch (roomType(cell)) {
    case RT_SWARM:      // 돌격 50 · 자폭 20 · 파랑 자폭 드론 15 (+ 방패병 웨이브당 1~2), 수 2.5배
        ks.assign(w >= 2 ? 2 : 1, 5);
        cycle({ 1, 7, 1, 8, 1, 1, 7, 1, 8, 1, 7, 1, 1, 8, 1, 7, 1, 1, 8, 1 }, (int)(baseCount * 2.5f));
        break;
    case RT_AIR:        // 드론 60 · 파랑 자폭 드론 25 · 저격수 15
        cycle({ 6, 8, 6, 6, 4, 6, 8, 6, 6, 8, 6, 4, 6, 8, 6, 6, 8, 6, 4, 6 }, baseCount);
        break;
    case RT_SNIPER:     // 저격수 3~5, 사수 조금, 드론 1~2
        ks.assign(2 + w, 4);
        ks.insert(ks.end(), w >= 3 ? 2 : 1, 2);
        ks.insert(ks.end(), w >= 2 ? 2 : 1, 6);
        break;
    case RT_PARKOUR:    // 링 근처 드론 둘, 먼 저격수 하나 (웨이브는 하나뿐)
        ks = { 6, 6, 4 };
        break;
    case RT_TICK:       // 돌격·투척 위주에 자폭·사수
        cycle({ 1, 3, 1, 3, 7, 1, 3, 2 }, baseCount);
        break;
    default:            // 유형 없음(허브·테스트): 예전처럼 7종을 고루
        cycle({ 2, 1, 6, 3, 1, 5, 2, 8, 4, 7 }, baseCount);
    }
    return ks;
}


// ---- 파쿠르 링 ----
namespace {
const int RING_N = 6;
const float RING_R = 4.5f;          // 지름 9m: 웹스윙으로 휘두르며 날아도 지나간다
struct Ring { glm::vec3 c, n; bool passed; };
std::vector<Ring> rings;
glm::vec3 prevBody(0.0f);

// 안전지대 (틱뎀)
const float ZONE_R = 8.0f, ZONE_MOVE = 14.0f, ZONE_SPEED = 3.5f, TICK_EVERY = 2.5f;
glm::vec3 zone(0.0f), zoneTo(0.0f);
float zoneT = 0.0f, tickT = 0.0f, graceT = 0.0f;
bool inZone = true;

bool sphereFree(glm::vec3 p, float r) {
    for (int i : nearBoxes(p - r, p + r)) {
        const Box& b = boxes[i];
        if (!b.solid) continue;
        glm::vec3 q = glm::clamp(p, b.bmin(), b.bmax());
        if (glm::length(q - p) < r) return false;
    }
    return true;
}

bool insideRoom(glm::vec3 p, float margin) {
    return glm::all(glm::lessThan(glm::abs(p - ROOM_C), roomHalf() - margin));
}

// 바닥에서 조금 떨어진 자리 (안전지대). 디딜 곳이 없으면 false
bool groundSpot(glm::vec3 around, float dmin, float dmax, glm::vec3& out) {
    for (int a = 0; a < 60; ++a) {
        float ang = frand(0.0f, 2.0f * PI), d = frand(dmin, dmax);
        glm::vec3 p = around + glm::vec3(cosf(ang) * d, 0, sinf(ang) * d);
        p.y = around.y + 15.0f;
        float g = groundHeightAt(p, 1.0f);
        if (g < VOID_Y * 0.5f || fabsf(g - around.y) > 12.0f || !insideRoom(glm::vec3(p.x, g, p.z), ZONE_R + 1.0f)) continue;
        out = glm::vec3(p.x, g, p.z);
        return true;
    }
    return false;
}

void placeRings() {
    rings.clear();
    glm::vec3 prev = player.pos + glm::vec3(0, 1.0f, 0);
    for (int k = 0; k < RING_N; ++k) {
        bool ok = false;
        for (int a = 0; a < 120 && !ok; ++a) {
            float ang = frand(0.0f, 2.0f * PI), d = frand(16.0f, 30.0f);
            glm::vec3 p = prev + glm::vec3(cosf(ang) * d, 0, sinf(ang) * d);
            p.y = prev.y + 30.0f;
            float g = groundHeightAt(p, 1.0f);
            if (g < VOID_Y * 0.5f || g < prev.y - 25.0f) continue;        // 아래가 허공이거나 너무 깊으면 떨어진다
            p.y = g + frand(5.0f, 13.0f);
            if (!insideRoom(p, RING_R + 2.0f) || !sphereFree(p, RING_R + 0.6f)) continue;
            if (a < 80 && segmentBlocked(prev, p)) continue;                 // 앞 링에서 보이는 자리를 먼저
            bool near = false;
            for (const Ring& r : rings) near |= glm::length(r.c - p) < 14.0f;
            if (near) continue;
            glm::vec3 n = p - prev;
            n.y *= 0.3f;
            rings.push_back({ p, glm::normalize(n), false });
            prev = p;
            ok = true;
        }
        if (!ok) break;     // 자리가 모자라면 있는 만큼만
    }
}
}

void roomTypeEnter() {
    rings.clear();
    prevBody = player.pos + glm::vec3(0, 0.9f, 0);
    const RoomType t = roomType(currentCell);
    if (t == RT_PARKOUR) placeRings();
    if (t == RT_TICK) {
        zone = zoneTo = player.pos;
        groundSpot(player.pos, 0.0f, 6.0f, zone);
        zoneTo = zone;
        zoneT = ZONE_MOVE; tickT = TICK_EVERY; graceT = 6.0f; inZone = true;
    }
}

// 링을 하나도 못 놓은 파쿠르 방(디딜 곳이 없는 맵)은 보통 웨이브 방처럼 깬다
bool roomUsesRings() { return roomType(currentCell) == RT_PARKOUR && !rings.empty(); }
int roomWaveCount() { return roomUsesRings() ? 1 : ROOM_WAVES; }

bool roomRingsDone() {
    if (!roomUsesRings()) return false;
    for (const Ring& r : rings) if (!r.passed) return false;
    return true;
}

void roomTypeUpdate(float dt) {
    const RoomType t = roomType(currentCell);
    const glm::vec3 body = player.pos + glm::vec3(0, 0.9f, 0);
    if (t == RT_PARKOUR && !player.dead) {
        // 링 면을 이번 프레임에 가로질렀고, 가로지른 점이 링 안이면 통과
        for (Ring& r : rings) {
            if (r.passed) continue;
            float a = glm::dot(prevBody - r.c, r.n), b = glm::dot(body - r.c, r.n);
            if ((a > 0.0f) == (b > 0.0f) || fabsf(a - b) < 1e-5f) continue;
            glm::vec3 x = prevBody + (body - prevBody) * (a / (a - b));
            if (glm::length(x - r.c) < RING_R) {
                r.passed = true;
                spawnSparks(r.c, glm::vec3(0.4f, 1.0f, 0.6f), 30, 8.0f);
                waveBannerT = 0.0f;
            }
        }
    }
    prevBody = body;
    if (t == RT_TICK && !roomCleared[currentCell] && !player.dead) {
        zoneT -= dt;
        if (zoneT <= 0.0f) {      // 다음 자리로 옮겨 간다 (플레이어에게서 조금 떨어진 곳)
            groundSpot(zone, 14.0f, 26.0f, zoneTo);
            zoneT = ZONE_MOVE;
        }
        glm::vec3 d = zoneTo - zone;
        float L = glm::length(d);
        if (L > 0.01f) zone += d * std::min(1.0f, ZONE_SPEED * dt / L);
        glm::vec3 off = player.pos - zone;
        inZone = glm::length(glm::vec2(off.x, off.z)) < ZONE_R && fabsf(off.y) < 8.0f;
        graceT -= dt;
        if (inZone || graceT > 0.0f) tickT = TICK_EVERY;
        else if ((tickT -= dt) <= 0.0f) {
            hurtPlayerFromEnvironment();
            tickT = TICK_EVERY;
        }
    }
}

// 링과 안전지대 고리: 가로 놓인(XY 평면) 원환. 반지름 1, 관 굵기 tube
static Mesh ringMesh(float tube) {
    std::vector<float> d;
    const int S = 48, T = 8;
    auto P = [&](int i, int j) {
        float a = 2.0f * PI * i / S, b = 2.0f * PI * j / T;
        glm::vec3 c(cosf(a), sinf(a), 0.0f);
        return c * (1.0f + tube * cosf(b)) + glm::vec3(0, 0, tube * sinf(b));
    };
    for (int i = 0; i < S; ++i)
        for (int j = 0; j < T; ++j) {
            pushTri(d, P(i, j), P(i + 1, j), P(i + 1, j + 1));
            pushTri(d, P(i, j), P(i + 1, j + 1), P(i, j + 1));
        }
    return uploadMesh(d);
}

void drawRoomType() {
    if (shadowPass) return;
    const RoomType t = roomType(currentCell);
    if (t == RT_PARKOUR) {
        static Mesh m = ringMesh(0.06f);
        int next = -1;
        for (int i = 0; i < (int)rings.size(); ++i) if (!rings[i].passed) { next = i; break; }
        for (int i = 0; i < (int)rings.size(); ++i) {
            const Ring& r = rings[i];
            float pulse = i == next ? 1.0f + 0.05f * sinf(globalTime * 5.0f) : 1.0f;
            Material mat{ r.passed ? glm::vec3(0.3f, 0.9f, 0.5f) : glm::vec3(1.0f, 0.75f, 0.15f), 0.0f, 1.0f, r.passed ? 0.6f : 2.2f, 0 };
            drawMesh(m, glm::translate(glm::mat4(1.0f), r.c) * orientTo(r.n) * glm::scale(glm::mat4(1.0f), glm::vec3(RING_R * pulse)), mat);
        }
    }
    if (t == RT_TICK && !roomCleared[currentCell]) {
        static Mesh m = ringMesh(0.02f);
        Material edge{ inZone ? glm::vec3(0.4f, 1.0f, 0.8f) : glm::vec3(1.0f, 0.35f, 0.25f), 0.0f, 1.0f, 2.5f, 0 };
        glm::mat4 flat = glm::translate(glm::mat4(1.0f), zone + glm::vec3(0, 0.15f, 0)) * glm::rotate(glm::mat4(1.0f), -PI * 0.5f, glm::vec3(1, 0, 0));
        drawMesh(m, flat * glm::scale(glm::mat4(1.0f), glm::vec3(ZONE_R)), edge);
        for (int k = 0; k < 12; ++k) {      // 둘레의 빛 기둥: 멀리서도 안전지대가 보이게
            float a = 2.0f * PI * k / 12 + globalTime * 0.3f;
            glm::vec3 p = zone + glm::vec3(cosf(a) * ZONE_R, 2.0f, sinf(a) * ZONE_R);
            drawMesh(cubeMesh, glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), glm::vec3(0.12f, 4.0f, 0.12f)), edge);
        }
    }
}

// HUD 오른쪽 위 한 줄: 유형과 진행
std::string roomTypeHud() {
    static const char* TICK_NAME[27] = { "HEAT", "OXYGEN", "", "", "", "", "", "", "", "", "CURSE", "", "", "", "", "", "", "", "", "", "AIR" };
    const int c = currentCell;
    const std::string waves = "WAVE " + std::to_string(wave) + "/" + std::to_string(ROOM_WAVES);
    switch (roomType(c)) {
    case RT_SWARM:  return "SWARM  " + waves;
    case RT_AIR:    return "AIR RAID  " + waves;
    case RT_SNIPER: return "SNIPERS  " + waves;
    case RT_TICK:   return std::string(TICK_NAME[c]) + (inZone ? "  SAFE  " : "  OUTSIDE ZONE  ") + waves;
    case RT_PARKOUR: {
        if (rings.empty()) return waves;
        int n = 0;
        for (const Ring& r : rings) n += r.passed;
        return "PARKOUR  RINGS " + std::to_string(n) + "/" + std::to_string(rings.size());
    }
    default: return waves;
    }
}

bool roomTypeWarn() { return roomType(currentCell) == RT_TICK && !inZone && !roomCleared[currentCell] && graceT <= 0.0f; }
bool roomRing(int i, glm::vec3& c, glm::vec3& n) {
    if (i < 0 || i >= (int)rings.size()) return false;
    c = rings[i].c; n = rings[i].n;
    return true;
}
glm::vec3 roomZoneCenter() { return zone; }

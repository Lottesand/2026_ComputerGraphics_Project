// 월드 데이터, 큐브 상태(27칸), 방 생성, 충돌
#include "cube.h"

// ===================================================================
// 충돌
// ===================================================================
bool segAABB(glm::vec3 p0, glm::vec3 p1, glm::vec3 bmin, glm::vec3 bmax, float& tHit) {
    glm::vec3 d = p1 - p0;
    float tmin = 0.0f, tmax = 1.0f;
    for (int i = 0; i < 3; ++i) {
        if (fabsf(d[i]) < 1e-8f) {
            if (p0[i] < bmin[i] || p0[i] > bmax[i]) return false;
        } else {
            float inv = 1.0f / d[i];
            float t1 = (bmin[i] - p0[i]) * inv, t2 = (bmax[i] - p0[i]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    tHit = tmin;
    return true;
}

Player player;

std::vector<Box> localBoxes;    // 회전 전 방의 원본
std::vector<Box> boxes;std::vector<LightSrc> localLights;
std::vector<Enemy> enemies;
std::vector<Bullet> bullets;
std::vector<Shard> shards;
std::vector<Spark> sparks;

int wave = 0, kills = 0;
float waveTimer = 0.0f, waveBannerT = 0.0f, helpT = 9.0f;
float timeScale = 1.0f, focusEnergy = 1.0f, globalTime = 0.0f;
bool focusActive = false;
float fps = 0.0f;

GLFWwindow* gWindow = nullptr;

void addBox(glm::vec3 c, glm::vec3 s, const Material& m, bool solid) {
    localBoxes.push_back({ c, s, m, solid });
}

       // 이 수만큼 웨이브를 막으면 방 클리어 → 포털이 열린다
bool roomCleared[27];
Cubie cubies[27];
int currentCell = HUB_CELL;
glm::mat3 worldOrient(1.0f);    // 지금 월드에 실제로 적용된 방향

// 축(0 x, 1 y, 2 z) 기준 오른손 방향 90도 * turns 회전. 정수 행렬이라 오차가 쌓이지 않는다
glm::mat3 quarterTurn(int axis, int turns) {
    glm::mat3 q(1.0f);
    if (axis == 0) q = glm::mat3(glm::vec3(1, 0, 0), glm::vec3(0, 0, 1), glm::vec3(0, -1, 0));
    else if (axis == 1) q = glm::mat3(glm::vec3(0, 0, -1), glm::vec3(0, 1, 0), glm::vec3(1, 0, 0));
    else q = glm::mat3(glm::vec3(0, 1, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 0, 1));
    glm::mat3 r(1.0f);
    for (int i = 0; i < ((turns % 4) + 4) % 4; ++i) r = q * r;
    return r;
}

int scrambleTurns = 20;
static std::vector<glm::ivec3> cubeHistory;     // 맞춘 상태에서 지금까지 돌린 (축, 줄, 회수). 조립 연출이 거꾸로 돌린다
static glm::mat3 roomFix[27];                   // 방 좌표에 먼저 곱하는 보정. 섞은 직후 방마다 바닥이 아래가 되게 정한다 (큐브 판정·조립은 orient 만 본다)

glm::mat3 roomOrient(int cell) { return cubies[cell].orient * roomFix[cell]; }

void initCube() {
    cubeHistory.clear();
    for (glm::mat3& f : roomFix) f = glm::mat3(1.0f);
    for (int z = -1; z <= 1; ++z)
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                cubies[(x + 1) + (y + 1) * 3 + (z + 1) * 9] = { glm::ivec3(x, y, z), glm::mat3(1.0f) };
}

int cubieAt(glm::ivec3 p) {
    for (int i = 0; i < 27; ++i)
        if (cubies[i].pos == p) return i;
    return -1;
}

void turnSlice(int axis, int layer, int turns) {
    glm::mat3 r = quarterTurn(axis, turns);
    for (auto& c : cubies)
        if (c.pos[axis] == layer) {
            c.pos = glm::ivec3(glm::round(r * glm::vec3(c.pos)));
            c.orient = r * c.orient;
        }
    cubeHistory.push_back({ axis, layer, turns });
}

void scrambleCube(int turns) {
    std::mt19937 r(std::random_device{}());
    initCube();
    for (int i = 0, last = -1; i < turns; ++i) {
        int axis = last < 0 ? (int)(r() % 3) : (int)(r() % 2);
        if (last >= 0) axis += axis >= last;        // 같은 축을 잇달아 돌리지 않는다 (서로 상쇄되지 않게)
        last = axis;
        const int t = (int)(r() % 3);
        turnSlice(axis, r() % 2 ? 1 : -1, t == 2 ? 2 : (t ? 1 : -1));
    }
    // 세 축으로 다 섞은 뒤, 방마다 바닥이 아래(방 위 = 월드 위)가 되게 맞춘다. 바라보는 방향은 무작위 (허브는 그대로).
    // 그 뒤로 플레이어가 큐브를 돌리면 그만큼 방도 같이 돈다
    for (int i = 0; i < 27; ++i)
        if (i != HUB_CELL) roomFix[i] = glm::transpose(cubies[i].orient) * quarterTurn(1, turns ? (int)(r() % 4) : 0);   // 테스트(섞기 0)는 방향 고정 → 같은 각도 스크린샷
}

// 맞춘 상태로 되돌리는 순서: 거꾸로, 반대로 돌리고, 같은 줄을 잇달아 돌린 것은 합친다
std::vector<glm::ivec3> solveMoves() {
    std::vector<glm::ivec3> out;
    for (auto it = cubeHistory.rbegin(); it != cubeHistory.rend(); ++it) {
        glm::ivec3 m(it->x, it->y, -it->z);
        if (!out.empty() && out.back().x == m.x && out.back().y == m.y) { out.back().z += m.z; m.z = 0; }
        else out.push_back(m);
        int& t = out.back().z;
        t = ((t % 4) + 4) % 4;
        if (t == 3) t = -1;
        if (t == 0) out.pop_back();
    }
    return out;
}

// 방의 한 면(face)에서 안쪽으로 솟는 구조물을 무작위로 배치
void addFaceProps(int face, std::mt19937& r, const Theme& t) {
    auto rnd = [&](float a, float b) { std::uniform_real_distribution<float> d(a, b); return d(r); };
    int axis = face / 2;
    glm::vec3 u(0.0f), v(0.0f), in = -FACE_DIRS[face];
    u[(axis + 1) % 3] = 1.0f;
    v[(axis + 2) % 3] = 1.0f;
    Material wall{ t.wall, 0.15f, 16.0f, 0.0f, 2, TEX_CONCRETE, 4.0f }, crate{ t.crate, 0.2f, 16.0f, 0.0f, 2, TEX_CRATE, -1.0f };
    Material neon{ t.neon, 0.0f, 1.0f, 3.5f, 0 }, fixture{ glm::vec3(1.0f, 0.93f, 0.8f), 0.0f, 1.0f, 2.5f, 0 };
    auto place = [&](float a, float b, float su, float sv, float h0, float h, const Material& m, bool solid = true) {
        glm::vec3 c = ROOM_C + FACE_DIRS[face] * ROOM_HALF + u * a + v * b + in * (h0 + h * 0.5f);
        addBox(c, u * su + v * sv + glm::abs(in) * h, m, solid);
        return c;
    };
    // 면마다 벽등 4개: 빛나는 판 + 점광원
    for (int sa = -1; sa <= 1; sa += 2)
        for (int sb = -1; sb <= 1; sb += 2) {
            glm::vec3 c = place(sa * 13.0f * ROOM_FILL, sb * 13.0f * ROOM_FILL, 1.6f, 0.5f, 0.0f, 0.12f, fixture, false);
            localLights.push_back({ c + in * 1.2f, glm::vec3(1.0f, 0.88f, 0.7f) * 2.2f, 15.0f });
        }
    // 배치 범위는 ROOM_FILL 배율, 개수는 그 면적(배율의 제곱)에 맞춘다. 방이 더 커도 면 가운데에만 모인다
    const float k = ROOM_FILL, k2 = ROOM_FILL * ROOM_FILL;
    for (int i = 0; i < (int)(9 * k2); ++i) {
        float s = rnd(1.0f, 2.0f), a = rnd(-19 * k, 19 * k), b = rnd(-19 * k, 19 * k);
        place(a, b, s, s, 0.0f, s, crate);
        if (i % 3 == 0) place(a + 0.1f, b - 0.1f, s * 0.8f, s * 0.8f, s, s * 0.8f, crate);
    }
    for (int i = 0; i < (int)(5 * k2); ++i) {
        bool alongU = i % 2 == 0;
        float len = rnd(3, 7);
        place(rnd(-17 * k, 17 * k), rnd(-17 * k, 17 * k), alongU ? len : 0.4f, alongU ? 0.4f : len, 0.0f, 1.2f, wall);
    }
    for (int i = 0; i < (int)(4 * k2); ++i) {
        float a = rnd(-16 * k, 16 * k), b = rnd(-16 * k, 16 * k), h = rnd(4, 9);
        place(a, b, 1.0f, 1.0f, 0.0f, h, wall);
        glm::vec3 c = place(a, b, 1.04f, 1.04f, h - 0.5f, 0.1f, neon, false);
        localLights.push_back({ c, t.neon * 2.5f, 12.0f });
    }
    // 단상 + 계단
    float pa = rnd(4 * k, 12 * k), pb = rnd(-12 * k, 12 * k);
    place(pa, pb, 8.0f, 8.0f, 0.0f, 2.5f, wall);
    for (int i = 0; i < 5; ++i)
        place(pa - 4.0f - 3.6f + 0.8f * i, pb, 0.8f, 3.0f, 0.0f, (i + 1) * 0.5f, wall);
}

// 선분이 세로 원기둥(캐릭터 몸통)을 지나는지
bool segHitsCylinder(glm::vec3 p0, glm::vec3 p1, glm::vec3 base, float r, float h) {
    glm::vec2 a(p0.x, p0.z), b(p1.x, p1.z), c(base.x, base.z);
    glm::vec2 ab = b - a;
    float len2 = glm::dot(ab, ab);
    float t = len2 > 1e-8f ? glm::clamp(glm::dot(c - a, ab) / len2, 0.0f, 1.0f) : 0.0f;
    if (glm::length(a + ab * t - c) > r) return false;
    float y = p0.y + (p1.y - p0.y) * t;
    return y >= base.y && y <= base.y + h;
}

bool segmentBlocked(glm::vec3 p0, glm::vec3 p1, float* tOut) {
    float best = 2.0f;
    for (int i : nearBoxes(glm::min(p0, p1), glm::max(p0, p1))) {
        const Box& b = boxes[i];
        if (!b.solid) continue;
        float t;
        if (segAABB(p0, p1, b.bmin(), b.bmax(), t) && t < best) best = t;
    }
    if (faceSolid[3] && p1.y < 0.0f && p0.y >= 0.0f) best = std::min(best, p0.y / (p0.y - p1.y));
    if (tOut) *tOut = best;
    return best <= 1.0f;
}

void pushOutCircle(glm::vec3& p, float r, const Box& b) {
    glm::vec3 mn = b.bmin(), mx = b.bmax();
    float cx = glm::clamp(p.x, mn.x, mx.x), cz = glm::clamp(p.z, mn.z, mx.z);
    float dx = p.x - cx, dz = p.z - cz;
    float d2 = dx * dx + dz * dz;
    if (d2 > r * r) return;
    if (d2 > 1e-8f) {
        float d = sqrtf(d2);
        p.x += dx / d * (r - d);
        p.z += dz / d * (r - d);
    } else {
        float l = p.x - mn.x, rr = mx.x - p.x, bk = p.z - mn.z, f = mx.z - p.z;
        float m = std::min({ l, rr, bk, f });
        if (m == l) p.x = mn.x - r;
        else if (m == rr) p.x = mx.x + r;
        else if (m == bk) p.z = mn.z - r;
        else p.z = mx.z + r;
    }
}

bool circleOverlapsBoxXZ(glm::vec3 p, float r, const Box& b) {
    glm::vec3 mn = b.bmin(), mx = b.bmax();
    float cx = glm::clamp(p.x, mn.x, mx.x), cz = glm::clamp(p.z, mn.z, mx.z);
    return (p.x - cx) * (p.x - cx) + (p.z - cz) * (p.z - cz) < r * r;
}

// ---------------- 상자 격자 ----------------
// x·z 를 GRID_CELL 칸으로 나눠 칸마다 걸치는 상자 번호를 둔다. 칸을 64개 넘게 덮는 큰 상자(외벽 등)는 따로 늘 본다.
// rebuildWorld 뒤 처음 물을 때(또는 boxes 개수가 바뀌었을 때) 다시 만든다
static const float GRID_CELL = 8.0f;
static int gridN = 0;
static float gridMin = 0.0f;
static size_t gridCount = (size_t)-1;
static bool gridDirty = true;
static std::vector<std::vector<int>> gridCells;
static std::vector<int> gridBig;
static std::vector<unsigned> gridStamp;
static unsigned gridTick = 0;

static void buildBoxGrid() {
    gridMin = -roomExtent - 8.0f;
    gridN = (int)ceilf((roomExtent * 2.0f + 16.0f) / GRID_CELL);
    gridCells.assign((size_t)gridN * gridN, {});
    gridBig.clear();
    gridStamp.assign(boxes.size(), 0u);
    auto cellOf = [](float v) { return glm::clamp((int)floorf((v - gridMin) / GRID_CELL), 0, gridN - 1); };
    for (int i = 0; i < (int)boxes.size(); ++i) {
        glm::vec3 lo = boxes[i].bmin(), hi = boxes[i].bmax();
        int x0 = cellOf(lo.x), x1 = cellOf(hi.x), z0 = cellOf(lo.z), z1 = cellOf(hi.z);
        if (boxes[i].moving || (x1 - x0 + 1) * (z1 - z0 + 1) > 64) { gridBig.push_back(i); continue; }
        for (int x = x0; x <= x1; ++x)
            for (int z = z0; z <= z1; ++z) gridCells[(size_t)x * gridN + z].push_back(i);
    }
    gridCount = boxes.size();
    gridDirty = false;
}

const std::vector<int>& nearBoxes(glm::vec3 lo, glm::vec3 hi) {
    static std::vector<int> pool[8];
    static int next = 0;
    std::vector<int>& out = pool[next];
    next = (next + 1) % 8;
    out.clear();
    if (gridDirty || gridCount != boxes.size()) buildBoxGrid();
    ++gridTick;
    auto overlaps = [&](const Box& b) {
        glm::vec3 a = b.bmin(), c = b.bmax();
        return a.x <= hi.x && c.x >= lo.x && a.y <= hi.y && c.y >= lo.y && a.z <= hi.z && c.z >= lo.z;
    };
    for (int i : gridBig)
        if (overlaps(boxes[i])) out.push_back(i);
    auto cellOf = [](float v) { return glm::clamp((int)floorf((v - gridMin) / GRID_CELL), 0, gridN - 1); };
    int x0 = cellOf(lo.x), x1 = cellOf(hi.x), z0 = cellOf(lo.z), z1 = cellOf(hi.z);
    for (int x = x0; x <= x1; ++x)
        for (int z = z0; z <= z1; ++z)
            for (int i : gridCells[(size_t)x * gridN + z]) {
                if (gridStamp[i] == gridTick) continue;
                gridStamp[i] = gridTick;
                if (overlaps(boxes[i])) out.push_back(i);
            }
    return out;
}

bool roomOpen = false;
glm::vec3 playMin(-1e9f), playMax(1e9f);
float roomExtent = ROOM_HALF;
glm::vec3 roomHalfLocal(0.0f);
glm::vec3 roomHalfL() { return roomHalfLocal.x > 0.0f ? roomHalfLocal : glm::vec3(roomExtent); }
glm::vec3 roomHalf() { return glm::abs(worldOrient * roomHalfL()); }
bool faceSolid[6] = { true, true, true, true, true, true };

float groundHeightAt(glm::vec3 p, float r) {
    float ground = faceSolid[3] ? 0.0f : VOID_Y;     // 열린 방에서 아래가 하늘이면 바닥이 없다
    for (int i : nearBoxes(glm::vec3(p.x - r, -1e9f, p.z - r), glm::vec3(p.x + r, p.y + STEP_H, p.z + r))) {
        const Box& b = boxes[i];
        if (!b.solid) continue;
        float top = b.bmax().y;
        if (top <= p.y + STEP_H && circleOverlapsBoxXZ(p, r, b)) ground = std::max(ground, top);
    }
    return ground;
}

float standHeightAt(glm::vec3 p, float r) {
    float g = groundHeightAt(p, r);
    if (g > VOID_Y * 0.5f) return g;
    g = groundHeightAt(glm::vec3(p.x, player.pos.y + 6.0f, p.z), r);
    return g > VOID_Y * 0.5f ? g : p.y;
}

// 방 경계 (월드 좌표: x·z 는 ±ROOM_HALF, y 는 0 ~ 2*ROOM_HALF. 발 기준 p, 반지름 r, 키 h)
//   막힌 면: 예전처럼 막는다. 열린 면: 넘어가면 반대쪽 면 바로 안쪽에서 같은 속도로 다시 나온다.
//   위로 나갔는데 아래가 땅이면(평소 자세) 그냥 막는다 (땅 속에서 솟아오르지 않게). 옆도 반대쪽이 땅이면 막는다
bool wrapInRoom(glm::vec3& p, glm::vec3& v, float r, float h, int* face) {
    const glm::vec3 RH = roomHalf();
    const float M = 1.0f;     // M: 이만큼 넘어가야 넘어간 것으로 친다
    bool wrapped = false;
    for (int k = 0; k < 3; ++k) {
        float c = ROOM_C[k], E = RH[k];
        float lo = k == 1 ? c - E : c - E + r, hi = k == 1 ? c + E - h - 0.05f : c + E - r;
        int fPos = k * 2, fNeg = k * 2 + 1;                          // FACE_DIRS: +x -x +y -y +z -z
        bool openPos = !faceSolid[fPos] && !faceSolid[fNeg];
        bool openNeg = !faceSolid[fNeg] && (k == 1 || !faceSolid[fPos]);   // 아래로 떨어지면 위가 땅이어도 이어진다
        if (p[k] > hi) {
            if (openPos && p[k] > hi + M) { p[k] = lo + (p[k] - hi - M); wrapped = true; if (face) *face = fPos; }
            else if (!openPos) { p[k] = hi; if (k == 1) v.y = std::min(v.y, 0.0f); }
        } else if (p[k] < lo) {
            if (openNeg && p[k] < lo - M) { p[k] = hi - (lo - M - p[k]); wrapped = true; if (face) *face = fNeg; }
            else if (!openNeg) { p[k] = lo; }
        }
    }
    return wrapped;
}

// 바닥 위에서 구조물과 겹치지 않는 지점
bool spotIsFree(glm::vec3 p, float r) {
    for (int i : nearBoxes(glm::vec3(p.x - r, 0.1f, p.z - r), glm::vec3(p.x + r, 2.2f, p.z + r))) {
        const Box& b = boxes[i];
        if (b.solid && b.bmax().y > 0.1f && b.bmin().y < 2.2f && circleOverlapsBoxXZ(p, r, b)) return false;
    }
    return true;
}

// 각 면 중앙은 포털 자리라 비워 둔다. 90도 회전은 면 중앙을 면 중앙으로 보내므로 어느 방향으로 돌아도 맞다
void clearPortalZones() {
    localBoxes.erase(std::remove_if(localBoxes.begin(), localBoxes.end(), [](const Box& b) {
        if (b.shellDir != glm::vec3(0.0f)) return false;
        glm::vec3 p = b.center - ROOM_C;
        for (const auto& d : FACE_DIRS) {
            float along = glm::dot(p, d);
            glm::vec3 lat = glm::abs(p - d * along);
            if (along > glm::dot(glm::abs(d), roomHalfL()) - 13.0f && std::max({ lat.x, lat.y, lat.z }) < 7.0f) return true;
        }
        return false;
    }), localBoxes.end());
}

// 칸 번호로부터 방을 만든다 (같은 칸은 언제나 같은 모양)
//   허브 → buildHub, rooms/ 에 등록된 방 → 그 방의 build, 아직 없는 방 → 테마 색 + 무작위 구조물
void buildLocalWorld(int cell) {
    roomOpen = false;
    roomExtent = ROOM_HALF;
    roomHalfLocal = glm::vec3(0.0f);
    playMin = glm::vec3(-1e9f);
    playMax = glm::vec3(1e9f);
    localBoxes.clear();
    localDecor.clear();
    localLights.clear();
    tracks.clear();
    beginModelBuild();
    const RoomDef* def = findRoom(cell);
    if (cell == HUB_CELL) {
        buildHub();
    } else if (def && def->build) {
        def->build();
        if (!def->portals) clearPortalZones();      // 포털 자리를 따로 정한 방은 벽 가운데를 비우지 않는다 (바깥 벽 충돌이 지워져 뚫린다)
        if (def->portals)   // 따로 정한 포털 자리 둘레 3m 안의 충돌 상자만 치운다 (고리를 지나가다 걸리지 않게. 큰 바위 덩어리는 남긴다)
            localBoxes.erase(std::remove_if(localBoxes.begin(), localBoxes.end(), [def](const Box& b) {
                if (b.shellDir != glm::vec3(0.0f)) return false;
                for (int f = 0; f < 6; ++f)
                    if (glm::length(glm::max(glm::abs(def->portals[f] - b.center) - b.size * 0.5f, glm::vec3(0.0f))) < 3.0f) return true;
                return false;
            }), localBoxes.end());
    } else {
        const Theme& t = THEMES[cell % 6];
        std::mt19937 r(7919u * (unsigned)cell + 13u);
        addRoomShell(t.wall, t.wall);
        for (int f = 0; f < 6; ++f) addFaceProps(f, r, t);
        clearPortalZones();
    }
    endModelBuild();
    useRoomProgram(cell);
}

// 90도 회전이므로 축 정렬 상자는 회전해도 축 정렬 상자다. 충돌/중력 코드를 그대로 쓸 수 있는 이유
unsigned worldGen = 0;

void rebuildWorld() {
    gridDirty = true;
    ++worldGen;
    boxes.clear();
    for (Box b : localBoxes) {
        b.center = ROOM_C + worldOrient * (b.center - ROOM_C);
        b.size = glm::abs(worldOrient * b.size);
        b.shellDir = worldOrient * b.shellDir;
        boxes.push_back(b);
    }
    // 열린 방: 바닥 상자가 돌아간 쪽 면만 막혀 있다
    for (int f = 0; f < 6; ++f) {
        faceSolid[f] = !roomOpen;
        for (const auto& b : boxes)
            if (b.shellDir != glm::vec3(0.0f) && glm::dot(b.shellDir, FACE_DIRS[f]) > 0.5f) faceSolid[f] = true;
    }
}

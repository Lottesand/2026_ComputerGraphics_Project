// 6번 칸: 구멍 뚫린 테마. 노출 콘크리트 홀의 여섯 면(바닥·천장·벽)에 주황 테를 두른 네모 구멍이 뚫려 있다.
//   어느 면이든 바닥이 될 수 있어서 여섯 면을 같은 규칙으로 짓는다: 콘크리트 판(방 밖, 두께 2m) + 구멍 + 주황 테 + 어두운 나무 갱도,
//   떠 있는 듯 솟은 판, 구멍 위를 건너는 꺾인 길, 흰 빛 틀, 모서리 쪽 주황 사선 판과 벽등.
//   구멍은 마주 보는 두 면(같은 축)에 같은 자리로 뚫는다: 열린 방이라 구멍으로 빠지면 반대 면 구멍으로 다시 떨어지고,
//   세 번 넘어가면 마지막 땅으로 돌아오며 다친다. 중력이 바뀌면(큐브 회전) 천장·벽의 구멍이 새 바닥의 함정이 된다.
//   가운데 30m 사각형은 어느 면이든 구멍이 없다 (시작 자리, 전투). 포털은 가운데에서 가장 가까운 구멍 앞에 뜬 고리.
#include "blockout.h"

namespace r06 {

const int N = 12;                          // 면 하나를 12 x 12 칸 (칸 약 15m). 짝수라 칸 가운데가 면 가운데(포털 지우기 자리)에 안 온다
const float CELL = 2.0f * bo::H / N;
struct Rect { int i0, j0, w, h; };
std::vector<Rect> holes[3];                // 축마다 (x, y, z). 그 축의 두 면이 같이 쓴다
bool hole[3][N][N];

float cs(int i) { return -bo::H + i * CELL; }   // 칸 경계 → 가로 좌표

void makeHoles() {
    for (int k = 0; k < 3; ++k) {
        std::mt19937 r(600u + k * 31u);
        holes[k].clear();
        memset(hole[k], 0, sizeof(hole[k]));
        int area = 0;
        for (int tries = 0; tries < 200 && area < 24; ++tries) {
            Rect q{ (int)(r() % N), (int)(r() % N), 1 + (int)(r() % 2), 1 + (int)(r() % 2) };
            if (q.i0 + q.w > N || q.j0 + q.h > N) continue;
            bool ok = true;
            for (int i = q.i0 - 1; i <= q.i0 + q.w && ok; ++i)
                for (int j = q.j0 - 1; j <= q.j0 + q.h && ok; ++j) {
                    bool inside = i >= q.i0 && i < q.i0 + q.w && j >= q.j0 && j < q.j0 + q.h;
                    if (inside && i >= 5 && i <= 6 && j >= 5 && j <= 6) ok = false;      // 가운데 30m 는 땅
                    if (i >= 0 && i < N && j >= 0 && j < N && hole[k][i][j]) ok = false;  // 구멍끼리 한 칸 띄움
                }
            if (!ok) continue;
            for (int i = q.i0; i < q.i0 + q.w; ++i)
                for (int j = q.j0; j < q.j0 + q.h; ++j) hole[k][i][j] = true;
            holes[k].push_back(q);
            area += q.w * q.h;
        }
    }
}

// 면 f 의 판 좌표 (가로 s, t, 안쪽으로 높이 h) 상자 → 방 좌표 상자. h 가 음수면 방 밖 (판 속, 갱도)
void fbox(int f, float s0, float s1, float t0, float t1, float h0, float h1, const Material& m, bool solid = true) {
    int k = f / 2, a = (k + 1) % 3, b = (k + 2) % 3;
    float sg = f % 2 == 0 ? 1.0f : -1.0f;
    glm::vec3 lo, hi;
    float p0 = ROOM_C[k] + sg * (bo::H - h0), p1 = ROOM_C[k] + sg * (bo::H - h1);
    lo[k] = std::min(p0, p1); hi[k] = std::max(p0, p1);
    lo[a] = ROOM_C[a] + std::min(s0, s1); hi[a] = ROOM_C[a] + std::max(s0, s1);
    lo[b] = ROOM_C[b] + std::min(t0, t1); hi[b] = ROOM_C[b] + std::max(t0, t1);
    addBox((lo + hi) * 0.5f, hi - lo, m, solid);
}
glm::vec3 fpoint(int f, float s, float t, float h) {
    int k = f / 2, a = (k + 1) % 3, b = (k + 2) % 3;
    glm::vec3 p = ROOM_C;
    p[k] += (f % 2 == 0 ? 1.0f : -1.0f) * (bo::H - h);
    p[a] += s;
    p[b] += t;
    return p;
}

// 무늬 번호는 room_06.frag: 8 콘크리트 판, 9 주황·흰 사선, 10 어두운 나무 갱도
const Material CONC{ { 0.60f, 0.59f, 0.56f }, 0.12f, 16.0f, 0.0f, 8 };
const Material CAP{ { 0.66f, 0.65f, 0.62f }, 0.15f, 16.0f, 0.0f, 8 };
const Material ORANGE{ { 0.95f, 0.38f, 0.04f }, 0.25f, 24.0f, 0.06f, PAT_PLAIN };
const Material YELLOW{ { 1.0f, 0.62f, 0.05f }, 0.25f, 24.0f, 0.15f, PAT_PLAIN };
const Material STRIPE{ { 0.96f, 0.42f, 0.06f }, 0.2f, 16.0f, 0.0f, 9 };
const Material WOOD{ { 0.16f, 0.12f, 0.09f }, 0.05f, 8.0f, 0.0f, 10 };
const Material LAMP = bo::glow({ 1.0f, 0.97f, 0.9f }, 3.0f);
const glm::vec3 WARM(1.0f, 0.93f, 0.82f);

glm::vec3 PORTALS[6];
bool portalsReady = (makeHoles(), [] {
    for (int f = 0; f < 6; ++f) {
        const Rect* best = nullptr;
        float bd = 1e9f;
        for (const Rect& q : holes[f / 2]) {
            float s = cs(q.i0) + q.w * CELL * 0.5f, t = cs(q.j0) + q.h * CELL * 0.5f, d = s * s + t * t;
            if (d < bd) { bd = d; best = &q; }
        }
        PORTALS[f] = fpoint(f, cs(best->i0) + best->w * CELL * 0.5f, cs(best->j0) + best->h * CELL * 0.5f, 5.0f);
    }
}(), true);

bool overlapsHole(int k, float s0, float s1, float t0, float t1) {
    for (const Rect& q : holes[k])
        if (s1 > cs(q.i0) && s0 < cs(q.i0 + q.w) && t1 > cs(q.j0) && t0 < cs(q.j0 + q.h)) return true;
    return false;
}
bool nearCenter(float s0, float s1, float t0, float t1, float m = 9.0f) { return s1 > -m && s0 < m && t1 > -m && t0 < m; }

// 주황 테 상자 + 콘크리트 뚜껑 (윗면 가장자리와 옆면이 주황)
void raised(int f, float s0, float s1, float t0, float t1, float h) {
    fbox(f, s0, s1, t0, t1, 0.0f, h - 0.05f, ORANGE);
    fbox(f, s0 + 0.35f, s1 - 0.35f, t0 + 0.35f, t1 - 0.35f, h - 0.3f, h, CAP);
}

void buildFace(int f, std::mt19937& r) {
    const int k = f / 2;
    const float H = bo::H;
    std::uniform_real_distribution<float> u(0.0f, 1.0f);

    // 판: 행마다 반쪽씩 이어진 칸을 하나로 (반쪽으로 나눠야 상자 가운데가 포털 지우기 자리에 안 온다)
    for (int j = 0; j < N; ++j)
        for (int half = 0; half < 2; ++half)
            for (int i = half * N / 2; i < (half + 1) * N / 2;) {
                if (hole[k][i][j]) { ++i; continue; }
                int i0 = i;
                while (i < (half + 1) * N / 2 && !hole[k][i][j]) ++i;
                fbox(f, cs(i0), cs(i), cs(j), cs(j + 1), -2.0f, 0.0f, CONC);
            }

    // 구멍: 주황 테(바깥) + 노란 선(안) + 나무 갱도 24m
    for (const Rect& q : holes[k]) {
        float s0 = cs(q.i0), s1 = cs(q.i0 + q.w), t0 = cs(q.j0), t1 = cs(q.j0 + q.h);
        const float T = 1.1f, Y = 0.3f, L = 0.5f, D = -24.0f;
        fbox(f, s0 - T, s1 + T, t0 - T, t0, 0.0f, 0.1f, ORANGE);
        fbox(f, s0 - T, s1 + T, t1, t1 + T, 0.0f, 0.1f, ORANGE);
        fbox(f, s0 - T, s0, t0, t1, 0.0f, 0.1f, ORANGE);
        fbox(f, s1, s1 + T, t0, t1, 0.0f, 0.1f, ORANGE);
        fbox(f, s0, s1, t0, t0 + Y, D, 0.12f, YELLOW);
        fbox(f, s0, s1, t1 - Y, t1, D, 0.12f, YELLOW);
        fbox(f, s0, s0 + Y, t0, t1, D, 0.12f, YELLOW);
        fbox(f, s1 - Y, s1, t0, t1, D, 0.12f, YELLOW);
        fbox(f, s0 + Y, s1 - Y, t0 + Y, t0 + Y + L, D, -0.4f, WOOD);
        fbox(f, s0 + Y, s1 - Y, t1 - Y - L, t1 - Y, D, -0.4f, WOOD);
        fbox(f, s0 + Y, s0 + Y + L, t0 + Y, t1 - Y, D, -0.4f, WOOD);
        fbox(f, s1 - Y - L, s1 - Y, t0 + Y, t1 - Y, D, -0.4f, WOOD);
    }

    // 솟은 판 (천장에선 매달린 덩어리): 구멍을 덮지 않게
    for (int n = 0, tries = 0; n < 4 && tries < 60; ++tries) {
        float w = 7.0f + u(r) * 10.0f, d = 7.0f + u(r) * 10.0f;
        float s = (u(r) * 2.0f - 1.0f) * (H - 8.0f - w * 0.5f), t = (u(r) * 2.0f - 1.0f) * (H - 8.0f - d * 0.5f);
        float s0 = s - w * 0.5f, s1 = s + w * 0.5f, t0 = t - d * 0.5f, t1 = t + d * 0.5f;
        if (nearCenter(s0, s1, t0, t1, 16.0f) || overlapsHole(k, s0 - 2, s1 + 2, t0 - 2, t1 + 2)) continue;
        raised(f, s0, s1, t0, t1, 0.8f + u(r) * 2.2f);
        ++n;
    }

    // 꺾인 길: 가운데 땅 가장자리에서 밖으로 네 번 꺾이며, 구멍을 만나면 그 위를 다리로 건넌다
    {
        glm::vec2 p((r() % 2 ? 1.0f : -1.0f) * 10.0f, (u(r) * 2.0f - 1.0f) * 8.0f);
        bool alongS = true;
        const float W = 3.4f, HT = 0.6f;
        for (int seg = 0; seg < 5; ++seg) {
            float len = 12.0f + u(r) * 16.0f, dir = (seg == 0) ? (p.x > 0 ? 1.0f : -1.0f) : (r() % 2 ? 1.0f : -1.0f);
            glm::vec2 q = p;
            if (alongS) q.x = glm::clamp(p.x + dir * len, -H + 6.0f, H - 6.0f);
            else q.y = glm::clamp(p.y + dir * len, -H + 6.0f, H - 6.0f);
            float s0 = std::min(p.x, q.x) - W * 0.5f, s1 = std::max(p.x, q.x) + W * 0.5f;
            float t0 = std::min(p.y, q.y) - W * 0.5f, t1 = std::max(p.y, q.y) + W * 0.5f;
            if (!nearCenter(s0, s1, t0, t1, 8.0f)) raised(f, s0, s1, t0, t1, HT);
            p = q;
            alongS = !alongS;
        }
    }

    // 흰 빛 틀 (구멍 없는 곳)
    for (int tries = 0; tries < 60; ++tries) {
        float w = 16.0f + u(r) * 8.0f, d = 10.0f + u(r) * 6.0f;
        float s = (u(r) * 2.0f - 1.0f) * (H - 10.0f - w * 0.5f), t = (u(r) * 2.0f - 1.0f) * (H - 10.0f - d * 0.5f);
        float s0 = s - w * 0.5f, s1 = s + w * 0.5f, t0 = t - d * 0.5f, t1 = t + d * 0.5f;
        if (nearCenter(s0, s1, t0, t1, 10.0f) || overlapsHole(k, s0 - 2, s1 + 2, t0 - 2, t1 + 2)) continue;
        const float B = 0.5f;
        fbox(f, s0, s1, t0, t0 + B, 0.0f, 0.15f, LAMP, false);
        fbox(f, s0, s1, t1 - B, t1, 0.0f, 0.15f, LAMP, false);
        fbox(f, s0, s0 + B, t0 + B, t1 - B, 0.0f, 0.15f, LAMP, false);
        fbox(f, s1 - B, s1, t0 + B, t1 - B, 0.0f, 0.15f, LAMP, false);
        bo::light(fpoint(f, s, t, 8.0f), WARM * 1.8f, 45.0f);
        break;
    }

    // 모서리 띠: 다른 면이 바닥이면 벽 아래쪽이 된다. 주황 판(모서리 쪽 9m 는 사선) + 판 사이 벽등
    for (int e = 0; e < 4; ++e) {
        bool edgeS = e < 2;                       // s = ±H 모서리 (t 를 따라 늘어섬)
        float sg = e % 2 == 0 ? 1.0f : -1.0f;
        auto rect = [&](float along0, float along1, float in0, float in1, float h, const Material& m, bool solid) {
            float a0 = sg * (H - in0), a1 = sg * (H - in1);
            if (edgeS) fbox(f, a0, a1, along0, along1, 0.0f, h, m, solid);
            else fbox(f, along0, along1, a0, a1, 0.0f, h, m, solid);
        };
        auto clear = [&](float along0, float along1, float in1) {
            float a0 = sg * H, a1 = sg * (H - in1);
            return edgeS ? !overlapsHole(k, std::min(a0, a1), std::max(a0, a1), along0, along1)
                         : !overlapsHole(k, along0, along1, std::min(a0, a1), std::max(a0, a1));
        };
        for (float c : { -60.0f, -24.0f, 24.0f, 60.0f }) {
            if (!clear(c - 4.0f, c + 4.0f, 24.0f)) continue;
            rect(c - 4.0f, c + 4.0f, 0.0f, 9.0f, 0.08f, STRIPE, false);
            rect(c - 4.0f, c + 4.0f, 9.0f, 24.0f, 0.08f, ORANGE, false);
        }
        for (float c : { -42.0f, 0.0f, 42.0f }) {
            if (!clear(c - 2.0f, c + 2.0f, 5.0f)) continue;
            rect(c - 1.6f, c + 1.6f, 4.0f, 4.6f, 0.25f, LAMP, false);
            if (c != 0.0f && e % 2 == 0) bo::light(edgeS ? fpoint(f, sg * (H - 6.0f), c, 2.0f) : fpoint(f, c, sg * (H - 6.0f), 2.0f), WARM * 1.2f, 30.0f);
        }
    }
}

void build() {
    roomOpen = true;            // 판은 모두 방 밖에 둔다: 구멍으로 빠지면 반대 면으로 이어진다
    std::mt19937 r(6u * 7919u + 11u);
    for (int f = 0; f < 6; ++f) buildFace(f, r);
}

}  // namespace r06

REGISTER_ROOM(RoomDef{ 6, "HOLES", "rooms/room_06.frag", r06::build, nullptr, nullptr, STYLE_REAL, r06::PORTALS });

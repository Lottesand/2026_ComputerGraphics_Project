// 6번 칸: 구멍 뚫린 테마. 노출 콘크리트 홀의 여섯 면(바닥·천장·벽)에 주황 테를 두른 네모 구멍이 뚫려 있다.
//   어느 면이든 바닥이 될 수 있어서 여섯 면을 같은 규칙으로 짓는다: 콘크리트 판(방 밖, 두께 2m) + 구멍 + 주황 테 + 어두운 나무 갱도,
//   떠 있는 듯 솟은 판, 구멍 위를 건너는 꺾인 길, 흰 빛 틀, 모서리 쪽 주황 사선 판과 벽등.
//   구멍은 마주 보는 두 면(같은 축)에 같은 자리로 뚫는다: 열린 방이라 구멍으로 빠지면 반대 면 구멍으로 다시 떨어지고,
//   세 번 넘어가면 마지막 땅으로 돌아오며 다친다. 중력이 바뀌면(큐브 회전) 천장·벽의 구멍이 새 바닥의 함정이 된다.
//   구멍 크기는 15~45m. 정사각형 구멍 반은 육면체 구멍(깊이 = 폭, 15·30m, 바닥 있음, 빛 줄)이라 떨어져도 안 빠진다.
//   모서리 세 곳은 두 면에 걸쳐 덜어 낸 홈. 방 경계(roomExtent)는 면 밖 32m: 육면체 구멍 속도 방 안이고,
//   바닥 없는 구멍은 나무 갱도 끝(32m)에서 반대 면 갱도로 이어진다. 하늘 대신 공허와 방 밖에 떠도는 콘크리트 조각.
//   가운데 30m 사각형은 어느 면이든 구멍이 없다 (시작 자리, 전투). 포털은 가운데에서 가장 가까운 구멍 앞에 뜬 고리.
//   모델(Meshy): 엄폐물 cone·barrier·bags·drums 는 여섯 면 모두에 (천장·벽엔 거꾸로·옆으로).
//   girder(다리 달린 짧은 빔)도 엄폐물. 웹스윙용: scaffold(비계) 를 이어 붙여 벽에서 맞은편 벽까지 세 축으로 가로지르고,
//   면마다 45m 타워크레인(crane) 하나 (충돌은 마스트와 지브 두 상자).
#include "blockout.h"

namespace r06 {

const int N = 12;                          // 면 하나를 12 x 12 칸 (칸 약 15m). 짝수라 칸 가운데가 면 가운데(포털 지우기 자리)에 안 온다
const float CELL = 2.0f * bo::H / N;
struct Rect { int i0, j0, w, h; bool cube = false; };   // cube: 깊이 = 폭인 육면체 구멍 (바닥 있음). 아니면 바닥 없는 구멍
const float EXT = 32.0f;                   // 방 경계를 면 밖으로 이만큼 (육면체 구멍이 경계 안에 들어가게, 30m 까지)
std::vector<Rect> holes[3];                // 축마다 (x, y, z). 그 축의 두 면이 같이 쓴다
bool hole[3][N][N];

float cs(int i) { return -bo::H + i * CELL; }   // 칸 경계 → 가로 좌표

void mark(int k, Rect q) {
    for (int i = q.i0; i < q.i0 + q.w; ++i)
        for (int j = q.j0; j < q.j0 + q.h; ++j) hole[k][i][j] = true;
    holes[k].push_back(q);
}
// 축 k 의 판에서 방 축 P 방향 칸 [p0, p0+pn), 나머지 가로 축 칸 [q0, q0+qn)
void rectOn(int k, int P, int p0, int pn, int q0, int qn) {
    if (P == (k + 1) % 3) mark(k, { p0, q0, pn, qn });
    else mark(k, { q0, p0, qn, pn });
}
// 모서리 육면체 홈: 면 (kA, sA) 와 면 (kB, sB) 가 만나는 모서리에서 2 x 2 x len 칸 육면체를 덜어 낸다 (두 면에 구멍)
void notch(int kA, int sA, int kB, int sB, int a0, int len) {
    auto edge = [](int side) { return side > 0 ? N - 2 : 0; };
    rectOn(kA, kB, edge(sB), 2, a0, len);
    rectOn(kB, kA, edge(sA), 2, a0, len);
}

void makeHoles() {
    for (int k = 0; k < 3; ++k) { holes[k].clear(); memset(hole[k], 0, sizeof(hole[k])); }
    notch(0, +1, 1, +1, 7, 2);      // +x 벽과 천장 모서리
    notch(1, -1, 2, -1, 3, 2);      // 바닥과 -z 벽 모서리
    notch(2, +1, 0, -1, 2, 3);      // +z 벽과 -x 벽 모서리 (세로로 긴 홈)
    for (int k = 0; k < 3; ++k) {
        std::mt19937 r(600u + k * 31u);
        int area = 0;
        for (int tries = 0; tries < 300 && area < 34; ++tries) {
            int big = r() % 3 == 0 ? 3 : 2;                                   // 셋에 하나는 45m 까지 큰 구멍
            Rect q{ (int)(r() % N), (int)(r() % N), 1 + (int)(r() % big), 1 + (int)(r() % big) };
            if (q.i0 + q.w > N || q.j0 + q.h > N) continue;
            bool ok = true;
            for (int i = q.i0 - 1; i <= q.i0 + q.w && ok; ++i)
                for (int j = q.j0 - 1; j <= q.j0 + q.h && ok; ++j) {
                    bool inside = i >= q.i0 && i < q.i0 + q.w && j >= q.j0 && j < q.j0 + q.h;
                    if (inside && i >= 5 && i <= 6 && j >= 5 && j <= 6) ok = false;      // 가운데 30m 는 땅
                    if (i >= 0 && i < N && j >= 0 && j < N && hole[k][i][j]) ok = false;  // 구멍끼리 한 칸 띄움
                }
            if (!ok) continue;
            q.cube = q.w == q.h && q.w <= 2 && r() % 2 == 0;      // 정사각형 반은 육면체 구멍 (15m, 30m)
            mark(k, q);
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
const Material ORANGE{ { 0.95f, 0.38f, 0.04f }, 0.25f, 24.0f, 0.22f, PAT_PLAIN };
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

    // 구멍: 주황 테(바깥) + 노란 선(안). 바닥 없는 구멍은 나무 갱도가 경계 밖까지, 육면체 구멍은 깊이 = 폭인 콘크리트 방
    for (const Rect& q : holes[k]) {
        float s0 = cs(q.i0), s1 = cs(q.i0 + q.w), t0 = cs(q.j0), t1 = cs(q.j0 + q.h);
        const float T = 1.1f, Y = 0.3f, L = 0.5f;
        fbox(f, s0 - T, s1 + T, t0 - T, t0, 0.0f, 0.1f, ORANGE);
        fbox(f, s0 - T, s1 + T, t1, t1 + T, 0.0f, 0.1f, ORANGE);
        fbox(f, s0 - T, s0, t0, t1, 0.0f, 0.1f, ORANGE);
        fbox(f, s1, s1 + T, t0, t1, 0.0f, 0.1f, ORANGE);
        if (q.cube) {
            float D = s1 - s0;
            fbox(f, s0 - 1, s0, t0 - 1, t1 + 1, -D, 0.0f, CONC);              // 네 벽 (구멍 둘레 바로 바깥, 판 아래로)
            fbox(f, s1, s1 + 1, t0 - 1, t1 + 1, -D, 0.0f, CONC);
            fbox(f, s0, s1, t0 - 1, t0, -D, 0.0f, CONC);
            fbox(f, s0, s1, t1, t1 + 1, -D, 0.0f, CONC);
            fbox(f, s0 - 1, s1 + 1, t0 - 1, t1 + 1, -D - 1.5f, -D, CONC);     // 바닥
            fbox(f, s0, s1, t0, t0 + Y, -0.6f, 0.12f, YELLOW);                 // 입구 노란 선
            fbox(f, s0, s1, t1 - Y, t1, -0.6f, 0.12f, YELLOW);
            fbox(f, s0, s0 + Y, t0, t1, -0.6f, 0.12f, YELLOW);
            fbox(f, s1 - Y, s1, t0, t1, -0.6f, 0.12f, YELLOW);
            fbox(f, s0, s1, t0, t0 + 0.4f, -D, -D + 0.4f, LAMP, false);       // 바닥 가장자리 빛 줄 둘
            fbox(f, s0, s1, t1 - 0.4f, t1, -D, -D + 0.4f, LAMP, false);
            bo::light(fpoint(f, (s0 + s1) * 0.5f, (t0 + t1) * 0.5f, -D * 0.5f), glm::vec3(1.0f, 0.9f, 0.75f) * 1.2f, D * 1.3f);
            continue;
        }
        const float D = -(EXT + 4.0f);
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
        bo::light(fpoint(f, s, t, 10.0f), WARM * 1.6f, 70.0f);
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
            if (c != 0.0f && e % 2 == 0) bo::light(edgeS ? fpoint(f, sg * (H - 8.0f), c, 4.0f) : fpoint(f, c, sg * (H - 8.0f), 4.0f), WARM * 0.7f, 45.0f);
        }
    }
}

const char* DIR = "assets/rooms/06/";

// 면 f 위에 세우는 변환: 모델 y → 면 안쪽, 모델 바닥 가운데 → 면 위 (s, t)
glm::mat4 onFace(int f, const Model* m, float s, float t, float yaw) {
    int k = f / 2;
    glm::vec3 X(0.0f), Y(0.0f);
    X[(k + 1) % 3] = 1.0f;
    Y[k] = f % 2 == 0 ? -1.0f : 1.0f;
    glm::mat4 B(glm::vec4(X, 0), glm::vec4(Y, 0), glm::vec4(glm::cross(X, Y), 0), glm::vec4(fpoint(f, s, t, 0.0f), 1));
    glm::vec3 c = (m->bmin + m->bmax) * 0.5f;
    return B * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1.0f), -glm::vec3(c.x, m->bmin.y, c.z));
}

// 긴 모델을 축 k 로 눕혀 면에서 맞은편 면까지 이어 붙인다 (가로 위치 s, t = 축 k 의 판 좌표)
void span(Model* m, int k, float s, float t) {
    if (!m) return;
    glm::vec3 e = m->bmax - m->bmin, c = (m->bmin + m->bmax) * 0.5f;
    int L = e.x >= e.y && e.x >= e.z ? 0 : (e.y >= e.z ? 1 : 2);
    int sh = (k - L + 3) % 3;              // 고리 순열 (뒤집힘 없음): 모델 축 j → 방 축 (j + sh) % 3
    glm::mat4 P(0.0f);
    for (int j = 0; j < 3; ++j) P[j][(j + sh) % 3] = 1.0f;
    P[3][3] = 1.0f;
    int n = std::max(1, (int)ceilf(2.0f * bo::H / e[L]));
    glm::vec3 sc(1.0f);
    sc[L] = 2.0f * bo::H / (n * e[L]);
    for (int i = 0; i < n; ++i) {
        glm::vec3 pos = ROOM_C;
        pos[(k + 1) % 3] += s;
        pos[(k + 2) % 3] += t;
        pos[k] += -bo::H + (i + 0.5f) * 2.0f * bo::H / n;
        addModel(m, glm::translate(glm::mat4(1.0f), pos) * P * glm::scale(glm::mat4(1.0f), sc) * glm::translate(glm::mat4(1.0f), -c), modelMaterial(), true);
    }
}

void props() {
    preloadModels(DIR, { "cone", "barrier", "bags", "drums", "girder", "scaffold", "crane" });
    Model* cover[5] = { loadModel(DIR, "cone"), loadModel(DIR, "barrier"), loadModel(DIR, "bags"), loadModel(DIR, "drums"), loadModel(DIR, "girder") };
    const int count[5] = { 6, 4, 2, 2, 2 };     // 모델 하나 약 4천 삼각형: 면 여섯 개라 적게
    std::mt19937 r(6066u);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    for (int f = 0; f < 6; ++f)
        for (int kind = 0; kind < 5; ++kind) {
            Model* m = cover[kind];
            if (!m) continue;
            float rad = glm::length(glm::vec2(m->bmax.x - m->bmin.x, m->bmax.z - m->bmin.z)) * 0.5f + 0.5f;
            for (int n = 0, tries = 0; n < count[kind] && tries < 80; ++tries) {
                float lim = n < count[kind] / 2 ? 40.0f : bo::H - 6.0f;     // 반은 전투 구역 둘레, 반은 넓게
                float s = u(r) * lim, t = u(r) * lim;
                if (nearCenter(s - rad, s + rad, t - rad, t + rad, 11.0f) || overlapsHole(f / 2, s - rad - 1, s + rad + 1, t - rad - 1, t + rad + 1)) continue;
                addModel(m, onFace(f, m, s, t, u(r) * PI), modelMaterial(), kind != 0);   // 콘은 차고 지나간다
                ++n;
            }
        }
    // 비계를 세 축으로 이어 붙인다 (위아래 탑, 가로 다리): 가운데 기둥 자리(포털·시작)와 구멍은 피한다
    Model* sc = loadModel(DIR, "scaffold");
    for (int k = 0; k < 3; ++k)
        for (glm::vec2 p : { glm::vec2(-38, 30), glm::vec2(44, -36), glm::vec2(-58, -52), glm::vec2(62, 56) }) {
            if (k != 1 && p.x * p.y > 0.0f) continue;      // 가로 다리는 축마다 둘만 (비계 마디 하나 약 4천 삼각형)
            glm::vec2 q = k == 1 ? p : (k == 0 ? glm::vec2(p.y, -p.x) : glm::vec2(-p.x, p.y) * 0.8f);   // 축마다 자리를 달리
            if (!overlapsHole(k, q.x - 4, q.x + 4, q.y - 4, q.y + 4)) span(sc, k, q.x, q.y);
        }
    // 면마다 타워크레인 하나. 충돌은 마스트·지브 두 상자만 (bake 결과 메쉬 좌표, 높이 45m 기준)
    Model* crane = loadModel(DIR, "crane");
    if (!crane) return;
    for (int f = 0; f < 6; ++f)
        for (int tries = 0; tries < 60; ++tries) {
            float s = u(r) * (bo::H - 25.0f), t = u(r) * (bo::H - 25.0f);
            if (nearCenter(s - 22, s + 22, t - 22, t + 22, 12.0f) || overlapsHole(f / 2, s - 22, s + 22, t - 22, t + 22)) continue;
            glm::mat4 M = onFace(f, crane, s, t, (r() % 4) * PI * 0.5f);
            addModel(crane, M, modelMaterial(), false);
            for (auto [lo, hi] : { std::pair{ glm::vec3(-20, 0, -4), glm::vec3(-10, 35, 4) }, std::pair{ glm::vec3(-21, 35, -1.3f), glm::vec3(21.6f, 44.5f, 1.3f) } }) {
                glm::vec3 a(1e9f), b(-1e9f);
                for (int i = 0; i < 8; ++i) {
                    glm::vec3 v((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
                    v = glm::vec3(M * glm::vec4(v, 1.0f));
                    a = glm::min(a, v); b = glm::max(b, v);
                }
                Box bx{ (a + b) * 0.5f, b - a, M_DARK, true };
                bx.hidden = true;
                localBoxes.push_back(bx);
            }
            break;
        }
}

void build() {
    props();
    roomExtent = bo::H + EXT;      // 경계를 면 밖으로: 육면체 구멍 속은 방 안, 바닥 없는 구멍은 갱도 끝에서 반대 면으로
    std::mt19937 rm(6123u);
    // 공허에 떠 있는 콘크리트 조각 (방 밖, 구멍으로만 보인다)
    std::uniform_real_distribution<float> u(-1.0f, 1.0f), u01(0.0f, 1.0f);
    for (int n = 0, tries = 0; n < 40 && tries < 400; ++tries) {
        glm::vec3 d(u(rm), u(rm), u(rm));
        if (glm::length(d) < 0.2f) continue;
        float sz = 6.0f + u01(rm) * 22.0f;
        glm::vec3 p = glm::normalize(d) * (bo::H * 1.3f + u01(rm) * 130.0f);
        if (std::max({ fabsf(p.x), fabsf(p.y), fabsf(p.z) }) < bo::H + 30.0f + sz) continue;
        addBox(ROOM_C + p, glm::vec3(sz, sz * (0.5f + u01(rm)), sz * (0.5f + u01(rm))), CONC, false);
        ++n;
    }
    roomOpen = true;            // 판은 모두 방 밖에 둔다: 구멍으로 빠지면 반대 면으로 이어진다
    std::mt19937 r(6u * 7919u + 11u);
    for (int f = 0; f < 6; ++f) buildFace(f, r);
}

// 구멍 너머 공허 (room_06.frag 무늬 20). 방 draw 는 구조물 다음에 불리므로 깊이 검사를 켠 채 그려 빈 곳만 채운다
void draw() {
    if (shadowPass) return;
    static Mesh sphere;
    if (!sphere.vao) {
        std::vector<float> d;
        const int RINGS = 16, SEGS = 24;
        auto P = [&](int i, int j) {
            float th = PI * i / RINGS, ph = 2.0f * PI * j / SEGS;
            return glm::vec3(sinf(th) * cosf(ph), cosf(th), sinf(th) * sinf(ph));
        };
        for (int i = 0; i < RINGS; ++i)
            for (int j = 0; j < SEGS; ++j) {
                glm::vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), e = P(i, j + 1);
                for (glm::vec3 p : { a, b, c, a, c, e }) d.insert(d.end(), { p.x, p.y, p.z, p.x, p.y, p.z, p.x, p.y, p.z });
            }
        sphere = uploadMesh(d);
    }
    glDepthMask(GL_FALSE);
    drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(300.0f)),
             Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 20, -1, globalTime });   // texScale 로 시간을 넘긴다 (흐르는 공허)
    glDepthMask(GL_TRUE);
}

}  // namespace r06

REGISTER_ROOM(RoomDef{ 6, "HOLES", "rooms/room_06.frag", r06::build, nullptr, r06::draw, STYLE_OW, r06::PORTALS });   // 후처리: AO·블룸·ACES·FXAA·색 보정

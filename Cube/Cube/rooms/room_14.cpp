// 14번 칸: 오징어 게임. 모래 운동장 바닥, 남쪽에 큰 인형(술래)과 나무, 가운데 띠는 분홍·민트·노랑 계단 미로가
// 두 겹으로 떠 있고(에셔처럼 층계참과 계단이 사방으로), 꼭대기 근처에 두 줄 유리 징검다리.
// 땅(0~20m): 출발선(z=60)·결승선(z=-28), 운동장 가운데 선물 상자 엄폐, 북동 구슬치기 골목, 북서 정글짐,
//   남쪽 양옆 높은 파스텔 복도 벽, 인형(36m, 가운데 남쪽의 큰 덩어리).
// 가운데(20~80m): 1층 미로 7x7 층계참(24~48m) + 2층 미로 6x7(52~76m, x 로 10m 엇갈림), 4m 차이마다 계단, 같으면 다리.
//   층 사이 이음 계단 셋. 오르는 길: 북서·남동 귀퉁이 층계참으로 가는 지그재그 계단(0→24m) 둘 + 땅까지 내려선 기둥들.
// 위(80m+): 유리 징검다리(100m, 두 줄 판, 판 사이 0.8m), 양끝 매달린 발판, 매달린 황금 돼지 저금통, 천장 들보.
#include "blockout.h"

static std::vector<glm::vec4> s_keep;  // 땅 구조물을 놓지 않을 사각형 (x0, z0, x1, z1)
static void keep(float x0, float z0, float x1, float z1) { s_keep.push_back({ x0, z0, x1, z1 }); }
static bool blocked(float x0, float z0, float x1, float z1) {
    for (const auto& k : s_keep)
        if (x0 < k.z && x1 > k.x && z0 < k.w && z1 > k.y) return true;
    return false;
}

// 지그재그 계단: x 에서 +x 로 8m 오르고, 옆 줄(z + w)에서 되돌아온다. 줄 두 개는 z ~ z + 2w
static void zigzag(float x, float z, float y0, float y1, float w, const Material& m) {
    const float rise = 0.5f, run = 0.8f;
    const int n = 10;
    const float L = n * run;
    float y = y0;
    bool fwd = true;
    while (y < y1 - 0.01f) {
        int k = std::min(n, (int)ceilf((y1 - y) / rise - 0.001f));
        float zl = z + (fwd ? 0.5f : 1.5f) * w;
        bo::stairs({ fwd ? x : x + L, y, zl }, { fwd ? 1.0f : -1.0f, 0, 0 }, k, rise, run, w, m);
        y += k * rise;
        float endX = fwd ? x + k * run + 1.5f : x + L - k * run - 1.5f;
        bo::slab(endX, z + w, y, 3.0f, 2.0f * w, m, 0.5f);
        fwd = !fwd;
    }
}

static int ufFind(std::vector<int>& p, int a) {
    while (p[a] != a) a = p[a] = p[p[a]];
    return a;
}

// 두 층계참(같은 줄 위, 간격 gap 중심거리) 사이: 높이가 같으면 다리, 다르면 낮은 쪽에서 계단
static void linkNodes(glm::vec3 a, glm::vec3 b, float half, const Material& m) {
    if (a.y > b.y) std::swap(a, b);
    glm::vec3 d = b - a;
    bool ax = fabsf(d.x) > fabsf(d.z);
    glm::vec3 dir = ax ? glm::vec3(d.x > 0 ? 1.0f : -1.0f, 0, 0) : glm::vec3(0, 0, d.z > 0 ? 1.0f : -1.0f);
    float gap = (ax ? fabsf(d.x) : fabsf(d.z)) - 2.0f * half;
    glm::vec3 from = a + dir * half;
    if (d.y < 0.01f) {
        bo::box(from + dir * (gap * 0.5f) - glm::vec3(0, 0.25f, 0), glm::abs(dir) * gap + glm::vec3(0, 0.5f, 0) + glm::abs(glm::vec3(dir.z, 0, dir.x)) * 3.0f, m);
        return;
    }
    int n = (int)(d.y / 0.5f + 0.5f);
    bo::stairs(from, dir, n, d.y / n, gap / n, 3.0f, m);
}

static void build() {
    bo::shell({ 0.72f, 0.88f, 0.92f }, { 0.86f, 0.76f, 0.58f });
    s_keep.clear();
    std::mt19937 rng(1414u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

    const Material pink = bo::mat({ 0.96f, 0.55f, 0.70f }, -1);
    const Material mint = bo::mat({ 0.45f, 0.85f, 0.72f }, -1);
    const Material yellow = bo::mat({ 0.98f, 0.85f, 0.35f }, -1);
    const Material lav = bo::mat({ 0.72f, 0.62f, 0.90f }, -1);
    const Material sky = bo::mat({ 0.55f, 0.75f, 0.95f }, -1);
    const Material white = bo::mat({ 0.96f, 0.96f, 0.94f }, -1);
    const Material black = bo::mat({ 0.07f, 0.07f, 0.08f }, -1);
    const Material dress = bo::mat({ 0.95f, 0.55f, 0.15f }, -1);
    const Material shirt = bo::mat({ 0.98f, 0.85f, 0.25f }, -1);
    const Material skin = bo::mat({ 0.98f, 0.82f, 0.70f }, -1);
    const Material bark = bo::mat({ 0.45f, 0.30f, 0.18f }, TEX_CRATE, 3.0f);
    const Material leaf = bo::mat({ 0.30f, 0.60f, 0.30f }, -1);
    const Material glassM = bo::mat({ 0.70f, 0.90f, 0.95f }, TEX_GLASS, 2.4f, 0.8f, 96.0f);
    const Material steel = bo::metal({ 0.60f, 0.62f, 0.66f });
    const Material eyeM = bo::glow({ 1.0f, 0.15f, 0.10f }, 2.5f);
    const Material lineW = bo::glow({ 1.0f, 1.0f, 1.0f }, 1.0f);
    const Material lineR = bo::glow({ 1.0f, 0.25f, 0.35f }, 1.5f);
    const Material gold = bo::glow({ 1.0f, 0.80f, 0.30f }, 2.2f);
    const Material stairCol[3] = { pink, mint, yellow };
    const Material pastel[5] = { pink, mint, yellow, lav, sky };

    // ---- 큰 인형 (0, -40) 이 +z(운동장)를 본다 ----
    const float DZ = -40.0f;
    for (float s : { -1.0f, 1.0f }) {
        bo::span({ s * 2.5f - 1.6f, 0, DZ - 2.0f }, { s * 2.5f + 1.6f, 2.0f, DZ + 3.0f }, black);  // 신발
        bo::span({ s * 2.5f - 1.1f, 2.0f, DZ - 1.1f }, { s * 2.5f + 1.1f, 5.0f, DZ + 1.1f }, white);  // 양말
        bo::span({ s * 2.5f - 1.0f, 5.0f, DZ - 1.0f }, { s * 2.5f + 1.0f, 12.0f, DZ + 1.0f }, skin);  // 다리
        bo::span({ s * 5.0f - 1.0f, 14.0f, DZ - 1.0f }, { s * 5.0f + 1.0f, 26.0f, DZ + 1.0f }, skin);  // 팔
        bo::span({ s * 5.0f - 1.4f, 25.0f, DZ - 1.4f }, { s * 5.0f + 1.4f, 29.0f, DZ + 1.4f }, shirt);  // 소매
        bo::span({ s * 5.0f - 1.0f, 31.5f, DZ - 2.0f }, { s * 5.0f + 1.0f, 37.0f, DZ }, black);  // 땋은 머리
        bo::span({ s * 1.8f - 0.6f, 35.0f, DZ + 4.0f }, { s * 1.8f + 0.6f, 36.0f, DZ + 4.15f }, eyeM, false);  // 눈
    }
    bo::span({ -6, 12, DZ - 4.5f }, { 6, 20, DZ + 4.5f }, dress);   // 치마
    bo::span({ -4, 20, DZ - 3.0f }, { 4, 29, DZ + 3.0f }, shirt);   // 윗옷
    bo::span({ -1.5f, 29, DZ - 1.5f }, { 1.5f, 31, DZ + 1.5f }, skin);
    bo::span({ -4, 31, DZ - 4 }, { 4, 39, DZ + 4 }, skin);          // 얼굴
    bo::span({ -4.3f, 31, DZ - 4.6f }, { 4.3f, 39.5f, DZ - 2.0f }, black);  // 뒷머리
    bo::span({ -4.3f, 39, DZ - 4.6f }, { 4.3f, 40.5f, DZ + 4.3f }, black);  // 정수리
    bo::span({ -4.3f, 37.5f, DZ + 3.9f }, { 4.3f, 39.2f, DZ + 4.4f }, black);  // 앞머리
    bo::light({ 0, 35.5f, DZ + 8.0f }, glm::vec3(1.0f, 0.3f, 0.25f) * 1.6f, 14.0f);
    keep(-8, DZ - 6, 8, DZ + 6);
    // 나무
    bo::column(0, -58, 0, 24, 3, bark);
    bo::span({ -7, 22, -65 }, { 7, 32, -51 }, leaf);
    bo::span({ -5, 32, -63 }, { 5, 38, -53 }, leaf);
    keep(-8, -66, 8, -50);
    // 출발선·결승선
    bo::span({ -86, 0.0f, 59.8f }, { 86, 0.05f, 60.6f }, lineW, false);
    bo::span({ -86, 0.0f, -28.4f }, { 86, 0.05f, -27.6f }, lineR, false);

    // ---- 계단 미로 ----
    const int N1X = 7, N1Z = 7, N2X = 6;
    const float HALF = 2.5f;
    int lv1[N1X][N1Z], lv2[N2X][N1Z];
    for (int i = 0; i < N1X; ++i)
        for (int j = 0; j < N1Z; ++j)
            lv1[i][j] = std::clamp((int)lroundf(3.0f + 2.2f * sinf(0.8f * i + 0.3f) * cosf(0.7f * j) + U(-0.7f, 0.7f)), 0, 6);
    for (int i = 0; i < N2X; ++i)
        for (int j = 0; j < N1Z; ++j)
            lv2[i][j] = std::clamp((int)lroundf(3.0f + 2.2f * cosf(0.6f * i) * sinf(0.9f * j + 1.0f) + U(-0.7f, 0.7f)), 0, 6);
    auto pos1 = [](int i, int j) { return glm::vec2(-60.0f + 20.0f * i, -60.0f + 20.0f * j); };
    auto pos2 = [](int i, int j) { return glm::vec2(-50.0f + 20.0f * i, -60.0f + 20.0f * j); };
    auto hA = [&](int i, int j) { return 24.0f + 4.0f * lv1[i][j]; };
    auto hB = [&](int i, int j) { return 52.0f + 4.0f * lv2[i][j]; };
    // 층 이음: 1층 (i,j) 를 맨 위(48m), 2층 (i,j) 를 맨 아래(52m) 로 맞추고 이웃을 부드럽게
    const int conn[3][2] = { { 1, 1 }, { 4, 3 }, { 2, 5 } };
    for (const auto& c : conn) {
        int i = c[0], j = c[1];
        lv1[i][j] = 6;
        lv2[i][j] = 0;
        const int di[4] = { 1, -1, 0, 0 }, dj[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; ++k) {
            int a = i + di[k], b = j + dj[k];
            if (a >= 0 && a < N1X && b >= 0 && b < N1Z) lv1[a][b] = std::max(lv1[a][b], 5);
            if (a >= 0 && a < N2X && b >= 0 && b < N1Z) lv2[a][b] = std::min(lv2[a][b], 1);
        }
    }
    // 귀퉁이 입구 층계참 (북서 (0,6), 남동 (6,0)) 은 맨 아래
    lv1[0][6] = 0; lv1[1][6] = std::min(lv1[1][6], 1); lv1[0][5] = std::min(lv1[0][5], 1);
    lv1[6][0] = 0; lv1[5][0] = std::min(lv1[5][0], 1); lv1[6][1] = std::min(lv1[6][1], 1);
    auto skip1 = [&](int i, int j) {  // 인형·나무 자리
        glm::vec2 p = pos1(i, j);
        return fabsf(p.x) < 10.0f && p.y < -30.0f && p.y > -70.0f;
    };

    // 층계참 + 일부는 바닥까지 기둥
    for (int i = 0; i < N1X; ++i)
        for (int j = 0; j < N1Z; ++j) {
            if (skip1(i, j)) continue;
            glm::vec2 p = pos1(i, j);
            bo::slab(p.x, p.y, hA(i, j), HALF * 2, HALF * 2, lav, 0.5f);
            if ((i + 2 * j) % 3 == 0) bo::column(p.x, p.y, 0, hA(i, j) - 0.5f, 0.8f, white);
        }
    for (int i = 0; i < N2X; ++i)
        for (int j = 0; j < N1Z; ++j) {
            glm::vec2 p = pos2(i, j);
            bo::slab(p.x, p.y, hB(i, j), HALF * 2, HALF * 2, sky, 0.5f);
        }
    // 이음 계단: 1층 (i,j) → 2층 (i,j) (x 로 10m), 그 줄의 1층 x 다리는 뺀다
    bool noX1[N1X][N1Z] = {}, noX2[N2X][N1Z] = {};  // 이음 계단 위·아래를 지나는 x 간선은 뺀다
    for (const auto& c : conn) {
        int i = c[0], j = c[1];
        glm::vec2 a = pos1(i, j), b = pos2(i, j);
        linkNodes({ a.x, hA(i, j), a.y }, { b.x, hB(i, j), b.y }, HALF, yellow);
        noX1[i][j] = true;
        if (i > 0) noX2[i - 1][j] = true;
    }
    // 간선: 높이 차 ≤ 4m 인 이웃끼리, 무작위 신장 트리 + 덤 몇 개
    struct Edge { int a, b; };
    auto buildLayer = [&](int nx, bool first) {
        std::vector<Edge> es;
        for (int i = 0; i < nx; ++i)
            for (int j = 0; j < N1Z; ++j) {
                int id = i * N1Z + j;
                if (first && skip1(i, j)) continue;
                int l = first ? lv1[i][j] : lv2[i][j];
                if (i + 1 < nx && !(first ? (skip1(i + 1, j) || noX1[i][j]) : noX2[i][j])) {
                    int l2 = first ? lv1[i + 1][j] : lv2[i + 1][j];
                    if (std::abs(l - l2) <= 1) es.push_back({ id, id + N1Z });
                }
                if (j + 1 < N1Z && !(first && skip1(i, j + 1))) {
                    int l2 = first ? lv1[i][j + 1] : lv2[i][j + 1];
                    if (std::abs(l - l2) <= 1) es.push_back({ id, id + 1 });
                }
            }
        std::shuffle(es.begin(), es.end(), rng);
        std::vector<int> par(nx * N1Z);
        std::iota(par.begin(), par.end(), 0);
        int ci = 0;
        for (const Edge& e : es) {
            int ra = ufFind(par, e.a), rb = ufFind(par, e.b);
            bool tree = ra != rb;
            if (tree) par[ra] = rb;
            else if (U(0, 1) > 0.15f) continue;
            int ia = e.a / N1Z, ja = e.a % N1Z, ib = e.b / N1Z, jb = e.b % N1Z;
            glm::vec2 pa = first ? pos1(ia, ja) : pos2(ia, ja), pb = first ? pos1(ib, jb) : pos2(ib, jb);
            float ya = first ? hA(ia, ja) : hB(ia, ja), yb = first ? hA(ib, jb) : hB(ib, jb);
            linkNodes({ pa.x, ya, pa.y }, { pb.x, yb, pb.y }, HALF, stairCol[ci++ % 3]);
        }
    };
    buildLayer(N1X, true);
    buildLayer(N2X, false);
    for (glm::vec3 p : { glm::vec3(-40, 40, -20), glm::vec3(40, 40, 20), glm::vec3(-20, 66, 40), glm::vec3(30, 66, -40) })
        bo::light(p, glm::vec3(1.0f, 0.85f, 0.92f) * 1.4f, 30.0f);

    // 입구: 귀퉁이 층계참 바깥 턱 + 지그재그 (0 → 24m)
    bo::slab(-60, 64, 24, 16, 3, lav, 0.5f);   // (0,6) 의 +z 턱
    zigzag(-64, 65.5f, 0, 24, 2.5f, pink);
    keep(-68, 62, -50, 72);
    bo::slab(60, -64, 24, 16, 3, lav, 0.5f);   // (6,0) 의 -z 턱
    zigzag(56, -70.5f, 0, 24, 2.5f, mint);
    keep(52, -72, 70, -62);

    // ---- 운동장 가운데: 선물 상자 엄폐 (|x|,|z| < 27) ----
    for (int placed = 0, tries = 0; placed < 16 && tries < 200; ++tries) {
        float x = U(-25, 25), z = U(-25, 25);
        if (fabsf(x) < 10 && fabsf(z) < 10) continue;
        float s = U(2.0f, 3.2f);
        if (blocked(x - s, z - s, x + s, z + s)) continue;
        keep(x - s, z - s, x + s, z + s);
        ++placed;
        bo::box({ x, s * 0.5f, z }, glm::vec3(s), pink);
        bo::box({ x, s * 0.5f, z }, { s + 0.05f, s + 0.05f, 0.3f }, black, false);  // 리본
        bo::box({ x, s * 0.5f, z }, { 0.3f, s + 0.05f, s + 0.05f }, black, false);
        if (placed % 4 == 0) bo::box({ x + s * 0.3f, s + s * 0.35f, z }, glm::vec3(s * 0.7f), mint);
    }
    bo::light({ 18, 5, 18 }, glm::vec3(1.0f, 0.9f, 0.8f) * 1.3f, 16.0f);
    bo::light({ -18, 5, -14 }, glm::vec3(1.0f, 0.9f, 0.8f) * 1.3f, 16.0f);

    // ---- 북동: 구슬치기 골목 (낮은 집, 좁은 골목) ----
    for (float x = 34; x < 84; x += 9)
        for (float z = 34; z < 84; z += 9) {
            if (U(0, 1) < 0.25f || blocked(x, z, x + 6, z + 6)) continue;
            float h = U(3.5f, 7.0f);
            bo::span({ x, 0, z }, { x + 6, h, z + 6 }, pastel[(int)U(0, 4.99f)]);
            bo::span({ x - 0.5f, h, z - 0.5f }, { x + 6.5f, h + 0.5f, z + 6.5f }, U(0, 1) < 0.5f ? sky : pink);
        }
    bo::light({ 50, 6, 50 }, glm::vec3(1.0f, 0.8f, 0.6f) * 1.5f, 18.0f);
    bo::light({ 72, 6, 68 }, glm::vec3(1.0f, 0.8f, 0.6f) * 1.5f, 18.0f);

    // ---- 북서: 정글짐 ----
    for (int k = 0; k < 9; ++k) {
        float x = U(-84, -36), z = U(34, 58), h = U(3, 7);
        if (blocked(x - 4, z - 4, x + 4, z + 4)) continue;
        keep(x - 4, z - 4, x + 4, z + 4);
        for (float dx : { -3.0f, 3.0f })
            for (float dz : { -3.0f, 3.0f }) bo::column(x + dx, z + dz, 0, h, 0.4f, stairCol[k % 3]);
        bo::slab(x, z, h, 6.8f, 6.8f, pastel[k % 5], 0.4f);
        bo::slab(x + 3.4f, z, h * 0.5f, 2.0f, 2.0f, white, 0.3f);  // 중간 디딤
    }

    // ---- 남쪽 양옆: 높은 파스텔 복도 벽 ----
    for (int k = 0; k < 22; ++k) {
        float x = (k % 2 ? 1.0f : -1.0f) * U(18, 84), z = U(-84, -32);
        bool ax = U(0, 1) < 0.5f;
        float len = U(10, 20);
        float hx = ax ? len * 0.5f : 0.6f, hz = ax ? 0.6f : len * 0.5f;
        if (blocked(x - hx, z - hz, x + hx, z + hz)) continue;
        keep(x - hx, z - hz, x + hx, z + hz);
        bo::box({ x, 5.0f, z }, { hx * 2, 10, hz * 2 }, pastel[k % 5]);
        if (k % 3 == 0) bo::box({ x, 10.2f, z }, { hx * 2 + 0.2f, 0.4f, hz * 2 + 0.2f }, white);
    }
    bo::light({ -50, 8, -55 }, glm::vec3(0.9f, 0.8f, 1.0f) * 1.4f, 20.0f);
    bo::light({ 50, 8, -50 }, glm::vec3(0.9f, 0.8f, 1.0f) * 1.4f, 20.0f);

    // ---- 동·서 가운데: 낮은 천막 (엄폐) ----
    for (int k = 0; k < 10; ++k) {
        float x = (k % 2 ? 1.0f : -1.0f) * U(32, 80), z = U(-24, 28);
        if (blocked(x - 3, z - 3, x + 3, z + 3)) continue;
        keep(x - 3, z - 3, x + 3, z + 3);
        bo::box({ x, 1.25f, z }, { 5, 2.5f, 5 }, white);
        bo::box({ x, 3.0f, z }, { 6, 1.0f, 6 }, k % 2 ? pink : mint);
        bo::box({ x, 3.9f, z }, { 3.5f, 0.8f, 3.5f }, k % 2 ? pink : mint);
    }

    // ---- 위: 유리 징검다리 (y = 100, z = 30, x 방향) ----
    const float GY = 100.0f, GZ = 30.0f;
    bo::slab(-74, GZ, GY, 10, 10, white, 0.8f);
    bo::slab(74, GZ, GY, 10, 10, white, 0.8f);
    for (float x : { -78.0f, -70.0f, 70.0f, 78.0f })
        for (float z : { GZ - 4.0f, GZ + 4.0f }) bo::column(x, z, GY, bo::TOP, 0.3f, steel);
    for (float x = -67.4f; x < 67.5f; x += 3.2f)
        for (float dz : { -1.5f, 1.5f }) bo::box({ x, GY - 0.15f, GZ + dz }, { 2.4f, 0.3f, 2.4f }, glassM);
    for (float dz : { -3.2f, 3.2f }) bo::span({ -69, GY - 1.2f, GZ + dz - 0.2f }, { 69, GY - 0.8f, GZ + dz + 0.2f }, steel);  // 옆 틀 (닻)
    for (float x = -60; x <= 60.1f; x += 20) bo::column(x, GZ, GY + 3.0f, bo::TOP, 0.3f, steel);
    bo::light({ -74, GY + 3.0f, GZ }, glm::vec3(0.8f, 0.95f, 1.0f) * 1.5f, 20.0f);
    bo::light({ 74, GY + 3.0f, GZ }, glm::vec3(0.8f, 0.95f, 1.0f) * 1.5f, 20.0f);
    bo::light({ 0, GY + 2.0f, GZ }, glm::vec3(0.8f, 0.95f, 1.0f) * 1.2f, 24.0f);

    // 황금 돼지 저금통 (가운데 위)
    bo::span({ -6, 128, -8 }, { 6, 138, 8 }, gold);
    bo::span({ -3, 131, 8 }, { 3, 135, 10 }, gold);   // 코
    for (float sx : { -3.5f, 3.5f })
        for (float sz : { -5.0f, 5.0f }) bo::span({ sx - 1, 125, sz - 1 }, { sx + 1, 128, sz + 1 }, gold);  // 다리
    bo::column(0, 0, 138, bo::TOP, 0.4f, steel);
    bo::light({ 0, 124, 0 }, glm::vec3(1.0f, 0.8f, 0.3f) * 2.0f, 30.0f);
    // 천장 들보 + 매달린 파스텔 블록 (위 띠 닻)
    for (float z = -60; z <= 60.1f; z += 40) bo::span({ -bo::H, 160, z - 0.8f }, { bo::H, 162, z + 0.8f }, white);
    for (float x = -60; x <= 60.1f; x += 40) bo::span({ x - 0.8f, 158, -bo::H }, { x + 0.8f, 160, bo::H }, white);
    for (int k = 0; k < 12; ++k) {
        float x = -60.0f + 40.0f * (int)U(0, 3.99f), z = U(-80, 80), y = U(86, 120);
        if (fabsf(z - GZ) < 8) z += 16;
        bo::column(x, z, y + 2.0f, 158, 0.3f, steel);
        bo::box({ x, y, z }, glm::vec3(4), pastel[k % 5]);
    }
}

REGISTER_ROOM(RoomDef{ 14, "SQUID", nullptr, build, nullptr, nullptr, STYLE_TOON });

// 2번 칸: 시계태엽. 어두운 시계탑 홀, 벽의 거대한 톱니, 샹들리에, 흔들리는 진자, 톱니 무늬 창으로 드는 따뜻한 빛
// 안쪽: 가운데 앞(0,-44)에 홀로 선 태엽탑 A (데크 6층 + 바깥 나선 계단, 꼭대기 탈진기 톱니),
//       양옆 작은 탑 B·C (계단 두 줄로 바닥 → 1층 회랑), 공중 톱니 섬과 다리, 바닥엔 작업대·부품 상자·쓰러진 톱니·기계 몸체
#include "blockout.h"

static const char* DIR = "assets/rooms/02/";
static const float H = ROOM_HALF, TOP = ROOM_HALF * 2.0f;

// 무늬 8 = 나무 마루 (room_02.frag). ks 0.96 / 0.97 은 frag 가 알아보는 표시: 창 유리·샹들리에 전구의 밝은 텍셀을 빛나게 한다
static const Material WOOD{ glm::vec3(0.46f, 0.28f, 0.15f), 0.45f, 40.0f, 0.0f, 8 };
static const Material IRON{ glm::vec3(0.16f, 0.14f, 0.12f), 0.6f, 48.0f, 0.0f, PAT_PLAIN, TEX_METAL, 4.0f };
static const Material BRASS{ glm::vec3(0.75f, 0.55f, 0.25f), 0.9f, 64.0f, 0.0f, PAT_PLAIN, TEX_METAL, 3.0f };
static const Material DUST{ glm::vec3(1.0f, 0.8f, 0.5f), 0.0f, 1.0f, 2.2f, 0 };

static Model *mGear, *mPendulum, *mChain, *mChandelier;
static float floorGearAng = 0.0f;

struct Spinner { glm::vec3 c; float yaw, size, speed; };          // 축(모델 z)을 yaw 로 돌린 톱니
struct Pendulum { glm::vec3 pivot; float len, period, phase; };
static std::vector<Spinner> wallGears, floorGears;
static std::vector<Pendulum> pendulums;
static std::vector<glm::vec3> dust;

static glm::mat4 rotY(float a) { return glm::rotate(glm::mat4(1.0f), a, glm::vec3(0, 1, 0)); }

// 태엽탑 A: 데크 j 윗면 높이. 맨 아래 20m, 1층 = 1층 회랑(36.54) 바로 위, 5층 = 2층 회랑(104.54)
static const float AX = 0.0f, AZ = -44.0f, D0 = 20.0f, DS = (104.54f - D0) / 5.0f, SPR = 22.0f;
static float deckY(int j) { return D0 + DS * j; }
static const Material CRATE = bo::mat(glm::vec3(0.52f, 0.36f, 0.22f), TEX_CRATE, 2.0f);
static const Material LAMP = bo::glow(glm::vec3(1.0f, 0.72f, 0.4f), 4.0f);
static const glm::vec3 WARM(1.0f, 0.66f, 0.36f);

// 바닥 소품을 흩뿌릴 때 피할 자리 (x, z, 반폭 x, 반폭 z)
static std::vector<glm::vec4> keep;
static void keepOut(float x, float z, float hx, float hz) { keep.push_back({ x, z, hx, hz }); }
static bool blocked(float x, float z, float r) {
    for (const auto& k : keep)
        if (std::abs(x - k.x) < k.z + r && std::abs(z - k.y) < k.w + r) return true;
    return false;
}

// 회랑 난간: 길이 L, gaps(오름차순) 자리마다 7m 를 비워 다리·계단이 들어오게
static void rail(glm::vec3 c, bool alongZ, float L, std::vector<float> gaps) {
    gaps.push_back(L * 0.5f + 3.5f);
    float a = -L * 0.5f;
    for (float g : gaps) {
        float b = std::min(g - 3.5f, L * 0.5f);
        if (b > a) {
            float m = (a + b) * 0.5f, l = b - a;
            addBox(alongZ ? glm::vec3(c.x, c.y, m) : glm::vec3(m, c.y, c.z), alongZ ? glm::vec3(0.3f, 1.2f, l) : glm::vec3(l, 1.2f, 0.3f), BRASS);
        }
        a = g + 3.5f;
    }
}

// 작업대: 나무 상판 + 쇠 다리 + 공구 걸이 뒤판 + 놋쇠 바이스
static void bench(float x, float z, bool alongZ, float y0 = 0.0f) {
    glm::vec3 L = alongZ ? glm::vec3(2.4f, 0, 6) : glm::vec3(6, 0, 2.4f);
    bo::box({ x, y0 + 1.05f, z }, { L.x, 0.3f, L.z }, WOOD);
    for (int i = 0; i < 4; ++i)
        bo::box({ x + ((i & 1) ? 1 : -1) * (L.x * 0.5f - 0.3f), y0 + 0.45f, z + ((i & 2) ? 1 : -1) * (L.z * 0.5f - 0.3f) }, { 0.3f, 0.9f, 0.3f }, IRON);
    bo::box(alongZ ? glm::vec3(x - 1.1f, y0 + 2.0f, z) : glm::vec3(x, y0 + 2.0f, z - 1.1f), alongZ ? glm::vec3(0.15f, 1.6f, 6) : glm::vec3(6, 1.6f, 0.15f), IRON);
    bo::box({ x + (alongZ ? 0.0f : 2.3f), y0 + 1.45f, z + (alongZ ? 2.3f : 0.0f) }, { 0.6f, 0.5f, 0.6f }, BRASS);
}

// 부품 상자 더미: 아래 줄 3개 + 위에 2개까지
static void crates(std::mt19937& r, float x, float z, float y0 = 0.0f) {
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    int n = 2 + int(U(r) * 4.0f);
    float s = 1.6f + U(r) * 0.9f;
    for (int i = 0; i < n; ++i)
        bo::box({ x + (i % 3 - 1) * (s + 0.1f) + (i / 3) * 0.4f, y0 + s * (i / 3 + 0.5f), z + (U(r) - 0.5f) * 0.5f }, glm::vec3(s), CRATE);
}

// 기계 몸체: 쇠 덩어리 + 놋쇠 띠 + 굴뚝 관 + 가운데 쪽 면에 박힌 톱니 (장식)
static void machine(float x, float y0, float z, float w, float h, float d, const Material& model) {
    bo::box({ x, y0 + h * 0.5f, z }, { w, h, d }, IRON);
    bo::box({ x, y0 + h * 0.62f, z }, { w + 0.3f, 0.5f, d + 0.3f }, BRASS);
    bo::column(x - w * 0.25f, z, y0 + h, y0 + h + 3.0f, 0.8f, BRASS);
    bo::column(x + w * 0.2f, z + d * 0.2f, y0 + h, y0 + h + 1.8f, 0.6f, BRASS);
    float g = std::min(w, h) * 0.8f;
    addModel(mGear, glm::translate(glm::mat4(1.0f), glm::vec3(x, y0 + h * 0.45f, z + (z < 0 ? 1.0f : -1.0f) * (d * 0.5f + 0.1f))) * glm::scale(glm::mat4(1.0f), glm::vec3(g)), model, false);
    keepOut(x, z, w * 0.5f, d * 0.5f);
}

static void hiddenBox(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, M_DARK, true };
    b.hidden = true;
    localBoxes.push_back(b);
}

// 모델을 가장 긴 축 = size 로 놓는다 (bake 때 가장 긴 축을 1 로 맞췄다)
static void place(Model* m, glm::vec3 p, float size, float yaw, const Material& mat, bool collide = true) {
    addModel(m, glm::translate(glm::mat4(1.0f), p) * rotY(yaw) * glm::scale(glm::mat4(1.0f), glm::vec3(size)), mat, collide);
}

// ===== 안쪽 구조 =====
static void buildInterior(const Material& model) {
    keep.clear();
    std::mt19937 rr(2002u);
    std::uniform_real_distribution<float> U(-1.0f, 1.0f), U01(0.0f, 1.0f);

    // --- 태엽탑 A: 쇠 몸통 + 놋쇠 모서리 축 + 데크 6층 (가장자리 톱니) ---
    bo::column(AX, AZ, 0, deckY(5) - 1.0f, 12, IRON);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            bo::column(AX + sx * 10.5f, AZ + sz * 10.5f, 0, deckY(5) + 9.0f, 1.2f, BRASS);
    for (int j = 0; j <= 5; ++j) {
        float T = deckY(j);
        bo::slab(AX, AZ, T - 0.04f, 24, 24, IRON);
        bo::slab(AX, AZ, T, 24, 24, WOOD, 0.04f);
        for (int side = 0; side < 4; ++side)
            for (int t = -1; t <= 1; ++t) {
                glm::vec2 n = side == 0 ? glm::vec2(1, 0) : side == 1 ? glm::vec2(-1, 0) : side == 2 ? glm::vec2(0, 1) : glm::vec2(0, -1);
                glm::vec2 p = glm::vec2(AX, AZ) + n * 12.8f + glm::vec2(-n.y, n.x) * (t * 8.0f);
                bo::box({ p.x, T - 0.6f, p.y }, { n.x != 0 ? 1.6f : 2.4f, 1.2f, n.x != 0 ? 2.4f : 1.6f }, BRASS);
            }
        bo::box({ AX + 19.0f, T - 0.5f, AZ }, { 14.0f, 1.0f, 5.0f }, IRON);           // 나선 계단 층계참 (+x 쪽)
        if (j < 5) bo::box({ AX, T + 14.6f, AZ }, { 13.0f, 0.8f, 13.0f }, BRASS);   // 몸통 띠
    }
    // 바깥 나선 계단: 한 바퀴 32칸 = 한 층. k = 38 + 32j 칸이 데크 j 높이로 +x 층계참에 닿는다 (칸 높이 0.53m)
    const float rise = DS / 32.0f, dA = glm::two_pi<float>() / 32.0f;
    for (int k = 1; k <= 38 + 32 * 5; ++k) {
        float a = (k - 38) * dA, top = D0 + rise * (k - 38);
        bo::box({ AX + std::cos(a) * SPR, top - 0.25f, AZ + std::sin(a) * SPR }, { 5.0f, 0.5f, 5.0f }, IRON);
    }
    // 꼭대기: 탈진기 톱니 받침 기둥, 닻 모양 놋쇠 팔, 모서리 축을 잇는 틀 (줄 걸 곳)
    const float C5 = deckY(5);
    bo::column(AX, AZ + 3.5f, C5, C5 + 26.5f, 1.2f, IRON);
    bo::column(AX, AZ - 3.5f, C5, C5 + 14.5f, 1.2f, IRON);
    bo::box({ AX, C5 + 27.0f, AZ + 3.5f }, { 15.0f, 1.2f, 1.2f }, BRASS);
    for (int s = -1; s <= 1; s += 2) bo::box({ AX + s * 7.0f, C5 + 24.5f, AZ + 3.5f }, { 1.0f, 5.0f, 1.0f }, BRASS);
    for (int s = -1; s <= 1; s += 2) {
        bo::box({ AX, C5 + 9.0f, AZ + s * 10.5f }, { 22.2f, 1.0f, 1.0f }, IRON);
        bo::box({ AX + s * 10.5f, C5 + 9.0f, AZ }, { 1.0f, 1.0f, 22.2f }, IRON);
    }
    keepOut(AX, AZ, 27, 27);
    // 탑 아래 작업장
    bench(AX, AZ + 14.0f, false);
    bench(AX - 15.0f, AZ, true);
    crates(rr, AX - 10.0f, AZ - 14.0f);

    // --- 가운데 층 다리: A 1층 → ±X 회랑 (가운데 쉼터), A 2층 → 공중 톱니 섬(0, 30) → B·C 3층 ---
    for (int s = -1; s <= 1; s += 2) {
        // +x 쪽은 나선 계단 바깥(26m)부터: 층계참 옆에 난간이 서면 계단에서 못 올라선다
        bo::bridge({ s > 0 ? 26.0f : -12.0f, deckY(1), AZ }, { s * (H - 10), deckY(1), AZ }, 5, IRON, 1.1f, &BRASS);
        bo::slab(s * 46.0f, AZ, deckY(1), 10, 10, IRON);
        bo::column(s * 46.0f + 4.0f, AZ + 4.0f, deckY(1), deckY(1) + 4.0f, 0.4f, BRASS);   // 등 기둥
        bo::box({ s * 46.0f + 4.0f, deckY(1) + 4.4f, AZ + 4.0f }, glm::vec3(0.8f), LAMP, false);
    }
    bo::bridge({ AX, deckY(2), AZ + 12.0f }, { 0, deckY(2), 23.5f }, 5, IRON, 1.1f, &BRASS);
    floorGears.push_back({ { 0, deckY(2) - 2.52f, 30 }, 0.0f, 18.0f, 0.08f });            // 섬 = 눕힌 큰 톱니 (윗면 = 데크 2 높이)
    hiddenBox({ 0, deckY(2) - 1.26f, 30 }, { 13.0f, 2.52f, 13.0f });
    bo::column(0, 30, deckY(2) - 10.0f, deckY(2) - 2.52f, 2.0f, BRASS);

    // --- 작은 탑 B(+x)·C(-x): 바닥 → 계단 → 데크 0(20m) → 계단 → 1층 회랑. 데크 1 발코니, 데크 2 는 섬 다리, 꼭대기 망루 ---
    const float dw[4] = { 16, 12, 14, 10 };
    for (int s = -1; s <= 1; s += 2) {
        float X = s * 46.0f, Z = 30.0f;
        bo::column(X, Z, 0, deckY(3) - 1.0f, 8, IRON);
        for (int j = 0; j < 4; ++j) {
            bo::slab(X, Z, deckY(j) - 0.04f, dw[j], dw[j], IRON);
            bo::slab(X, Z, deckY(j), dw[j], dw[j], WOOD, 0.04f);
            bo::box({ X, deckY(j) - 1.4f, Z }, { dw[j] + 1.0f, 0.4f, dw[j] + 1.0f }, BRASS);
        }
        bo::stairs({ s * 50.0f, 0, -6 }, { 0, 0, 1 }, 40, 0.5f, 0.7f, 4, IRON);
        bo::stairs({ s * 54.0f, deckY(0), 24 }, { (float)s, 0, 0 }, 32, DS / 32.0f, 0.81f, 4, IRON);
        bo::bridge({ s * 52.0f, deckY(1), 33 }, { s * (H - 10), deckY(1), 33 }, 4, IRON, 1.1f, &BRASS);
        bo::bridge({ s * 39.0f, deckY(2), Z }, { s * 6.5f, deckY(2), Z }, 5, IRON, 1.1f, &BRASS);
        for (int cx = -1; cx <= 1; cx += 2)
            for (int cz = -1; cz <= 1; cz += 2)
                bo::column(X + cx * 4.4f, Z + cz * 4.4f, deckY(3), deckY(3) + 6.0f, 0.6f, BRASS);
        bo::slab(X, Z, deckY(3) + 6.8f, 12, 12, IRON, 0.8f);
        bo::box({ X, deckY(3) + 5.0f, Z }, glm::vec3(0.9f), LAMP, false);
        bo::light({ X, deckY(2) + 5.0f, Z }, WARM * 2.0f, 26.0f);
        keepOut(X, Z, 11, 11);
        keepOut(s * 50.0f, 8, 3.5f, 15);
    }

    // --- 높은 다리 (2층 회랑 높이): A 꼭대기 → +Z 회랑, A 꼭대기 → z=-70 가로 다리 → ±X 회랑 (진자가 쓸고 가는 자리는 피했다) ---
    bo::bridge({ AX, C5, AZ + 12.0f }, { AX, C5, H - 10 }, 5, IRON, 1.1f, &BRASS);
    bo::slab(AX, 24, C5, 10, 10, IRON);
    bo::bridge({ AX, C5, AZ - 12.0f }, { AX, C5, -67.5f }, 5, IRON, 1.1f, &BRASS);
    bo::slab(AX, -70, C5, 5, 5, IRON);
    for (int s = -1; s <= 1; s += 2) bo::bridge({ s * 2.5f, C5, -70 }, { s * (H - 10), C5, -70 }, 5, IRON, 1.1f, &BRASS);

    // --- 공중 톱니 섬 (천천히 돈다, 충돌은 안쪽 네모, 축은 아래로) ---
    const glm::vec4 fg[] = { { -26, 44, -6, 14 }, { 26, 62, -4, 12 }, { -62, 60, -14, 14 }, { 64, 50, -6, 12 }, { -24, 76, 56, 16 },
                             { 28, 28, -66, 12 }, { 20, 84, 58, 14 }, { -60, 86, -66, 12 }, { 56, 70, 56, 14 }, { -56, 70, 54, 12 } };
    for (int i = 0; i < 10; ++i) {
        glm::vec3 c(fg[i].x, fg[i].y, fg[i].z);
        float s = fg[i].w;
        floorGears.push_back({ c, 0.0f, s, (i % 2 ? 0.12f : -0.1f) });
        hiddenBox(c + glm::vec3(0, 0.07f * s, 0), { 0.72f * s, 0.14f * s, 0.72f * s });
        bo::column(c.x, c.z, c.y - 4.0f, c.y, 1.0f, BRASS);
    }

    // --- 천장 들보(x = ±30, ±60)에 매단 놋쇠 추 (줄 걸 곳) ---
    const glm::vec2 wts[] = { { 60, 20 }, { -60, -20 }, { 30, -72 }, { -30, 72 }, { 60, 72 }, { -60, -72 } };
    for (auto w : wts) {
        bo::box({ w.x, 146, w.y }, { 4, 7, 4 }, BRASS);
        for (float y : { 155.0f, 165.5f })
            addModel(mChain, glm::translate(glm::mat4(1.0f), glm::vec3(w.x, y, w.y)) * glm::scale(glm::mat4(1.0f), glm::vec3(11.0f)), model, false);
    }

    // --- 바닥: 작업 단(높이 3m) 두 곳 ---
    for (int s = -1; s <= 1; s += 2) {
        float X = s * 62.0f, Z = -28.0f;
        bo::slab(X, Z, 2.96f, 18, 16, IRON, 2.96f);
        bo::slab(X, Z, 3.0f, 18, 16, WOOD, 0.04f);
        bo::stairs({ s * 47.0f, 0, Z }, { (float)s, 0, 0 }, 6, 0.5f, 1.0f, 4, IRON);
        machine(X + s * 3.0f, 3.0f, Z - 4.0f, 7, 3.5f, 3, model);
        bench(X - s * 3.0f, Z + 4.5f, false, 3.0f);
        crates(rr, X + s * 5.0f, Z + 5.0f, 3.0f);
        addModel(mGear, glm::translate(glm::mat4(1.0f), glm::vec3(X - s * 6.0f, 6.0f, Z - 5.0f)) * rotY(glm::half_pi<float>()) * glm::scale(glm::mat4(1.0f), glm::vec3(6.0f)), model);
        bo::light({ X, 8.0f, Z }, WARM * 1.8f, 22.0f);
        keepOut(X, Z, 10, 9);
        keepOut(s * 50.0f, Z, 3.5f, 3);
    }
    // 기계 몸체 (눈높이 시야 끊기)
    for (int s = -1; s <= 1; s += 2) {
        machine(s * 40.0f, 0, -14, 8, 7, 6, model);
        machine(s * 64.0f, 0, 2, 8, 9, 6, model);
    }
    machine(2, 0, 50, 10, 9, 6, model);
    machine(-22, 0, 62, 8, 12, 6, model);
    machine(36, 0, -68, 8, 10, 6, model);
    machine(-38, 0, -68, 8, 8, 6, model);
    // 보일러 (큰 북통)
    if (Model* drum = loadModel(DIR, "drum")) {
        place(drum, { 40, 0, 60 }, 14.0f, 0.0f, model);
        place(drum, { -44, 0, -40 }, 12.0f, 0.0f, model);
    }
    keepOut(40, 60, 8, 5);
    keepOut(-44, -40, 7, 4);
    // 쓰러져 반쯤 박힌 톱니 (x, z, 크기, 0 = 면이 z / 1 = 면이 x). yaw 가 0·90도라 충돌 상자가 톱니에 맞는다
    const glm::vec4 sunk[] = { { -4, -24, 8, 0 }, { 30, 44, 14, 1 }, { -52, -54, 14, 0 } };
    for (auto g : sunk) {
        addModel(mGear, glm::translate(glm::mat4(1.0f), glm::vec3(g.x, g.z * 0.15f, g.y)) * rotY(g.w * glm::half_pi<float>()) * glm::scale(glm::mat4(1.0f), glm::vec3(g.z)), model);
        keepOut(g.x, g.y, g.w > 0 ? 1.5f : g.z * 0.5f, g.w > 0 ? g.z * 0.5f : 1.5f);
    }
    // 바닥에 눕힌 멈춘 톱니 (x, z, 크기)
    const glm::vec3 flat[] = { { -66, 44, 12 }, { 20, -78, 10 }, { 66, 44, 10 } };
    for (auto g : flat) {
        glm::vec3 c(g.x, 0.07f * g.z, g.y);
        addModel(mGear, glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), -glm::half_pi<float>(), glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.z)), model, false);
        hiddenBox(c, { 0.72f * g.z, 0.14f * g.z, 0.72f * g.z });
        keepOut(g.x, g.y, g.z * 0.4f, g.z * 0.4f);
    }
    // 전투 구역 안 엄폐물 더 (절반 이상은 비운다)
    bench(-18, -12, false);
    bench(2, 20, false);
    crates(rr, 20, 22);
    crates(rr, -22, -18);
    crates(rr, 22, -23);
    // 바깥 둘레에 부품 상자 더미 흩뿌리기
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) keepOut(sx * 72.0f, sz * 70.0f, 9, 9);   // 모서리 나선 계단
    for (int i = 0, tries = 0; i < 22 && tries < 500; ++tries) {
        float x = U(rr) * 74.0f, z = -78.0f + U01(rr) * 152.0f;
        if (std::abs(x) < 36.0f && std::abs(z) < 36.0f) continue;
        if (blocked(x, z, 4.0f)) continue;
        crates(rr, x, z);
        keepOut(x, z, 4, 2);
        ++i;
    }

    // 탑 A 불빛 (데크와 꼭대기), 섬 불빛
    for (glm::vec3 p : { glm::vec3(AX + 8, deckY(1) + 4, AZ + 8), glm::vec3(AX - 8, deckY(3) + 4, AZ - 8), glm::vec3(AX + 8, C5 + 5, AZ + 8) }) {
        bo::light(p, WARM * 2.3f, 32.0f);
        bo::box(p, glm::vec3(0.7f), LAMP, false);
    }
    bo::light({ 0, deckY(2) + 4.0f, 30 }, WARM * 2.0f, 28.0f);
}

static void build() {
    addRoomShell(glm::vec3(0.30f, 0.22f, 0.15f), glm::vec3(0.40f, 0.27f, 0.16f));

    Model* tower = loadModel(DIR, "towerclock");
    Model* window = loadModel(DIR, "window");
    Model* stair = loadModel(DIR, "stair");
    Model* cluster = loadModel(DIR, "gear_cluster");
    Model* wallclock = loadModel(DIR, "wallclock");
    Model* armchair = loadModel(DIR, "armchair");
    Model* drum = loadModel(DIR, "drum");
    Model* grandfather = loadModel(DIR, "grandfather");
    Model* pillar = loadModel(DIR, "pillar");
    mGear = loadModel(DIR, "gear_big");
    mPendulum = loadModel(DIR, "pendulum");
    mChain = loadModel(DIR, "chain");
    mChandelier = loadModel(DIR, "chandelier");
    const Material model = modelMaterial();

    // 나무 마루: 바닥 가운데 포털 자리(16m)는 비운다
    const float e = 8.0f, w = H - e;
    addBox({ 0, 0.02f, (e + H) * 0.5f }, { 2 * H, 0.04f, w }, WOOD);
    addBox({ 0, 0.02f, -(e + H) * 0.5f }, { 2 * H, 0.04f, w }, WOOD);
    addBox({ (e + H) * 0.5f, 0.02f, 0 }, { w, 0.04f, 2 * e }, WOOD);
    addBox({ -(e + H) * 0.5f, 0.02f, 0 }, { w, 0.04f, 2 * e }, WOOD);

    // 천장: 엔진은 방의 천장 외벽을 그리지 않는다(하늘). 시계탑 홀은 어두워야 하니 판을 덮고, 가운데 포털 자리만 천창으로 남긴다
    addBox({ 0, TOP - 0.5f, (e + H) * 0.5f }, { 2 * H, 1, w }, IRON);
    addBox({ 0, TOP - 0.5f, -(e + H) * 0.5f }, { 2 * H, 1, w }, IRON);
    addBox({ (e + H) * 0.5f, TOP - 0.5f, 0 }, { w, 1, 2 * e }, IRON);
    addBox({ -(e + H) * 0.5f, TOP - 0.5f, 0 }, { w, 1, 2 * e }, IRON);

    // 창 벽(-Z): 톱니 무늬 아치 창을 벽 가득. 가운데 포털 자리(y = H) 는 비운다
    Material glass = model; glass.ks = 0.96f;
    for (int row = 0; row < 5; ++row)
        for (int col = -3; col <= 3; ++col) {
            float x = col * 22.0f, y = 20.0f + row * 34.0f;
            if (col == 0 && std::abs(y - H) < 25.0f) continue;
            place(window, { x, y, -H + 2.6f }, 31.0f, 0.0f, glass, false);
        }
    // 창 뒤 어두운 쇠 벽 (외벽의 밝은 타일이 창 사이로 보이지 않게). 가운데 포털 자리는 비운다
    addBox({ -(e + H) * 0.5f, H, -H + 0.2f }, { w, 2 * H, 0.4f }, IRON);
    addBox({ (e + H) * 0.5f, H, -H + 0.2f }, { w, 2 * H, 0.4f }, IRON);
    addBox({ 0, (H - e) * 0.5f, -H + 0.2f }, { 2 * e, H - e, 0.4f }, IRON);
    addBox({ 0, (3 * H + e) * 0.5f, -H + 0.2f }, { 2 * e, H - e, 0.4f }, IRON);
    for (int col = -3; col <= 3; ++col)       // 창 사이 쇠 기둥
        if (col != 0) addBox({ col * 22.0f + 11.0f * (col > 0 ? -1.0f : 1.0f), H, -H + 1.0f }, { 1.6f, 2 * H, 2.0f }, IRON);

    // 회랑 두 층 (±X, +Z 벽). 창 벽은 비워서 빛이 막히지 않게
    // 난간은 다리·계단이 닿는 자리를 비운다 (1층: 탑 A 다리 z=-44, 계단 z=24, 발코니 다리 z=33 / 2층: 높은 다리 z=-70, x=0)
    for (float y : { 36.0f, 104.0f }) {
        const bool low = y < 50.0f;
        for (int s = -1; s <= 1; s += 2) {
            addBox({ s * (H - 5), y, 0 }, { 10, 1, 2 * H }, IRON);
            addBox({ s * (H - 5), y + 0.52f, 0 }, { 10, 0.04f, 2 * H }, WOOD);
            rail({ s * (H - 10), y + 1.1f, 0 }, true, 2 * H - 20, low ? std::vector<float>{ AZ, 24.0f, 33.0f } : std::vector<float>{ -70.0f });
        }
        addBox({ 0, y, H - 5 }, { 2 * H - 20, 1, 10 }, IRON);
        addBox({ 0, y + 0.52f, H - 5 }, { 2 * H - 20, 0.04f, 10 }, WOOD);
        rail({ 0, y + 1.1f, H - 10 }, false, 2 * H - 20, low ? std::vector<float>{} : std::vector<float>{ 0.0f });
    }
    // 1층 회랑을 받치는 장식 기둥, 2층은 쇠 기둥
    for (int s = -1; s <= 1; s += 2)
        for (float z : { -60.0f, -30.0f, 30.0f, 60.0f }) {
            addModel(pillar, glm::translate(glm::mat4(1.0f), glm::vec3(s * (H - 9), 0, z)) * glm::scale(glm::mat4(1.0f), glm::vec3(14, 35.5f, 14)), model);
            addBox({ s * (H - 9), 70, z }, { 1.5f, 68, 1.5f }, IRON);
        }
    for (float x : { -60.0f, -30.0f, 30.0f, 60.0f }) {
        addModel(pillar, glm::translate(glm::mat4(1.0f), glm::vec3(x, 0, H - 9)) * glm::scale(glm::mat4(1.0f), glm::vec3(14, 35.5f, 14)), model);
        addBox({ x, 70, H - 9 }, { 1.5f, 68, 1.5f }, IRON);
    }

    // 나선 계단: 네 모서리에서 1층 회랑, 뒤쪽 두 모서리는 2층까지
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            glm::vec3 p(sx * 72.0f, 0, sz * 70.0f);
            place(stair, p + glm::vec3(0, 18, 0), 36.0f, 0.0f, model);
            if (sz > 0) {
                place(stair, p + glm::vec3(0, 54, 0), 34.0f, 1.0f, model);
                place(stair, p + glm::vec3(0, 87, 0), 34.0f, 2.0f, model);
            }
        }

    // 천장 들보 (줄 걸 곳). 천장 가운데 포털 자리는 피한다
    for (float z : { -60.0f, -30.0f, 30.0f, 60.0f }) addBox({ 0, TOP - 4, z }, { 2 * H, 3, 2 }, IRON);
    for (float x : { -60.0f, -30.0f, 30.0f, 60.0f }) addBox({ x, TOP - 7, 0 }, { 2, 3, 2 * H }, IRON);

    // 큰 시계: +Z 벽 위쪽 (포털 위)
    place(tower, { 0, 142, H - 6 }, 46.0f, glm::pi<float>(), model);

    // 벽의 거대한 톱니 (돌아간다): ±X 벽 두 개씩, +Z 벽 양옆
    wallGears = {
        { {  H - 4, 70, -40 }, -glm::half_pi<float>(), 40, 0.12f }, { {  H - 4, 70, 40 }, -glm::half_pi<float>(), 30, -0.16f },
        { { -H + 4, 70, -40 }, glm::half_pi<float>(), 30, 0.16f }, { { -H + 4, 70, 40 }, glm::half_pi<float>(), 40, -0.12f },
        { { -45, 70, H - 4 }, glm::pi<float>(), 36, 0.1f }, { { 45, 70, H - 4 }, glm::pi<float>(), 36, -0.1f },
        { { -42, 140, H - 4 }, glm::pi<float>(), 22, -0.2f }, { { 42, 140, H - 4 }, glm::pi<float>(), 22, 0.2f },
    };
    // 태엽탑 A 기둥 양면(±z)의 톱니 (데크 사이, 머리 위 높이) + 꼭대기 탈진기 톱니
    for (int j = 0; j < 5; ++j)
        for (int s = -1; s <= 1; s += 2)
            wallGears.push_back({ { AX, deckY(j) + 8.45f, AZ + s * 6.9f }, s > 0 ? 0.0f : glm::pi<float>(), 10.0f, (j % 2 ? 0.3f : -0.3f) * s });
    wallGears.push_back({ { AX, deckY(5) + 13.5f, AZ }, 0.0f, 20.0f, 0.22f });
    for (auto& g : wallGears) {
        glm::vec3 n(std::sin(g.yaw), 0, std::cos(g.yaw));          // 모델 z 축이 향하는 쪽 (방 안쪽)
        glm::vec3 s = glm::abs(n) * 5.0f + (glm::vec3(1.0f) - glm::abs(n)) * g.size;
        hiddenBox(g.c, s);
    }
    // 바닥에 눕힌 톱니 (천천히 도는 낮은 단)
    floorGears = { { { -24, 0, 8 }, 0, 18, 0.15f }, { { 22, 0, -12 }, 0, 14, -0.2f } };
    for (auto& g : floorGears) hiddenBox(g.c + glm::vec3(0, 1.2f, 0), { g.size, 2.4f, g.size });

    // 톱니 뭉치 패널, 벽시계
    for (int s = -1; s <= 1; s += 2) {
        place(cluster, { s * (H - 2), 54, -76 }, 18.0f, -s * glm::half_pi<float>(), model, false);
        place(cluster, { s * (H - 2), 125, 10 }, 24.0f, -s * glm::half_pi<float>(), model, false);
        for (float z : { -10.0f, 12.0f, 66.0f }) place(wallclock, { s * (H - 3), 20, z }, 8.0f, -s * glm::half_pi<float>(), model, false);
        for (float z : { -70.0f, -20.0f, 25.0f, 72.0f }) place(wallclock, { s * (H - 4), 128 + std::abs(z) * 0.2f, z }, 12.0f, -s * glm::half_pi<float>(), model, false);
    }
    for (float x : { -70.0f, -24.0f, 24.0f, 70.0f }) place(wallclock, { x, 18, H - 3 }, 9.0f, glm::pi<float>(), model, false);

    // 진자 (흔들린다): 천장 들보에 매단다
    pendulums = { { { -50, TOP - 9, 30 }, 92, 7.0f, 0.0f }, { { 50, TOP - 9, -30 }, 92, 7.0f, 1.7f }, { { 0, TOP - 9, 40 }, 60, 5.5f, 0.6f } };
    for (const auto& p : pendulums) addBox(p.pivot + glm::vec3(0, 1.5f, 0), { 4, 3, 24 }, BRASS);

    // 샹들리에 네 개 + 사슬 (줄 걸 곳, 따뜻한 불빛)
    Material bulbs = model; bulbs.ks = 0.97f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            glm::vec3 p(sx * 34.0f, 118, sz * 34.0f);
            place(mChandelier, p, 16.0f, 0.4f * sx * sz, bulbs);
            for (float y = p.y + 8.0f; y < TOP - 2; y += 12.0f)
                addModel(mChain, glm::translate(glm::mat4(1.0f), { p.x, y + 6, p.z }) * glm::scale(glm::mat4(1.0f), glm::vec3(12.0f)), model, false);
            localLights.push_back({ p, glm::vec3(1.0f, 0.72f, 0.42f) * 3.5f, 55.0f });
        }
    // 늘어진 사슬
    std::mt19937 r(202u);
    std::uniform_real_distribution<float> U(-1.0f, 1.0f);
    for (int i = 0; i < 14; ++i) {
        glm::vec3 p(U(r) * 70.0f, 0, U(r) * 70.0f);
        if (glm::length(glm::vec2(p.x, p.z)) < 20.0f) continue;
        int n = 2 + i % 3;
        for (int k = 0; k < n; ++k)
            addModel(mChain, glm::translate(glm::mat4(1.0f), { p.x, TOP - 6 - 10.5f * (k + 0.5f), p.z }) * rotY(i * 0.7f) * glm::scale(glm::mat4(1.0f), glm::vec3(11.0f)), model, false);
    }

    // 바닥 전투 구역 엄폐물: 괘종시계, 북통, 안락의자
    const glm::vec3 clocks[] = { { -12, 0, -18 }, { 14, 0, 16 }, { -16, 0, 22 }, { 26, 0, 4 }, { -30, 0, -6 } };
    for (int i = 0; i < 5; ++i) place(grandfather, clocks[i], 8.0f, i * 1.3f, model);
    const glm::vec3 drums[] = { { 8, 0, -22 }, { -6, 0, 14 }, { 30, 0, -24 }, { -26, 0, -26 }, { 12, 0, 28 } };
    for (int i = 0; i < 5; ++i) place(drum, drums[i], 6.0f, i * 0.9f, model);
    place(drum, drums[2] + glm::vec3(0, 3.2f, 0), 6.0f, 2.2f, model);
    place(armchair, { -10, 0, 4 }, 1.7f, 1.0f, model);
    place(armchair, { -12.5f, 0, 6.5f }, 1.7f, 2.4f, model);
    place(armchair, { 18, 0, -4 }, 1.7f, -2.0f, model);
    // 놋쇠 난간 엄폐물
    addBox({ 0, 0.6f, -12 }, { 8, 1.2f, 0.5f }, BRASS);
    addBox({ 12, 0.6f, 0 }, { 0.5f, 1.2f, 8 }, BRASS);
    addBox({ -4, 0.6f, 12 }, { 8, 1.2f, 0.5f }, BRASS);

    // 창으로 드는 빛 (창 앞 공중)과 바닥 등
    for (float x : { -44.0f, 0.0f, 44.0f })
        for (float y : { 30.0f, 120.0f })
            localLights.push_back({ { x, y, -H + 10 }, glm::vec3(1.0f, 0.82f, 0.55f) * 5.0f, 75.0f });
    for (glm::vec3 p : { glm::vec3(-14, 9, -18), glm::vec3(16, 9, 16), glm::vec3(26, 9, 4), glm::vec3(-30, 9, -6) })
        localLights.push_back({ p, glm::vec3(1.0f, 0.6f, 0.3f) * 1.6f, 22.0f });

    buildInterior(model);

    // 먼지: 창 쪽에 더 많이
    dust.clear();
    std::uniform_real_distribution<float> U01(0.0f, 1.0f);
    for (int i = 0; i < 260; ++i) {
        float t = U01(r);
        dust.push_back({ U(r) * 80.0f, 3.0f + U01(r) * 160.0f, -H + 4 + t * t * 150.0f });
    }
}

static void update(float dt) {
    floorGearAng += dt;
    for (size_t i = 0; i < dust.size(); ++i) {
        glm::vec3& p = dust[i];
        p.y += dt * (0.25f + 0.2f * std::sin(i * 1.7f));
        p.x += dt * 0.3f * std::sin(globalTime * 0.3f + i);
        if (p.y > TOP - 8) p.y = 3.0f;
    }
}

static void draw() {
    glm::mat4 W = roomToWorld();
    const Material model = modelMaterial();
    float t = globalTime;
    for (const auto& g : wallGears)
        drawModel(mGear, W * glm::translate(glm::mat4(1.0f), g.c) * rotY(g.yaw) *
                  glm::rotate(glm::mat4(1.0f), t * g.speed, glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.size)), model);
    for (const auto& g : floorGears)   // 눕힌 톱니: 모델 z 축을 위로
        drawModel(mGear, W * glm::translate(glm::mat4(1.0f), g.c + glm::vec3(0, 0.07f * g.size, 0)) *
                  glm::rotate(glm::mat4(1.0f), floorGearAng * g.speed, glm::vec3(0, 1, 0)) *
                  glm::rotate(glm::mat4(1.0f), -glm::half_pi<float>(), glm::vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(g.size)), model);
    if (mPendulum)
        for (const auto& p : pendulums) {
            float a = 0.32f * std::sin(t * glm::two_pi<float>() / p.period + p.phase);
            drawModel(mPendulum, W * glm::translate(glm::mat4(1.0f), p.pivot) * glm::rotate(glm::mat4(1.0f), a, glm::vec3(1, 0, 0)) *
                      glm::scale(glm::mat4(1.0f), glm::vec3(p.len)) * glm::translate(glm::mat4(1.0f), glm::vec3(0, -mPendulum->bmax.y, 0)), model);
        }
    if (shadowPass) return;
    for (size_t i = 0; i < dust.size(); ++i)
        drawMesh(cubeMesh, W * TRS(dust[i], glm::vec3(0.07f + 0.05f * float(i % 3))), DUST);
}

REGISTER_ROOM(RoomDef{ 2, "CLOCKWORK", "rooms/room_02.frag", build, update, draw, STYLE_REAL });

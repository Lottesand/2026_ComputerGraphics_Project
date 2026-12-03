// 18번 칸: 마블 스타크 타워 (프로토타입). 맨해튼 미드타운 그랜드 센트럴 일대를 실제 크기 1:1 로 (OpenStreetMap 건물 외곽선·높이).
//   방은 직사각형 356 x 316m, 높이 하늘 (방 24 처럼 roomHalfLocal). 격자를 방 축에 맞춰 29도 돌렸다: 방 x = 동쪽, 방 z = 남쪽(다운타운).
//   건물: tools/stark_export.py → assets/rooms/18/city.txt (건물 4천여 채: 방 안 300 채는 충돌, 그 밖은 배경). 크라이슬러는 OSM 부분 높이 그대로(319m).
//   메트라이프 자리(200 Park Ave)에 영화의 스타크 타워를 손으로 세운다: 메트라이프식 팔각 몸통(세로 핀) → 꼭대기 둘레 빛 띠(어벤져스 로고),
//   동쪽으로 내민 둥근 착륙장, 위로 좁아지는 유리 상층, 꼭대기 아크 리액터 → 하늘의 치타우리 포털까지 빛기둥.
//   하늘·포털·창·글자는 room_18.frag. 참고 사진: assets/rooms/18/raw/refs (README.md)
#include "blockout.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace r18 {

const glm::vec3 HALF(178.0f, 240.0f, 158.0f);
// 포털 6개 (방 좌표, +x -x +y -y +z -z): 길 위 빈 공중
const glm::vec3 PORTALS[6] = { { 165.0f, 35.0f, -28.0f }, { -160.0f, 25.0f, 12.0f }, { 40.0f, 290.0f, 60.0f },
                               { 0.0f, 6.0f, 86.0f }, { 92.0f, 20.0f, 148.0f }, { 92.0f, 20.0f, -148.0f } };
// 스타크 타워 (메트라이프 자리)
const glm::vec3 TOWER(-63.0f, 0.0f, -88.0f);
const float SLAB_TOP = 206.0f, CROWN_TOP = 292.0f;
const glm::vec3 PORTAL_SKY(-70.0f, 900.0f, -95.0f);   // 하늘 포털 (셰이더가 방향으로 그린다)

// 무늬 (room_18.frag 와 같다)
enum { P_BLD = 8, P_GCT = 9, P_CHRY = 10, P_GLASS = 11, P_STONE = 12, P_SKY = 13, P_FIN = 14, P_SGLASS = 15, P_RING = 16, P_PAD = 17,
       P_ROAD = 18, P_WALK = 19, P_DECK = 20, P_MARK = 21, P_SMOKE = 22, P_GREEN = 23, P_TRIM = 24, P_MFIN = 25, P_STEEL = 26, P_FIRE = 27 };
Material M(glm::vec3 c, int pat, float ks = 0.2f, float shin = 24.0f, float emis = 0.0f) { return Material{ c, ks, shin, emis, pat, -1, 1.0f }; }

std::ifstream openAsset(const std::string& p) {
    for (const char* base : { "", "Cube/" }) {
        std::ifstream f(std::string(base) + p);
        if (f.is_open()) return f;
    }
    return std::ifstream();
}

// 정점: 위치, 법선, 정점 색 = 법선 * (1 + 씨앗*0.01) (길이로 건물 씨앗을 셰이더에 넘긴다. 방향은 법선이라 외곽선 계산엔 그대로)
void vert(std::vector<float>& d, glm::vec3 p, glm::vec3 n, float seed) {
    glm::vec3 c = n * (1.0f + seed * 0.01f);
    d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, c.x, c.y, c.z });
}
void tri(std::vector<float>& d, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 n, float seed) {
    if (glm::dot(glm::cross(b - a, c - a), n) < 0.0f) std::swap(b, c);
    vert(d, a, n, seed); vert(d, b, n, seed); vert(d, c, n, seed);
}
bool inside2(const std::vector<glm::vec2>& p, glm::vec2 q) {
    bool c = false;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x) c = !c;
    return c;
}
// 다각형 기둥 (y0 ~ y1): 옆면 + 윗면 (tris: 윗면 삼각형 번호, 비면 부채꼴)
void prism(std::vector<float>& d, const std::vector<glm::vec2>& p, const std::vector<int>& tris, float y0, float y1, float seed, bool top = true, bool bottom = false) {
    size_t n = p.size();
    for (size_t i = 0; i < n; ++i) {
        glm::vec2 a = p[i], b = p[(i + 1) % n], e = b - a;
        if (glm::length(e) < 0.05f) continue;
        glm::vec2 nn = glm::normalize(glm::vec2(e.y, -e.x));
        if (inside2(p, (a + b) * 0.5f + nn * 0.05f)) nn = -nn;
        glm::vec3 N(nn.x, 0.0f, nn.y);
        glm::vec3 A(a.x, y0, a.y), B(b.x, y0, b.y), C(b.x, y1, b.y), D(a.x, y1, a.y);
        tri(d, A, B, C, N, seed);
        tri(d, A, C, D, N, seed);
    }
    if (bottom)
        for (size_t i = 1; i + 1 < n; ++i) tri(d, { p[0].x, y0, p[0].y }, { p[i].x, y0, p[i].y }, { p[i + 1].x, y0, p[i + 1].y }, glm::vec3(0, -1, 0), seed);
    if (!top) return;
    glm::vec3 up(0, 1, 0);
    if (tris.size() >= 3) {
        for (size_t k = 0; k + 2 < tris.size(); k += 3) {
            glm::vec2 a = p[tris[k]], b = p[tris[k + 1]], c = p[tris[k + 2]];
            tri(d, { a.x, y1, a.y }, { b.x, y1, b.y }, { c.x, y1, c.y }, up, seed);
        }
    } else
        for (size_t i = 1; i + 1 < n; ++i) tri(d, { p[0].x, y1, p[0].y }, { p[i].x, y1, p[i].y }, { p[i + 1].x, y1, p[i + 1].y }, up, seed);
}
// 아래 다각형(y0) → 위 다각형(y1) 로 잇는 기둥 (점 수가 같다). 옆면 법선은 면마다 계산, 윗면 부채꼴
void loft(std::vector<float>& d, const std::vector<glm::vec2>& lo, float y0, const std::vector<glm::vec2>& hi, float y1, float seed) {
    size_t n = lo.size();
    glm::vec2 cl(0.0f);
    for (auto& v : lo) cl += v / (float)n;
    for (size_t i = 0; i < n; ++i) {
        size_t j = (i + 1) % n;
        glm::vec3 A(lo[i].x, y0, lo[i].y), B(lo[j].x, y0, lo[j].y), C(hi[j].x, y1, hi[j].y), D(hi[i].x, y1, hi[i].y);
        glm::vec3 N = glm::normalize(glm::cross(B - A, D - A));
        glm::vec2 mid = (lo[i] + lo[j]) * 0.5f;
        if (glm::dot(glm::vec2(N.x, N.z), mid - cl) < 0.0f) N = -N;
        tri(d, A, B, C, N, seed);
        tri(d, A, C, D, N, seed);
    }
    for (size_t i = 1; i + 1 < n; ++i) tri(d, { hi[0].x, y1, hi[0].y }, { hi[i].x, y1, hi[i].y }, { hi[i + 1].x, y1, hi[i + 1].y }, glm::vec3(0, 1, 0), seed);
}
std::vector<glm::vec2> rectP(float x0, float z0, float x1, float z1) { return { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } }; }
// 모서리를 깎은 팔각 (메트라이프 평면)
std::vector<glm::vec2> octo(glm::vec2 c, float hx, float hz, float cut) {
    return { { c.x - hx + cut, c.y - hz }, { c.x + hx - cut, c.y - hz }, { c.x + hx, c.y - hz + cut }, { c.x + hx, c.y + hz - cut },
             { c.x + hx - cut, c.y + hz }, { c.x - hx + cut, c.y + hz }, { c.x - hx, c.y + hz - cut }, { c.x - hx, c.y - hz + cut } };
}

// 다각형을 안쪽으로 d 만큼 줄인다 (꼭짓점을 이웃 두 변의 안쪽 법선 합 방향으로, 뾰족한 곳은 2d 까지). d < 0 이면 바깥으로
std::vector<glm::vec2> insetP(const std::vector<glm::vec2>& p, float d) {
    size_t n = p.size();
    float area = 0.0f;
    for (size_t i = 0; i < n; ++i) area += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
    float sg = area > 0.0f ? 1.0f : -1.0f;
    auto inN = [&](glm::vec2 e) { float L = glm::length(e); return L < 1e-4f ? glm::vec2(0.0f) : glm::vec2(-e.y, e.x) * (sg / L); };
    std::vector<glm::vec2> o(n);
    for (size_t i = 0; i < n; ++i) {
        glm::vec2 a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n];
        glm::vec2 m = inN(b - a) + inN(c - b);
        float L = glm::length(m);
        if (L < 1e-3f) { o[i] = b; continue; }
        m /= L;
        float k = std::max(glm::dot(m, inN(c - b) + inN(b - a)) * 0.5f, 0.5f);
        o[i] = b + m * (d / k);
    }
    return o;
}
// 셰이더와 같은 건물 모양 고르기: 씨앗(정수)만으로 정한다 (room_18.frag 의 styleT, bayW)
float styleT(float sd) { float x = sd * 0.6180339f; return x - std::floor(x); }
float bayW(float sd) { float x = sd * 0.381966f; return 2.6f + (x - std::floor(x)) * 1.2f; }

// 방 안 건물 외벽을 입체로: 몸통을 0.45m 안으로 들이고, 원래 외곽선까지 나오는 기둥·띠·핀을 붙인다 (충돌 상자는 원래 외곽선 그대로)
//   석조: 창 칸 사이마다 세로 기둥 + 일곱 층마다 돌림띠 / 띠 창: 층마다 콘크리트 띠가 튀어나와 창 띠 위에 그늘 / 유리: 3m 마다 금속 핀
//   아래 5m 는 원래 외곽선 그대로 (1층 가게 진열창 받침)
const float RELIEF = 0.45f;
void reliefBuilding(std::vector<float>& body, std::vector<float>& trim, std::vector<float>& fin, const std::vector<glm::vec2>& p, const std::vector<int>& tris,
                    float mh, float h, float seed, int style, float every = 1.0f) {   // style 0 석조, 1 띠 창, 2 유리. every: 기둥·핀 간격 배수 (먼 배경은 2)
    float y0 = mh < 0.5f ? std::min(mh + 5.0f, h) : mh;
    if (y0 > mh) {
        prism(body, p, tris, mh, y0, seed);
        prism(trim, insetP(p, -0.6f), tris, y0 - 0.45f, y0, seed, true, true);   // 1층 위 처마 (가게 차양 자리)
    }
    std::vector<glm::vec2> in = insetP(p, RELIEF);
    prism(body, in, tris, y0, h, seed);
    if (h - y0 < 3.0f) return;
    if (style == 1) {
        std::vector<glm::vec2> out = insetP(p, -0.1f);
        for (float fy = std::ceil(y0 / 3.8f) * 3.8f; fy < h - 1.5f; fy += 3.8f)
            prism(trim, out, tris, std::max(fy - 0.53f, y0), std::min(fy + 1.22f, h), seed, true, true);
        return;
    }
    if (style == 0) {
        std::vector<glm::vec2> out = insetP(p, -0.15f);
        for (float fy = std::ceil((y0 + 3.0f) / 25.2f) * 25.2f; fy < h - 4.0f; fy += 25.2f) prism(trim, out, tris, fy - 0.7f, fy, seed, true, true);
    }
    float step = (style == 0 ? bayW(seed) : 3.0f) * every, w = style == 0 ? 0.55f : 0.16f;
    std::vector<float>& d = style == 0 ? trim : fin;
    size_t n = p.size();
    for (size_t i = 0; i < n; ++i) {
        glm::vec2 a = p[i], b = p[(i + 1) % n], e = b - a;
        float L = glm::length(e);
        if (L < 2.0f) continue;
        glm::vec2 ed = e / L, nIn(-ed.y, ed.x);
        if (!inside2(p, (a + b) * 0.5f + nIn * 0.3f)) nIn = -nIn;
        glm::vec2 T(nIn.y, -nIn.x);                    // 셰이더의 u 방향 (바깥 법선 n 에 대해 (-n.z, n.x))
        float ua = glm::dot(a, T), du = glm::dot(ed, T);   // du = ±1
        float u0 = std::min(ua, ua + du * L), u1 = std::max(ua, ua + du * L);
        for (float k = std::ceil((u0 + 0.6f) / step); k * step < u1 - 0.6f; k += 1.0f) {
            glm::vec2 q = a + ed * ((k * step - ua) / du);
            glm::vec2 c0 = q - ed * (w * 0.5f), c1 = q + ed * (w * 0.5f);
            prism(d, { c0, c1, c1 + nIn * (RELIEF + 0.05f), c0 + nIn * (RELIEF + 0.05f) }, {}, y0, h, seed, false);
        }
    }
}

struct Group { std::vector<float> d; Mesh mesh; Material mat; };
const int NG = 20;      // 13 흰 차선·횡단보도, 14 노란 중앙선, 15 연기 기둥, 16 지붕 정원, 17 벽 돌출(기둥·띠), 18 유리탑 금속 핀, 19 고가 철골
Group groups[NG];
bool loaded = false;
struct Car { int kind; glm::vec3 p; float yaw; };   // kind 0 택시, 1 승용차, 2 버스, 3 불탄 택시, 4 순찰차
std::vector<Car> cars;           // 버려진 차 (city.txt V 줄)
// Meshy 소품 (assets/rooms/18/raw/ASSETS.md). 자리는 build 에서 건물 바닥 모양·횡단보도로 한 번 정한다
enum { M_LEVI, M_CHARIOT, M_RUBBLE, M_GLORY, M_WATER, M_LAMP, M_SIGNAL, M_SUBWAY, M_HYDRANT, M_N };
const char* PROP_NAMES[M_N] = { "leviathan_wreck", "chariot_wreck", "rubble_pile", "gc_glory", "water_tower", "street_lamp", "traffic_signal", "subway_entrance", "hydrant" };
struct Prop { int m; glm::vec3 p; float yaw; };
std::vector<Prop> props;
struct Foot { std::vector<glm::vec2> p; glm::vec2 lo, hi; float h, mh; int kind; };
bool inAnyFoot(const std::vector<Foot>& fs, glm::vec2 q, float pad) {
    for (const Foot& f : fs)
        if (q.x > f.lo.x - pad && q.x < f.hi.x + pad && q.y > f.lo.y - pad && q.y < f.hi.y + pad && inside2(f.p, q)) return true;
    return false;
}
// 땅 위 평평한 띠 (y 높이, a→b 방향 길이, 폭 w)
void flatStrip(std::vector<float>& d, glm::vec2 a, glm::vec2 b, float w, float y) {
    glm::vec2 e = b - a;
    float L = glm::length(e);
    if (L < 0.01f) return;
    glm::vec2 n = glm::vec2(-e.y, e.x) / L * (w * 0.5f);
    glm::vec3 up(0, 1, 0);
    glm::vec3 A(a.x + n.x, y, a.y + n.y), B(b.x + n.x, y, b.y + n.y), C(b.x - n.x, y, b.y - n.y), D(a.x - n.x, y, a.y - n.y);
    tri(d, A, B, C, up, 0.0f);
    tri(d, A, C, D, up, 0.0f);
}
std::vector<Box> cityBoxes;      // 방 안 충돌 (건물 띠, 고가)

void hidden(glm::vec3 c, glm::vec3 s) {
    Box b{ c, s, Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, 0 }, true };
    b.hidden = true;
    cityBoxes.push_back(b);
}

// ---------------- 스타크 타워 ----------------
void buildStark() {
    std::vector<float>& fin = groups[8].d;     // 몸통 (세로 핀)
    std::vector<float>& gl = groups[9].d;      // 유리 상층·경사 유리
    std::vector<float>& ring = groups[10].d;   // STARK 띠
    std::vector<float>& pad = groups[11].d;    // 착륙장·지붕 판
    glm::vec2 c(TOWER.x, TOWER.z);
    // 받침 (그랜드 센트럴 북쪽 끝을 덮는 낮은 몸통) + 팔각 몸통
    std::vector<glm::vec2> base = rectP(c.x - 44, c.y - 54, c.x + 44, c.y + 52);
    prism(fin, base, {}, 0.0f, 28.0f, 3.0f);
    hidden({ c.x, 14.0f, c.y - 1.0f }, { 88.0f, 28.0f, 106.0f });
    std::vector<glm::vec2> slab = octo(c, 36.0f, 20.0f, 7.0f);
    prism(fin, slab, {}, 28.0f, SLAB_TOP, 5.0f);
    hidden({ c.x, (28.0f + SLAB_TOP) * 0.5f, c.y }, { 72.0f, SLAB_TOP - 28.0f, 40.0f });
    // 몸통 위 판 (데크): 플레이어가 서는 곳
    prism(pad, octo(c, 37.0f, 21.0f, 7.5f), {}, SLAB_TOP, SLAB_TOP + 1.2f, 1.0f);
    // STARK 띠: 몸통 꼭대기를 둘러싼 휜 띠 (남쪽·동쪽, 그랜드 센트럴과 42번가를 본다). 타원 반지름 41 x 25, 각도 -20 ~ 200 도
    const int SEG = 48;
    float a0 = glm::radians(-30.0f), a1 = glm::radians(200.0f);
    for (int i = 0; i < SEG; ++i) {
        float t0 = a0 + (a1 - a0) * i / SEG, t1 = a0 + (a1 - a0) * (i + 1) / SEG;
        glm::vec3 p0(c.x + cosf(t0) * 41.0f, 0, c.y + sinf(t0) * 25.0f), p1(c.x + cosf(t1) * 41.0f, 0, c.y + sinf(t1) * 25.0f);
        glm::vec3 n = glm::normalize(glm::vec3(cosf((t0 + t1) * 0.5f) / 41.0f, 0, sinf((t0 + t1) * 0.5f) / 25.0f));
        // 씨앗 자리에 띠 위 위치(0~1)를 넣는다: 셰이더가 글자를 그린다
        float s = 100.0f * i / SEG;
        float y0 = SLAB_TOP - 5.0f, y1 = SLAB_TOP + 4.0f;
        tri(ring, { p0.x, y0, p0.z }, { p1.x, y0, p1.z }, { p1.x, y1, p1.z }, n, s);
        tri(ring, { p0.x, y0, p0.z }, { p1.x, y1, p1.z }, { p0.x, y1, p0.z }, n, s);
        tri(ring, { p0.x, y0, p0.z }, { p1.x, y1, p1.z }, { p1.x, y0, p1.z }, -n, s);    // 뒷면
        tri(ring, { p0.x, y0, p0.z }, { p0.x, y1, p0.z }, { p1.x, y1, p1.z }, -n, s);
    }
    // 어벤져스 로고 판: 띠 남쪽 가운데 앞에 세운 지름 20m 원판 (씨앗 999 = 셰이더가 로고를 그린다)
    {
        const glm::vec3 lc(c.x, SLAB_TOP + 5.0f, c.y + 25.0f + 1.6f);   // 경사 유리 띠(201m 까지) 위로
        const int K = 40;
        const float RR = 10.0f, TH = 1.4f;
        for (int k = 0; k < K; ++k) {
            float t0 = 2.0f * PI * k / K, t1 = 2.0f * PI * (k + 1) / K;
            glm::vec3 e0(cosf(t0) * RR, sinf(t0) * RR, 0.0f), e1(cosf(t1) * RR, sinf(t1) * RR, 0.0f);
            glm::vec3 f(0, 0, 0), bz(0, 0, -TH);
            tri(ring, lc + f, lc + e0, lc + e1, glm::vec3(0, 0, 1), 999.0f);
            tri(ring, lc + bz, lc + e1 + bz, lc + e0 + bz, glm::vec3(0, 0, -1), 999.0f);
            glm::vec3 rn = glm::normalize(glm::vec3(cosf((t0 + t1) * 0.5f), sinf((t0 + t1) * 0.5f), 0.0f));
            tri(ring, lc + e0, lc + e0 + bz, lc + e1 + bz, rn, 999.0f);
            tri(ring, lc + e0, lc + e1 + bz, lc + e1, rn, 999.0f);
        }
    }
    // 착륙장: 동쪽으로 내민 둥근 판 (반지름 13) + 받침 보
    glm::vec2 pc(c.x + 46.0f, c.y + 4.0f);
    std::vector<glm::vec2> disk;
    for (int i = 0; i < 32; ++i) disk.push_back(pc + 13.0f * glm::vec2(cosf(i * PI / 16.0f), sinf(i * PI / 16.0f)));
    prism(pad, disk, {}, SLAB_TOP - 1.5f, SLAB_TOP + 0.4f, 7.0f);
    prism(fin, rectP(c.x + 30.0f, pc.y - 3.0f, pc.x, pc.y + 3.0f), {}, SLAB_TOP - 6.0f, SLAB_TOP - 1.5f, 5.0f);
    hidden({ pc.x, SLAB_TOP - 0.55f, pc.y }, { 24.0f, 1.9f, 24.0f });
    // 유리 상층: 몸통 위에서 서쪽·북쪽으로 기울며 좁아지는 한 덩어리 (영화의 비스듬한 유리 왕관)
    glm::vec2 b0(c.x - 6.0f, c.y - 2.0f), b1(c.x - 16.0f, c.y - 5.0f);
    const float UP_TOP = 282.0f;
    loft(gl, octo(b0, 26.0f, 16.0f, 5.0f), SLAB_TOP, octo(b1, 13.0f, 9.0f, 3.0f), UP_TOP, 11.0f);
    prism(pad, octo(b1, 13.5f, 9.5f, 3.2f), {}, UP_TOP, UP_TOP + 1.0f, 2.0f);     // 지붕 판
    for (int k = 0; k < 4; ++k) {      // 충돌: 네 토막
        float t = (k + 0.5f) / 4.0f;
        glm::vec2 cc = glm::mix(b0, b1, t);
        float hx = glm::mix(26.0f, 13.0f, t), hz = glm::mix(16.0f, 9.0f, t), y0 = glm::mix(SLAB_TOP, UP_TOP, k / 4.0f);
        hidden({ cc.x, y0 + (UP_TOP - SLAB_TOP) / 8.0f, cc.y }, { hx * 2.0f, (UP_TOP - SLAB_TOP) / 4.0f, hz * 2.0f });
    }
    // 꼭대기 첨탑 + 아크 리액터 (빛기둥은 draw)
    prism(fin, octo(b1, 3.0f, 3.0f, 1.0f), {}, UP_TOP + 1.0f, CROWN_TOP, 5.0f);
    // 경사 유리 다리: 남쪽 면 중간(70m)에서 바깥으로 기울어 STARK 띠 아래까지 오르는 유리 판 (영화 항공샷의 비스듬한 유리 띠)
    loft(gl, rectP(c.x + 14.0f, c.y + 20.0f, c.x + 24.0f, c.y + 24.0f), 70.0f, rectP(c.x + 2.0f, c.y + 20.0f, c.x + 14.0f, c.y + 31.0f), SLAB_TOP - 5.0f, 20.0f);
}

// 소품 자리. 인도 후보 = 땅에 닿은 방 안 건물 벽에서 바깥으로 d 만큼 (6m 간격), 다른 건물 안이면 버린다
void placeProps(const std::vector<Foot>& foots, const std::vector<glm::vec4>& crossings) {
    struct Cand { glm::vec2 q, n; int kind; };
    auto cands = [&](float d) {
        std::vector<Cand> out;
        for (const Foot& f : foots) {
            if (f.kind < 0 || f.mh > 0.5f) continue;
            size_t n = f.p.size();
            for (size_t i = 0; i < n; ++i) {
                glm::vec2 a = f.p[i], b = f.p[(i + 1) % n], e = b - a;
                float L = glm::length(e);
                if (L < 8.0f) continue;
                glm::vec2 nn = glm::vec2(e.y, -e.x) / L;
                if (inside2(f.p, (a + b) * 0.5f + nn * 0.3f)) nn = -nn;
                for (float t = 3.0f; t < L - 3.0f; t += 6.0f) {
                    glm::vec2 q = a + e * (t / L) + nn * d;
                    if (fabsf(q.x) > HALF.x - 4.0f || fabsf(q.y) > HALF.z - 4.0f || inAnyFoot(foots, q, 1.0f) || inAnyFoot(foots, q + nn * 1.5f, 0.0f)) continue;
                    out.push_back({ q, nn, f.kind });
                }
            }
        }
        return out;
    };
    auto farFrom = [&](glm::vec2 q, int m, float gap) {
        for (const Prop& p : props)
            if (p.m == m && glm::distance(glm::vec2(p.p.x, p.p.z), q) < gap) return false;
        return true;
    };
    auto count = [&](int m) { int c = 0; for (const Prop& p : props) c += p.m == m; return c; };
    // 신호등: 횡단보도마다 가장 가까운 인도 모서리 (팔은 길 쪽)
    std::vector<Cand> c3 = cands(3.0f);
    for (const glm::vec4& z : crossings) {
        const Cand* best = nullptr;
        float bd = 16.0f;
        for (const Cand& c : c3) {
            float dd = glm::distance(c.q, glm::vec2(z.x, z.y));
            if (dd < bd) { bd = dd; best = &c; }
        }
        if (best && count(M_SIGNAL) < 16 && farFrom(best->q, M_SIGNAL, 12.0f))
            props.push_back({ M_SIGNAL, { best->q.x, 0.0f, best->q.y }, atan2f(best->n.y, -best->n.x) });
    }
    // 가로등 (모델 팔이 -x, 기둥이 +x 1.5m 쪽): 28m 간격, 팔을 길 쪽으로
    for (const Cand& c : c3)
        if (count(M_LAMP) < 30 && farFrom(c.q, M_LAMP, 28.0f) && farFrom(c.q, M_SIGNAL, 8.0f))
            props.push_back({ M_LAMP, { c.q.x, 0.0f, c.q.y }, atan2f(c.n.y, -c.n.x) });
    // 소화전: 벽에서 2.4m, 45m 간격 (뒤에서부터 골라 가로등과 겹치지 않게)
    std::vector<Cand> c2 = cands(2.4f);
    for (auto it = c2.rbegin(); it != c2.rend(); ++it)
        if (count(M_HYDRANT) < 12 && farFrom(it->q, M_HYDRANT, 45.0f) && farFrom(it->q, M_LAMP, 4.0f))
            props.push_back({ M_HYDRANT, { it->q.x, 0.0f, it->q.y }, atan2f(it->n.y, -it->n.x) });
    // 지하철 입구: 그랜드 센트럴 남쪽(42번가) 인도, 긴 축(z)을 벽과 나란히
    std::vector<Cand> c1 = cands(1.9f);
    for (const Cand& c : c1)
        if (c.kind == 1 && c.n.y > 0.7f && count(M_SUBWAY) < 4 && farFrom(c.q, M_SUBWAY, 22.0f))
            props.push_back({ M_SUBWAY, { c.q.x, 0.0f, c.q.y }, atan2f(-c.n.y, c.n.x) });
    // 지붕 물탱크: 20~90m 높이 방 안 건물 지붕 가운데 (그랜드 센트럴·크라이슬러 빼고), 10개
    for (const Foot& f : foots) {
        if (f.kind < 0 || f.kind == 1 || f.kind == 2 || f.h < 20.0f || f.h > 90.0f) continue;
        glm::vec2 cen(0.0f);
        for (auto& v : f.p) cen += v;
        cen /= (float)f.p.size();
        glm::vec2 sz = f.hi - f.lo;
        if (sz.x < 14.0f || sz.y < 14.0f || !inside2(f.p, cen) || !inside2(f.p, cen + glm::vec2(3, 3)) || !inside2(f.p, cen - glm::vec2(3, 3))) continue;
        bool covered = false;      // 더 높은 건물이 겹쳐 덮는 지붕이면 묻힌다
        for (const Foot& o : foots)
            if (o.h > f.h + 0.5f && cen.x > o.lo.x - 4.0f && cen.x < o.hi.x + 4.0f && cen.y > o.lo.y - 4.0f && cen.y < o.hi.y + 4.0f &&
                (inside2(o.p, cen) || inside2(o.p, cen + glm::vec2(3, 3)) || inside2(o.p, cen - glm::vec2(3, 3)))) { covered = true; break; }
        if (!covered && count(M_WATER) < 10 && farFrom(cen, M_WATER, 30.0f)) props.push_back({ M_WATER, { cen.x, f.h, cen.y }, f.h * 0.37f });
    }
    // 전투 흔적: 리바이어던 (42번가 파크 애비뉴 서쪽, 길 따라), 잔해 무더기, 전차
    props.push_back({ M_LEVI, { 40.0f, 0.0f, 87.0f }, PI * 0.5f + 0.12f });
    const glm::vec3 sites[] = { { -40, 0, 84 }, { 10, 0, 92 }, { 92, 0, 60 }, { 92, 0, -40 }, { -150, 0, 84 }, { 60, 0, 118 } };
    for (int i = 0; i < 6; ++i) props.push_back({ M_RUBBLE, sites[i], i * 1.1f });
    props.push_back({ M_CHARIOT, { -150, 0, 88 }, 0.6f });
    props.push_back({ M_CHARIOT, { 66, 0, 121 }, 2.2f });
    props.push_back({ M_CHARIOT, { 95, 0, -35 }, -0.9f });
    props.push_back({ M_CHARIOT, { -80, 45.8f, 30 }, 1.3f });     // 그랜드 센트럴 지붕
    // 그랜드 센트럴 남쪽 정면 꼭대기: 시계와 머큐리 (정면 가운데, 앞면 +z)
    props.push_back({ M_GLORY, { -63.0f, 45.8f, 71.5f }, 0.0f });
    // 차: 리바이어던 밑은 치우고, 잔해 곁 택시는 불탄 택시로, 바리케이드 두 곳 승용차는 순찰차로
    cars.erase(std::remove_if(cars.begin(), cars.end(), [](const Car& c) { return fabsf(c.p.x - 40.0f) < 23.0f && fabsf(c.p.z - 87.0f) < 12.0f; }), cars.end());
    // 삼각형 예산 (방 하나 30만): 멀쩡한 택시·승용차를 셋에 하나 뺀다
    for (size_t i = cars.size(); i-- > 0;)
        if (i % 3 == 2 && cars[i].kind < 2) cars.erase(cars.begin() + i);
    int wrecks = 0;
    for (Car& c : cars)
        for (glm::vec3 st : sites)
            if (c.kind == 0 && wrecks < 8 && glm::distance(c.p, st) < 30.0f) { c.kind = 3; ++wrecks; break; }
    for (glm::vec2 bar : { glm::vec2(-135.0f, 86.0f), glm::vec2(140.0f, 86.0f) }) {
        for (int k = 0; k < 3; ++k) {
            Car* best = nullptr;
            float bd = 40.0f;
            for (Car& c : cars)
                if (c.kind == 1 && glm::distance(glm::vec2(c.p.x, c.p.z), bar) < bd) { bd = glm::distance(glm::vec2(c.p.x, c.p.z), bar); best = &c; }
            if (best) { best->kind = 4; best->yaw += 0.7f; }
        }
    }
}

void build() {
    if (!loaded) {
        loaded = true;
        // 0..4: 방 안 건물 종류별, 5: 방 밖 배경 전부, 6: 길(땅), 7: 인도, 8..11: 스타크 타워, 12: 고가 상판
        const Material mats[NG] = { M({ 0.55f, 0.52f, 0.48f }, P_BLD), M({ 0.80f, 0.74f, 0.60f }, P_GCT), M({ 0.75f, 0.77f, 0.80f }, P_CHRY, 0.8f, 96.0f),
                                    M({ 0.30f, 0.38f, 0.44f }, P_GLASS, 0.8f, 128.0f), M({ 0.66f, 0.60f, 0.50f }, P_STONE),
                                    M({ 0.50f, 0.50f, 0.50f }, P_BLD), M({ 0.20f, 0.20f, 0.21f }, P_ROAD, 0.3f, 32.0f), M({ 0.50f, 0.49f, 0.47f }, P_WALK),
                                    M({ 0.24f, 0.20f, 0.16f }, P_FIN, 0.5f, 48.0f), M({ 0.45f, 0.58f, 0.66f }, P_SGLASS, 0.9f, 160.0f),
                                    M({ 0.75f, 0.92f, 1.0f }, P_RING, 0.3f, 32.0f), M({ 0.42f, 0.42f, 0.44f }, P_PAD, 0.4f, 48.0f),
                                    M({ 0.30f, 0.26f, 0.22f }, P_DECK, 0.3f, 32.0f), M({ 0.80f, 0.80f, 0.76f }, P_MARK, 0.3f, 32.0f),
                                    M({ 0.85f, 0.62f, 0.12f }, P_MARK, 0.3f, 32.0f), M({ 0.26f, 0.25f, 0.24f }, P_SMOKE, 0.0f, 1.0f), M({ 0.25f, 0.42f, 0.18f }, P_GREEN, 0.05f, 8.0f),
                                    M({ 0.55f, 0.52f, 0.48f }, P_TRIM), M({ 0.40f, 0.42f, 0.44f }, P_MFIN, 0.8f, 96.0f),
                                    M({ 0.24f, 0.29f, 0.27f }, P_STEEL, 0.35f, 40.0f) };
        for (int g = 0; g < NG; ++g) groups[g].mat = mats[g];
        std::ifstream f = openAsset("assets/rooms/18/city.txt");
        std::string line;
        int nb = 0;
        std::vector<Foot> foots;
        std::vector<glm::vec4> crossings;    // 횡단보도 가운데 xz + 방향 xz
        while (std::getline(f, line)) {
            std::istringstream q(line);
            std::string tag;
            q >> tag;
            if (tag == "B") {
                int kind, inroom, n;
                float h, mh, seed;
                q >> kind >> inroom >> h >> mh >> seed >> n;
                std::vector<glm::vec2> p(n);
                glm::vec2 cen(0.0f);
                for (auto& v : p) { q >> v.x >> v.y; cen += v; }
                cen /= (float)n;
                if (glm::length(cen) > 420.0f) continue;   // 먼 곳은 안개·하늘 스카이라인이 맡는다 (FAR_PLANE 360)
                std::string t;
                q >> t;
                std::vector<int> tris;
                for (int v; q >> v;) tris.push_back(v);
                int g = inroom ? std::min(kind, 4) : 5;
                if (kind == 2) g = 2;                      // 크라이슬러는 방 밖 부분도 같은 재질
                glm::vec2 blo = p[0], bhi = p[0];
                for (auto& v : p) { blo = glm::min(blo, v); bhi = glm::max(bhi, v); }
                bool wide = std::min(bhi.x - blo.x, bhi.y - blo.y) > 8.0f;   // 좁은 조각(고가 옆 기둥·차양 같은 것)은 들이면 뒤집힌다
                bool near = !inroom && kind == 0 && h > 20.0f && glm::length(cen) < 240.0f;   // 방 밖이어도 창 너머로 잘 보이는 옆 건물
                if (inroom && kind == 1) {
                    // 그랜드 센트럴: 아치 사이 쌍기둥(7~28m, 0.9m 돌출), 아치 위 큰 처마, 지붕 처마 (셰이더 15m 칸과 맞춤)
                    prism(groups[g].d, p, tris, mh, h, seed);
                    prism(groups[g].d, insetP(p, -1.1f), tris, 28.3f, 30.4f, seed, true, true);
                    prism(groups[g].d, insetP(p, -0.5f), tris, 26.8f, 28.3f, seed, false, true);
                    prism(groups[g].d, insetP(p, -0.7f), tris, h - 1.4f, h - 0.3f, seed, true, true);
                    prism(groups[g].d, insetP(p, -0.3f), tris, mh, 7.0f, seed, true, false);
                    for (size_t i = 0; i < p.size(); ++i) {
                        glm::vec2 a = p[i], b = p[(i + 1) % p.size()], e = b - a;
                        float L = glm::length(e);
                        if (L < 20.0f) continue;
                        glm::vec2 ed = e / L, nIn(-ed.y, ed.x);
                        if (!inside2(p, (a + b) * 0.5f + nIn * 0.3f)) nIn = -nIn;
                        glm::vec2 T(nIn.y, -nIn.x);
                        float ua = glm::dot(a, T), du = glm::dot(ed, T);
                        float u0 = std::min(ua, ua + du * L), u1 = std::max(ua, ua + du * L);
                        for (float k = std::ceil((u0 + 3.0f) / 15.0f); k * 15.0f < u1 - 3.0f; k += 1.0f)
                            for (float off : { -1.15f, 1.15f }) {
                                glm::vec2 q = a + ed * ((k * 15.0f + off - ua) / du);
                                glm::vec2 c0 = q - ed * 0.5f, c1 = q + ed * 0.5f, o = -nIn * 0.9f;
                                prism(groups[g].d, { c0 + o, c1 + o, c1 + nIn * 0.2f, c0 + nIn * 0.2f }, {}, 7.0f, 26.8f, seed, false);
                            }
                    }
                } else if (((inroom && (kind == 0 || kind == 3 || kind == 4) && h > 12.0f) || near) && wide) {
                    float t = styleT(seed);
                    int style = kind == 4 ? 0 : kind == 3 ? 2 : (t < 0.5f ? 0 : t < 0.72f ? 1 : 2);
                    reliefBuilding(groups[g].d, groups[17].d, groups[18].d, p, tris, mh, h, seed, style, near ? 2.0f : 1.0f);
                } else
                    prism(groups[g].d, p, tris, mh, h, seed);
                // 지붕: 둘레 난간 벽 (1.1m, 인도 재질) + 기계실·실외기 상자 1~3개 (판 재질). 방 안 보통 건물만
                if (inroom && kind != 1 && kind != 2 && h > 8.0f && h < 160.0f) {
                    for (int i = 0; i < n; ++i) {
                        glm::vec2 a = p[i], b = p[(i + 1) % n], e = b - a;
                        if (glm::length(e) < 1.0f) continue;
                        glm::vec2 in = glm::normalize(glm::vec2(-e.y, e.x));
                        if (!inside2(p, (a + b) * 0.5f + in * 0.3f)) in = -in;
                        prism(groups[7].d, { a, b, b + in * 0.7f, a + in * 0.7f }, {}, h, h + 1.1f, seed);   // 0.7 = 들인 몸통 지붕과 겹치게
                        if (h < 120.0f) prism(groups[7].d, { a - in * 0.7f, b - in * 0.7f, b, a }, {}, h - 1.5f, h - 0.4f, seed, true, true);   // 처마 돌림띠 (바깥으로 0.7m)
                    }
                    std::mt19937 rr((unsigned)(seed * 7919.0f) + 17u);
                    auto U = [&rr](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rr); };
                    glm::vec2 lo = p[0], hi = p[0];
                    for (auto& v : p) { lo = glm::min(lo, v); hi = glm::max(hi, v); }
                    int want = 1 + (int)(U(0.0f, 2.99f));
                    for (int t = 0, got = 0; t < 12 && got < want; ++t) {
                        glm::vec2 c(U(lo.x, hi.x), U(lo.y, hi.y));
                        float wx = U(1.5f, 4.5f), wz = U(1.5f, 4.0f), bh = U(1.8f, 4.5f);
                        std::vector<glm::vec2> q = rectP(c.x - wx, c.y - wz, c.x + wx, c.y + wz);
                        bool ok = glm::distance(c, cen) > 7.0f + std::max(wx, wz);   // 가운데는 물탱크 자리
                        for (auto& v : q) ok = ok && inside2(p, v + glm::normalize(v - c) * 1.0f);    // 모서리 1m 바깥까지 지붕 안
                        if (!ok) continue;
                        prism(groups[11].d, q, {}, h, h + bh, seed + t);
                        ++got;
                    }
                    // 지붕 정원 (다섯에 둘): 둘레 화단 생울타리 + 잔디 판 + 둥근 나무 (뭉치 2~3개가 겹친 수관)
                    if (U(0.0f, 1.0f) < 0.4f && h < 120.0f) {
                        for (int i = 0; i < n; ++i) {
                            glm::vec2 a = p[i], b = p[(i + 1) % n], e = b - a;
                            float L = glm::length(e);
                            if (L < 6.0f) continue;
                            glm::vec2 in = glm::normalize(glm::vec2(-e.y, e.x)), t = e / L;
                            if (!inside2(p, (a + b) * 0.5f + in * 0.3f)) in = -in;
                            glm::vec2 a2 = a + t * 1.5f + in * 0.4f, b2 = b - t * 1.5f + in * 0.4f;
                            prism(groups[16].d, { a2, b2, b2 + in * 1.1f, a2 + in * 1.1f }, {}, h, h + U(0.8f, 1.4f), seed + 50.0f + i);
                        }
                        for (int t = 0, got = 0; t < 30 && got < 9; ++t) {
                            glm::vec2 c(U(lo.x, hi.x), U(lo.y, hi.y));
                            float r = U(1.2f, 3.0f);
                            if (glm::distance(c, cen) < 6.0f + r || !inside2(p, c + glm::vec2(r + 1.5f, 0)) || !inside2(p, c - glm::vec2(r + 1.5f, 0)) ||
                                !inside2(p, c + glm::vec2(0, r + 1.5f)) || !inside2(p, c - glm::vec2(0, r + 1.5f))) continue;
                            if (got == 0) prism(groups[16].d, rectP(c.x - r * 2.0f, c.y - r * 1.5f, c.x + r * 2.0f, c.y + r * 1.5f), {}, h, h + 0.35f, seed);
                            float th = U(2.5f, 6.0f);
                            int k = 2 + (int)U(0.0f, 1.99f);
                            for (int j = 0; j < k; ++j) {     // 둥근 뭉치: 좁은 밑동 → 넓은 허리 → 좁은 꼭대기
                                glm::vec2 cc = c + glm::vec2(U(-0.6f, 0.6f), U(-0.6f, 0.6f)) * r;
                                float rr = r * U(0.6f, 0.9f), y0 = h + th * U(0.1f, 0.4f), hh = th * U(0.6f, 0.9f);
                                auto ring = [&](float s) { return octo(cc, rr * s, rr * s, rr * s * 0.4f); };
                                loft(groups[16].d, ring(0.35f), y0, ring(1.0f), y0 + hh * 0.45f, seed + t * 3 + j);
                                loft(groups[16].d, ring(1.0f), y0 + hh * 0.45f, ring(0.45f), y0 + hh, seed + t * 3 + j);
                            }
                            prism(groups[16].d, octo(c, 0.25f, 0.25f, 0.1f), {}, h, h + th * 0.5f, seed + 77.0f);   // 줄기
                            ++got;
                        }
                    }
                }
                if (glm::length(cen) < 300.0f) {
                    Foot ft{ p, p[0], p[0], h, mh, inroom ? kind : -1 };
                    for (auto& v : p) { ft.lo = glm::min(ft.lo, v); ft.hi = glm::max(ft.hi, v); }
                    foots.push_back(ft);
                }
                // 인도: 땅에 닿는 건물 둘레 3.5m (방 안과 가까운 배경만)
                if (mh < 0.5f && glm::length(cen) < 300.0f) {
                    std::vector<glm::vec2> w(n);
                    for (int i = 0; i < n; ++i) {
                        glm::vec2 a = p[(i + n - 1) % n], b = p[i], c2 = p[(i + 1) % n];
                        glm::vec2 d = glm::normalize(glm::normalize(b - a) + glm::normalize(c2 - b) + glm::vec2(1e-4f));
                        glm::vec2 nn(d.y, -d.x);
                        if (inside2(p, b + nn * 0.3f)) nn = -nn;
                        w[i] = b + nn * 3.5f;
                    }
                    prism(groups[7].d, w, tris, 0.0f, 0.15f + seed * 1e-5f, seed);
                }
                ++nb;
            } else if (tag == "C") {
                float x0, y0, z0, x1, y1, z1;
                q >> x0 >> y0 >> z0 >> x1 >> y1 >> z1;
                glm::vec3 lo(x0, y0, z0), hi(x1, y1, z1);
                hidden((lo + hi) * 0.5f, hi - lo);
            } else if (tag == "L") {
                glm::vec2 a, b;
                int col, dash;
                q >> a.x >> a.y >> b.x >> b.y >> col >> dash;
                std::vector<float>& d = groups[col ? 14 : 13].d;
                if (!dash) flatStrip(d, a, b, 0.12f, 0.03f);
                else {
                    float L = glm::length(b - a);
                    for (float t = 0.0f; t < L; t += 9.0f) flatStrip(d, a + (b - a) * (t / L), a + (b - a) * (std::min(t + 3.0f, L) / L), 0.12f, 0.03f);
                }
            } else if (tag == "Z") {
                // 횡단보도: 길 방향으로 3m 길이 띠를 폭 방향 1.2m 마다
                glm::vec2 c, dir;
                float w;
                q >> c.x >> c.y >> dir.x >> dir.y >> w;
                crossings.push_back({ c.x, c.y, dir.x, dir.y });
                glm::vec2 n(-dir.y, dir.x);
                for (float o = -w * 0.5f + 0.6f; o < w * 0.5f; o += 1.2f)
                    flatStrip(groups[13].d, c + n * o - dir * 1.5f, c + n * o + dir * 1.5f, 0.6f, 0.035f);
            } else if (tag == "V") {
                Car cv;
                q >> cv.kind >> cv.p.x >> cv.p.z >> cv.yaw;
                cv.p.y = 0.0f;
                cars.push_back(cv);
            } else if (tag == "R") {
                float ry, w;
                int n;
                q >> ry >> w >> n;
                std::vector<glm::vec2> p(n);
                for (auto& v : p) q >> v.x >> v.y;
                for (int i = 0; i + 1 < n; ++i) {
                    glm::vec2 a = p[i], b = p[i + 1], e = b - a;
                    if (glm::length(e) < 0.3f || glm::length(a) > 400.0f) continue;
                    glm::vec2 nn = glm::normalize(glm::vec2(e.y, -e.x)) * (w * 0.5f);
                    std::vector<glm::vec2> quad = { a + nn, b + nn, b - nn, a - nn };
                    prism(groups[12].d, quad, {}, ry - 0.9f, ry, 1.0f, true, true);
                    // 철골: 상판 밑 세로 거더 셋 (깊이 1.1m) + 12m 마다 양쪽 기둥 한 쌍과 가로보. 건물 안에 들어가는 기둥은 뺀다
                    glm::vec2 ed = e / glm::length(e), side = nn / (w * 0.5f);
                    for (float gk : { -0.8f, 0.0f, 0.8f }) {
                        glm::vec2 o = nn * gk;
                        prism(groups[19].d, { a + o - side * 0.25f, b + o - side * 0.25f, b + o + side * 0.25f, a + o + side * 0.25f }, {}, ry - 2.0f, ry - 0.9f, 3.0f, false, true);
                    }
                    float L = glm::length(e);
                    for (float t = std::ceil(glm::dot(a, ed) / 12.0f) * 12.0f - glm::dot(a, ed); t < L; t += 12.0f) {   // 전역 12m 격자라 구간이 바뀌어도 이어진다
                        glm::vec2 m = a + ed * t;
                        prism(groups[19].d, { m + nn - ed * 0.35f, m + nn + ed * 0.35f, m - nn + ed * 0.35f, m - nn - ed * 0.35f }, {}, ry - 2.3f, ry - 0.9f, 3.0f, false, true);   // 가로보
                        for (float sgn : { 0.85f, -0.85f }) {
                            glm::vec2 c = m + nn * sgn;
                            if (inAnyFoot(foots, c, 0.5f)) continue;
                            prism(groups[19].d, rectP(c.x - 0.4f, c.y - 0.4f, c.x + 0.4f, c.y + 0.4f), {}, 0.0f, ry - 2.3f, 4.0f, false);
                            if (fabsf(c.x) < HALF.x && fabsf(c.y) < HALF.z) hidden({ c.x, (ry - 2.3f) * 0.5f, c.y }, { 0.8f, ry - 2.3f, 0.8f });
                        }
                    }
                    for (float sgn : { 1.0f, -1.0f }) {     // 난간 (철제, 1.1m)
                        glm::vec2 o = nn * sgn * 0.97f;
                        std::vector<glm::vec2> rail = { a + o, b + o, b + o * 0.96f, a + o * 0.96f };
                        prism(groups[12].d, rail, {}, ry, ry + 1.1f, 2.0f);
                    }
                    // 충돌: 구간의 축 정렬 상자 (격자를 돌려 놓아 거의 축과 나란하다)
                    glm::vec2 lo = glm::min(glm::min(quad[0], quad[1]), glm::min(quad[2], quad[3]));
                    glm::vec2 hi = glm::max(glm::max(quad[0], quad[1]), glm::max(quad[2], quad[3]));
                    if (fabsf(lo.x) < HALF.x && fabsf(lo.y) < HALF.z)
                        hidden({ (lo.x + hi.x) * 0.5f, ry - 0.45f, (lo.y + hi.y) * 0.5f }, { hi.x - lo.x, 0.9f, hi.y - lo.y });
                }
            }
        }
        // 전투 잔해: 충돌 자리마다 돌린 콘크리트 덩어리 (길 위·건물 앞). 자리는 손으로 (42번가·파크 애비뉴·렉싱턴)
        {
            std::mt19937 rr(1818u);
            auto U = [&rr](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rr); };
            const glm::vec3 sites[] = { { -40, 0, 84 }, { 10, 0, 92 }, { 92, 0, 60 }, { 92, 0, -40 }, { -150, 0, 84 }, { 60, 0, 118 } };
            for (glm::vec3 c : sites)
                for (int i = 0; i < 10; ++i) {
                    float a = U(0, 2 * PI), r = U(0, 7) * U(0.3f, 1.0f), w = U(0.6f, 2.6f), dd = U(0.5f, 1.8f), h = U(0.3f, 1.6f), yaw = U(0, PI);
                    glm::vec2 cc(c.x + cosf(a) * r, c.z + sinf(a) * r), ax(cosf(yaw), sinf(yaw)), az(-ax.y, ax.x);
                    std::vector<glm::vec2> q = { cc - ax * w - az * dd, cc + ax * w - az * dd, cc + ax * w + az * dd, cc - ax * w + az * dd };
                    prism(groups[11].d, q, {}, 0.0f, h, U(0, 90));
                    if (w > 1.4f) hidden({ cc.x, h * 0.5f, cc.y }, { w * 1.4f, h, w * 1.4f });
                }
        }
        placeProps(foots, crossings);
        // 길 (땅 한 장, 방보다 넓게)
        prism(groups[6].d, rectP(-420.0f, -420.0f, 420.0f, 420.0f), {}, -0.5f, 0.0f, 0.0f);
        buildStark();
        size_t triCity = 0;
        for (auto& g : groups) {
            triCity += g.d.size() / 27;
            if (!g.d.empty()) g.mesh = uploadMesh(g.d);
            g.d.clear();
            g.d.shrink_to_fit();
        }
        int pc[M_N] = {};
        for (const Prop& pr : props) ++pc[pr.m];
        printf("[room18] buildings %d, boxes %d, city tris %zu, props", nb, (int)cityBoxes.size(), triCity);
        for (int i = 0; i < M_N; ++i) printf(" %s %d", PROP_NAMES[i], pc[i]);
        printf("\n");
    }
    roomOpen = true;
    roomHalfLocal = HALF;
    roomExtent = HALF.x;
    for (const Box& b : cityBoxes) localBoxes.push_back(b);
    // 바닥 (보이지 않는 충돌 판)
    Box floor{ glm::vec3(0.0f, -0.5f, 0.0f), glm::vec3(HALF.x * 2.0f + 2.0f, 1.0f, HALF.z * 2.0f + 2.0f),
               Material{ glm::vec3(0.3f), 0.0f, 1.0f, 0.0f, PAT_PLAIN }, true };
    floor.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    floor.hidden = true;
    localBoxes.push_back(floor);

    // 버려진 차 (Meshy 택시·승용차·버스, 방 22 에서 복사). 모델 긴 축을 길 방향으로
    preloadModels("assets/rooms/18/", { "taxi", "sedan", "bus", "taxi_wreck", "police_car", "leviathan_wreck", "chariot_wreck", "rubble_pile", "gc_glory",
                                        "water_tower", "street_lamp", "traffic_signal", "subway_entrance", "hydrant" });
    Model* carM[5] = { loadModel("assets/rooms/18/", "taxi"), loadModel("assets/rooms/18/", "sedan"), loadModel("assets/rooms/18/", "bus"),
                       loadModel("assets/rooms/18/", "taxi_wreck"), loadModel("assets/rooms/18/", "police_car") };
    const glm::vec3 TINT[5] = { { 1, 1, 1 }, { 0.25f, 0.25f, 0.28f }, { 0.7f, 0.15f, 0.12f }, { 0.2f, 0.3f, 0.6f }, { 0.55f, 0.55f, 0.6f } };
    int ci = 0;
    for (const Car& cv : cars) {
        Model* m = carM[cv.kind];
        if (!m) continue;
        glm::vec3 e = m->bmax - m->bmin, mc = (m->bmin + m->bmax) * 0.5f;
        float pre = e.x >= e.z ? PI * 0.5f : 0.0f;
        glm::mat4 L = glm::translate(glm::mat4(1.0f), cv.p + glm::vec3(0, 0.02f, 0)) * glm::rotate(glm::mat4(1.0f), cv.yaw + pre, glm::vec3(0, 1, 0)) *
                      glm::translate(glm::mat4(1.0f), -glm::vec3(mc.x, m->bmin.y, mc.z));
        addModel(m, L, modelMaterial(cv.kind == 1 ? TINT[ci++ % 5] : glm::vec3(1.0f)), true);
    }
    Model* pm[M_N];
    for (int i = 0; i < M_N; ++i) pm[i] = loadModel("assets/rooms/18/", PROP_NAMES[i]);
    for (const Prop& pr : props) {
        Model* m = pm[pr.m];
        if (!m) continue;
        glm::vec3 mc = (m->bmin + m->bmax) * 0.5f;
        glm::vec3 pivot(mc.x, m->bmin.y, mc.z);
        if (pr.m == M_LAMP) pivot.x = m->bmax.x - 0.37f;          // 기둥을 자리에 (팔은 -x)
        glm::mat4 L = glm::translate(glm::mat4(1.0f), pr.p + glm::vec3(0, 0.01f, 0)) * glm::rotate(glm::mat4(1.0f), pr.yaw, glm::vec3(0, 1, 0)) *
                      glm::translate(glm::mat4(1.0f), -pivot);
        bool small = pr.m == M_HYDRANT;
        addModel(m, L, modelMaterial(glm::vec3(1.0f)), !small);
    }
    // 빛: 아크 리액터, STARK 띠, 거리 불 (전투 흔적)
    bo::light(TOWER + glm::vec3(-16.0f, CROWN_TOP + 2.0f, -5.0f), glm::vec3(0.5f, 0.85f, 1.0f) * 3.0f, 60.0f);
    bo::light(TOWER + glm::vec3(0.0f, SLAB_TOP + 2.0f, 30.0f), glm::vec3(0.6f, 0.9f, 1.0f) * 2.0f, 45.0f);
    const glm::vec3 fires[] = { { -40, 2, 84 }, { 10, 2, 92 }, { 92, 2, 60 }, { 92, 2, -40 }, { 60, 2, 118 } };
    for (glm::vec3 p : fires) bo::light(p, glm::vec3(1.0f, 0.5f, 0.2f) * 2.0f, 22.0f);
}

void update(float) {}

// ---------------- 불·연기 입자 (FX) ----------------
// 불난 자리마다 카메라를 보는 사각 입자: 연기는 위로 오르며 커지고 바람(동쪽)에 기운다 (반투명, 먼 것부터),
// 불꽃은 바닥에서 짧게 날름거린다 (더하기 섞기 → 블룸). 모양·명암은 room_18.frag 의 P_SMOKE / P_FIRE
// 정점: 위치, "법선" 칸에 (사각 안 u, v, 나이 0~1), 색 칸 길이에 씨앗 (건물 메쉬와 같은 규칙)
const glm::vec2 FX_SRC[] = { { -40, 84 }, { 10, 92 }, { 92, 60 }, { 92, -40 }, { 60, 118 }, { -150, 84 }, { 150, -120 }, { -110, -140 }, { 40, 87 } };
const int FX_N = 9, SMOKE_PER = 56, FIRE_PER = 18;
struct Puff { glm::vec3 p; float r, age, seed, d2; };
float fxHash(float x) { float v = sinf(x * 12.9898f) * 43758.5453f; return v - floorf(v); }

void drawFx(const glm::mat4& W) {
    static Mesh smokeM, fireM;
    const size_t SMOKE_V = (size_t)FX_N * SMOKE_PER * 6, FIRE_V = (size_t)FX_N * FIRE_PER * 6;
    if (!smokeM.vao) {
        smokeM = uploadMesh(std::vector<float>(SMOKE_V * 9, 0.0f));
        fireM = uploadMesh(std::vector<float>(FIRE_V * 9, 0.0f));
    }
    glm::mat4 Wi = glm::inverse(W);
    glm::vec3 eye = glm::vec3(Wi * glm::vec4(eyePosition(), 1.0f));
    glm::vec3 fwd = glm::normalize(glm::vec3(Wi * glm::vec4(forwardDir(), 0.0f)));
    glm::vec3 right = glm::cross(fwd, glm::vec3(0, 1, 0));
    right = glm::length(right) < 1e-3f ? glm::vec3(1, 0, 0) : glm::normalize(right);
    glm::vec3 up = glm::cross(right, fwd);
    float t = globalTime;
    std::vector<Puff> smoke, fire;
    for (int i = 0; i < FX_N; ++i) {
        float top = 110.0f + 30.0f * (i % 3), rate = 0.018f * (0.8f + 0.4f * fxHash(i + 0.5f));
        for (int k = 0; k < SMOKE_PER; ++k) {
            float sd = (float)(i * 100 + k);
            float a = fmodf(t * rate + (k + fxHash(sd) * 0.7f) / SMOKE_PER + i * 0.37f, 1.0f);
            float y = a * top;
            float spread = (2.0f + y * 0.1f) * 0.7f, ang = fxHash(sd + 3.1f) * 6.2832f + t * 0.05f;
            glm::vec3 p(FX_SRC[i].x + y * 0.22f + cosf(ang) * spread * fxHash(sd + 7.7f),
                        2.0f + y, FX_SRC[i].y + y * 0.08f + sinf(ang) * spread * fxHash(sd + 7.7f));
            smoke.push_back({ p, 2.5f + y * 0.16f + fxHash(sd + 1.3f) * 2.0f, a, sd, glm::dot(p - eye, p - eye) });
        }
        for (int k = 0; k < FIRE_PER; ++k) {
            float sd = (float)(i * 100 + k + 50);
            float a = fmodf(t * (0.55f + 0.3f * fxHash(sd)) + (float)k / FIRE_PER, 1.0f);
            float ang = fxHash(sd + 2.2f) * 6.2832f, rr = 2.2f * fxHash(sd + 4.4f);
            glm::vec3 p(FX_SRC[i].x + cosf(ang) * rr, 1.6f + a * 6.0f, FX_SRC[i].y + sinf(ang) * rr);   // 땅에 잘리지 않게 반지름만큼 띄운다
            fire.push_back({ p, (1.2f + 0.9f * fxHash(sd + 6.6f)) * (1.0f - 0.55f * a), a, sd, 0.0f });
        }
    }
    std::sort(smoke.begin(), smoke.end(), [](const Puff& x, const Puff& y) { return x.d2 > y.d2; });   // 먼 것부터
    auto fill = [&](const std::vector<Puff>& ps, Mesh& m) {
        std::vector<float> d;
        d.reserve(ps.size() * 54);
        for (const Puff& q : ps) {
            const glm::vec2 c[6] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, -1 }, { 1, 1 }, { -1, 1 } };
            for (const glm::vec2& uv : c) {
                glm::vec3 v = q.p + (right * uv.x + up * uv.y) * q.r;
                d.insert(d.end(), { v.x, v.y, v.z, uv.x, uv.y, q.age, 1.0f + q.seed * 0.01f, 0.0f, 0.0f });
            }
        }
        glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, d.size() * sizeof(float), d.data());
        m.count = (GLsizei)(d.size() / 9);
    };
    fill(smoke, smokeM);
    fill(fire, fireM);
    GLboolean blend = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);    // 법선·깊이 버퍼는 그대로 (AO·외곽선이 입자를 벽으로 보지 않게)
    glBlendFunc(GL_ONE, GL_ONE);
    drawMesh(fireM, W, M({ 1.0f, 0.5f, 0.15f }, P_FIRE));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawMesh(smokeM, W, M({ 0.3f, 0.29f, 0.28f }, P_SMOKE));
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    if (!blend) glDisable(GL_BLEND);
}

void draw() {
    glm::mat4 W = roomToWorld();
    if (!shadowPass) {
        GLint cur = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
        glm::vec3 up = glm::normalize(glm::vec3(W * glm::vec4(0, 1, 0, 0)));
        glm::vec3 pw = glm::vec3(W * glm::vec4(PORTAL_SKY, 1.0f));
        glUniform3f(U((GLuint)cur, "roomUp"), up.x, up.y, up.z);
        glUniform3f(U((GLuint)cur, "portalPos"), pw.x, pw.y, pw.z);
        glUniform1f(U((GLuint)cur, "roomTime"), globalTime);
        // 하늘 돔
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
        GLboolean cull = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_CULL_FACE);
        drawMesh(sphere, glm::translate(glm::mat4(1.0f), eyePosition()) * glm::scale(glm::mat4(1.0f), glm::vec3(330.0f)),
                 Material{ glm::vec3(1.0f), 0.0f, 1.0f, 0.0f, P_SKY, -1, globalTime });
        if (cull) glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
    }
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_CULL_FACE);     // 삼각형은 법선 쪽이 앞면 (tri). 붙은 건물의 맞닿은 벽이 서로 비치지 않게
    for (int g = 0; g < NG; ++g)
        if (groups[g].mesh.vao && !(shadowPass && (g == 5 || g == 6 || g == 15))) {
            if (g == 15) glDisable(GL_CULL_FACE);   // 연기는 안에서도 보이게
            drawMesh(groups[g].mesh, W, groups[g].mat);
            if (g == 15) glEnable(GL_CULL_FACE);
        }
    if (!shadowPass) {
        // 빛기둥: 아크 리액터 → 하늘 포털 (가는 상자, 발광)
        glm::vec3 top = TOWER + glm::vec3(-16.0f, CROWN_TOP, -5.0f);
        float L = 330.0f;
        drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), top + glm::vec3(0, L * 0.5f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(2.2f, L, 2.2f)),
                 Material{ glm::vec3(0.75f, 0.93f, 1.0f), 0.0f, 1.0f, 4.0f, PAT_PLAIN });
        drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), top + glm::vec3(0, 1.5f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(5.0f, 3.0f, 5.0f)),
                 Material{ glm::vec3(0.45f, 0.9f, 1.0f), 0.0f, 1.0f, 5.0f, PAT_PLAIN });
        // 치타우리 전차 떼: 가까운 12대는 Meshy 모델로 타워 둘레를 돌고, 먼 40대는 포털 쪽 검은 점 (상자)
        static Model* ch = nullptr;
        if (!ch) ch = loadModel("assets/rooms/18/", "chariot_wreck");
        for (int i = 0; i < 52; ++i) {
            float h1 = fmodf(i * 0.618f, 1.0f), h2 = fmodf(i * 0.377f + 0.21f, 1.0f);
            bool nearOne = i < 12;
            float r = nearOne ? 60.0f + 110.0f * h1 : 120.0f + 260.0f * h1;
            float y = nearOne ? 90.0f + 170.0f * h2 : 260.0f + 420.0f * h2;
            float sp = (nearOne ? 0.10f : 0.04f) * (i % 2 ? 1.0f : -1.0f) * (0.7f + 0.6f * h2);
            float a = globalTime * sp + i * 2.4f;
            glm::vec3 c(TOWER.x + cosf(a) * r, y + 8.0f * sinf(globalTime * 0.7f + i), TOWER.z + sinf(a) * r);
            glm::vec2 tg = glm::vec2(-sinf(a), cosf(a)) * (sp > 0.0f ? 1.0f : -1.0f);
            float yaw = atan2f(-tg.y, tg.x);
            glm::mat4 P = W * glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                          glm::rotate(glm::mat4(1.0f), 0.35f * (sp > 0.0f ? 1.0f : -1.0f), glm::vec3(1, 0, 0));
            if (nearOne && ch) {
                glm::vec3 mc = (ch->bmin + ch->bmax) * 0.5f;
                drawModel(ch, P * glm::translate(glm::mat4(1.0f), -mc), modelMaterial(glm::vec3(0.7f)));
                drawMesh(cubeMesh, P * glm::translate(glm::mat4(1.0f), glm::vec3(-2.8f, 0, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.6f, 0.5f, 1.2f)),
                         Material{ glm::vec3(0.5f, 0.8f, 1.0f), 0.0f, 1.0f, 4.0f, PAT_PLAIN });      // 엔진 빛
            } else {
                drawMesh(cubeMesh, P * glm::scale(glm::mat4(1.0f), glm::vec3(5.0f, 1.2f, 2.2f)), Material{ glm::vec3(0.12f, 0.12f, 0.14f), 0.1f, 8.0f, 0.0f, PAT_PLAIN });
            }
        }
    }
    if (!shadowPass) drawFx(W);
    if (!cull) glDisable(GL_CULL_FACE);
}

}  // namespace r18

REGISTER_ROOM(RoomDef{ 18, "STARK TOWER", "rooms/room_18.frag", r18::build, r18::update, r18::draw, STYLE_OW, r18::PORTALS, "rooms/room_18_post.glsl" });

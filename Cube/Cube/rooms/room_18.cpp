// 18번 칸: 마블 스타크 타워 (프로토타입). 맨해튼 미드타운 그랜드 센트럴 일대를 실제 크기 1:1 로 (OpenStreetMap 건물 외곽선·높이).
//   방은 직사각형 356 x 316m, 높이 하늘 (방 24 처럼 roomHalfLocal). 격자를 방 축에 맞춰 29도 돌렸다: 방 x = 동쪽, 방 z = 남쪽(다운타운).
//   건물: tools/stark_export.py → assets/rooms/18/city.txt (건물 4천여 채: 방 안 300 채는 충돌, 그 밖은 배경). 크라이슬러는 OSM 부분 높이 그대로(319m).
//   메트라이프 자리(200 Park Ave)에 영화의 스타크 타워를 손으로 세운다: 메트라이프식 팔각 몸통(세로 핀) → 꼭대기 둘레 STARK 빛 글자 띠,
//   동쪽으로 내민 둥근 착륙장, 위로 좁아지는 유리 상층, 꼭대기 아크 리액터 → 하늘의 치타우리 포털까지 빛기둥.
//   하늘·포털·창·글자는 room_18.frag. 참고 사진: assets/rooms/18/raw/refs (README.md)
#include "blockout.h"
#include <fstream>
#include <sstream>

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
       P_ROAD = 18, P_WALK = 19, P_DECK = 20, P_MARK = 21 };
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

struct Group { std::vector<float> d; Mesh mesh; Material mat; };
const int NG = 15;      // 13 흰 차선·횡단보도, 14 노란 중앙선
Group groups[NG];
bool loaded = false;
struct Car { int kind; glm::vec3 p; float yaw; };
std::vector<Car> cars;           // 버려진 차 (city.txt V 줄)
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

void build() {
    if (!loaded) {
        loaded = true;
        // 0..4: 방 안 건물 종류별, 5: 방 밖 배경 전부, 6: 길(땅), 7: 인도, 8..11: 스타크 타워, 12: 고가 상판
        const Material mats[NG] = { M({ 0.55f, 0.52f, 0.48f }, P_BLD), M({ 0.80f, 0.74f, 0.60f }, P_GCT), M({ 0.75f, 0.77f, 0.80f }, P_CHRY, 0.8f, 96.0f),
                                    M({ 0.30f, 0.38f, 0.44f }, P_GLASS, 0.8f, 128.0f), M({ 0.66f, 0.60f, 0.50f }, P_STONE),
                                    M({ 0.50f, 0.50f, 0.50f }, P_BLD), M({ 0.20f, 0.20f, 0.21f }, P_ROAD, 0.3f, 32.0f), M({ 0.50f, 0.49f, 0.47f }, P_WALK),
                                    M({ 0.24f, 0.20f, 0.16f }, P_FIN, 0.5f, 48.0f), M({ 0.45f, 0.58f, 0.66f }, P_SGLASS, 0.9f, 160.0f),
                                    M({ 0.75f, 0.92f, 1.0f }, P_RING, 0.3f, 32.0f, 1.0f), M({ 0.42f, 0.42f, 0.44f }, P_PAD, 0.4f, 48.0f),
                                    M({ 0.30f, 0.26f, 0.22f }, P_DECK, 0.3f, 32.0f), M({ 0.80f, 0.80f, 0.76f }, P_MARK, 0.3f, 32.0f),
                                    M({ 0.85f, 0.62f, 0.12f }, P_MARK, 0.3f, 32.0f) };
        for (int g = 0; g < NG; ++g) groups[g].mat = mats[g];
        std::ifstream f = openAsset("assets/rooms/18/city.txt");
        std::string line;
        int nb = 0;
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
                prism(groups[g].d, p, tris, mh, h, seed);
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
                for (int i = 0; i < 22; ++i) {
                    float a = U(0, 2 * PI), r = U(0, 7) * U(0.3f, 1.0f), w = U(0.6f, 2.6f), dd = U(0.5f, 1.8f), h = U(0.3f, 1.6f), yaw = U(0, PI);
                    glm::vec2 cc(c.x + cosf(a) * r, c.z + sinf(a) * r), ax(cosf(yaw), sinf(yaw)), az(-ax.y, ax.x);
                    std::vector<glm::vec2> q = { cc - ax * w - az * dd, cc + ax * w - az * dd, cc + ax * w + az * dd, cc - ax * w + az * dd };
                    prism(groups[11].d, q, {}, 0.0f, h, U(0, 90));
                    if (w > 1.4f) hidden({ cc.x, h * 0.5f, cc.y }, { w * 1.4f, h, w * 1.4f });
                }
        }
        // 길 (땅 한 장, 방보다 넓게)
        prism(groups[6].d, rectP(-420.0f, -420.0f, 420.0f, 420.0f), {}, -0.5f, 0.0f, 0.0f);
        buildStark();
        for (auto& g : groups) {
            if (!g.d.empty()) g.mesh = uploadMesh(g.d);
            g.d.clear();
            g.d.shrink_to_fit();
        }
        printf("[room18] buildings %d, boxes %d\n", nb, (int)cityBoxes.size());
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
    preloadModels("assets/rooms/18/", { "taxi", "sedan", "bus" });
    Model* carM[3] = { loadModel("assets/rooms/18/", "taxi"), loadModel("assets/rooms/18/", "sedan"), loadModel("assets/rooms/18/", "bus") };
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
    // 빛: 아크 리액터, STARK 띠, 거리 불 (전투 흔적)
    bo::light(TOWER + glm::vec3(-16.0f, CROWN_TOP + 2.0f, -5.0f), glm::vec3(0.5f, 0.85f, 1.0f) * 3.0f, 60.0f);
    bo::light(TOWER + glm::vec3(0.0f, SLAB_TOP + 2.0f, 30.0f), glm::vec3(0.6f, 0.9f, 1.0f) * 2.0f, 45.0f);
    const glm::vec3 fires[] = { { -40, 2, 84 }, { 10, 2, 92 }, { 92, 2, 60 }, { 92, 2, -40 }, { 60, 2, 118 } };
    for (glm::vec3 p : fires) bo::light(p, glm::vec3(1.0f, 0.5f, 0.2f) * 2.0f, 22.0f);
}

void update(float) {}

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
        if (groups[g].mesh.vao && !(shadowPass && (g == 5 || g == 6))) drawMesh(groups[g].mesh, W, groups[g].mat);
    if (!shadowPass) {
        // 빛기둥: 아크 리액터 → 하늘 포털 (가는 상자, 발광)
        glm::vec3 top = TOWER + glm::vec3(-16.0f, CROWN_TOP, -5.0f);
        float L = 330.0f;
        drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), top + glm::vec3(0, L * 0.5f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(2.2f, L, 2.2f)),
                 Material{ glm::vec3(0.75f, 0.93f, 1.0f), 0.0f, 1.0f, 4.0f, PAT_PLAIN });
        drawMesh(cubeMesh, W * glm::translate(glm::mat4(1.0f), top + glm::vec3(0, 1.5f, 0)) * glm::scale(glm::mat4(1.0f), glm::vec3(5.0f, 3.0f, 5.0f)),
                 Material{ glm::vec3(0.45f, 0.9f, 1.0f), 0.0f, 1.0f, 5.0f, PAT_PLAIN });
    }
    if (!cull) glDisable(GL_CULL_FACE);
}

}  // namespace r18

REGISTER_ROOM(RoomDef{ 18, "STARK TOWER", "rooms/room_18.frag", r18::build, r18::update, r18::draw, STYLE_OW, r18::PORTALS });

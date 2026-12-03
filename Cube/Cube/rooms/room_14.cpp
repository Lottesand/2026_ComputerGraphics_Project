// 14번 칸: 오징어 게임 "그 계단". 분홍·민트·청록·노랑 파스텔 벽으로 나뉜 방 5x5 (한 방 약 36m) 계단 미로 (디오라마 컨셉).
// 컨셉·지도: assets/rooms/14/raw/refs/README.md (make_map_top.py 와 같은 규칙, 무작위 자리는 다름)
// - 방 바닥 높이: 가운데 안뜰 0m, 둘레 6/12m, 바깥 12~24m (한 단 6m). 가운데 말고는 방마다 반쪽이 한 단 더 높고, 칸막이 가운데로 오르는 계단.
// - 방 사이 벽(높은 쪽 바닥 + 9m)에 문 1~2개: 양쪽 높이가 같으면 문턱, 6m 차이면 낮은 쪽에서 문으로 오르는 계단, 그 이상이면
//   낮은 쪽 벽 앞에 층계참(중2층) + 벽 따라 계단 + 층계참에서 문으로 계단. 자리가 겹치면 문을 막는다.
// - 방마다 네모 덩어리 셋 + 위로 오르는 짧은 계단, 문 옆 벽등. 서·북은 높은 바깥 벽 (북벽에 네모 구멍), 동·남은 난간.
// - 계단 한 칸 0.5m 이하 (STEP_H 0.6). 바닥 가운데 16m 는 비움 (bo::inSpawnHole).
#include "blockout.h"

namespace r14 {

const int G = 5;
const float H = bo::H, S = 2.0f * bo::H / G, T = 2.6f, STEP = 6.0f;
static int L[G][G], col[G][G];
static std::vector<glm::vec4> occ;   // 계단·덩어리 자리 (x0, z0, x1, z1)

static float rx(int i) { return -H + i * S; }
static float rz(int j) { return -H + j * S; }
static bool split(int i, int j) { return !(i == 2 && j == 2); }
static bool splitX(int i, int j) { return (i + j) % 2 == 1; }      // 동서로 나눔 (동쪽 반이 높다), 아니면 남북 (북쪽 반이 높다)
static float cutAt(int i, int j) { return splitX(i, j) ? rx(i) + S * 0.55f : rz(j) + S * 0.55f; }
// (x, z) 가 들어 있는 방 (i, j) 의 바닥 높이
static float floorH(int i, int j, float x, float z) {
    float h = L[i][j] * STEP;
    if (split(i, j) && (splitX(i, j) ? x > cutAt(i, j) : z > cutAt(i, j))) h += STEP;
    return h;
}
static bool isFree(glm::vec4 r) {
    for (const auto& o : occ)
        if (r.x < o.z && r.z > o.x && r.y < o.w && r.w > o.y) return false;
    return true;
}
static glm::vec4 rectOf(glm::vec3 a, glm::vec3 b, float pad = 0.4f) {
    return { std::min(a.x, b.x) - pad, std::min(a.z, b.z) - pad, std::max(a.x, b.x) + pad, std::max(a.z, b.z) + pad };
}
// 계단 한 갈래: from(바닥 높이 포함)에서 dir 로 length 만큼 가며 rise 오름. 한 칸 0.5m 이하
static void flight(glm::vec3 from, glm::vec3 dir, float length, float width, float rise, const Material& m) {
    int n = std::max(1, (int)ceilf(rise / 0.5f - 0.001f));
    bo::stairs(from, dir, n, rise / n, length / n, width, m);
}
// 계단 발자국 (from 에서 dir 로 length, 폭 width)
static glm::vec4 flightRect(glm::vec3 from, glm::vec3 dir, float length, float width) {
    glm::vec3 side = glm::abs(glm::vec3(dir.z, 0, dir.x)) * (width * 0.5f);
    return rectOf(from - side, from + dir * length + side);
}

static void build() {
    bo::shell({ 0.92f, 0.42f, 0.58f }, { 0.95f, 0.66f, 0.75f });
    occ.clear();
    std::mt19937 rng(1414u);
    auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };

    const glm::vec3 PALC[4] = { { 0.92f, 0.42f, 0.58f }, { 0.45f, 0.78f, 0.58f }, { 0.16f, 0.46f, 0.62f }, { 0.95f, 0.76f, 0.28f } };
    const glm::vec3 FLOC[4] = { { 0.95f, 0.66f, 0.75f }, { 0.68f, 0.88f, 0.75f }, { 0.48f, 0.70f, 0.82f }, { 0.97f, 0.85f, 0.52f } };
    Material wallM[4], floorM[4];
    for (int k = 0; k < 4; ++k) {
        wallM[k] = bo::mat(PALC[k], -1, 6.0f, 0.08f, 8.0f);
        floorM[k] = bo::mat(FLOC[k], -1, 6.0f, 0.05f, 8.0f);
    }
    const Material lamp = bo::glow({ 1.0f, 0.86f, 0.62f }, 3.0f);
    const Material dark = bo::mat({ 0.08f, 0.08f, 0.10f }, -1);

    for (int i = 0; i < G; ++i)
        for (int j = 0; j < G; ++j) {
            int r = std::max(std::abs(i - 2), std::abs(j - 2));
            L[i][j] = r == 0 ? 0 : (r == 1 ? 1 + (i + 2 * j) % 2 : 2 + (3 * i + j) % 3);
            col[i][j] = (i + 2 * j) % 4;
        }

    // ---- 방 바닥 + 반쪽 높은 단 + 칸막이(가운데 비움) + 칸막이로 오르는 계단 ----
    for (int i = 0; i < G; ++i)
        for (int j = 0; j < G; ++j) {
            float x0 = rx(i), z0 = rz(j), x1 = x0 + S, z1 = z0 + S, y = L[i][j] * STEP;
            if (y > 0.0f) bo::span({ x0, 0, z0 }, { x1, y, z1 }, floorM[col[i][j]]);
            if (!split(i, j)) continue;
            const Material& hiM = floorM[(col[i][j] + 1) % 4];
            const Material& partM = wallM[(col[i][j] + 2) % 4];
            float c = cutAt(i, j);
            const float rail = STEP + 1.1f;
            if (splitX(i, j)) {
                bo::span({ c, y, z0 }, { x1, y + STEP, z1 }, hiM);
                bo::span({ c - 1.2f, y, z0 + 1.5f }, { c + 1.2f, y + rail, z0 + S * 0.35f }, partM);
                bo::span({ c - 1.2f, y, z0 + S * 0.65f }, { c + 1.2f, y + rail, z1 - 1.5f }, partM);
                glm::vec3 from{ c - 1.2f - 13.0f, y, z0 + S * 0.5f };
                flight(from, { 1, 0, 0 }, 13.0f, 4.0f, STEP, wallM[(col[i][j] + 3) % 4]);
                occ.push_back(flightRect(from, { 1, 0, 0 }, 13.0f, 4.0f));
                occ.push_back({ c - 3.0f, z0, c + 3.0f, z1 });
            } else {
                bo::span({ x0, y, c }, { x1, y + STEP, z1 }, hiM);
                bo::span({ x0 + 1.5f, y, c - 1.2f }, { x0 + S * 0.35f, y + rail, c + 1.2f }, partM);
                bo::span({ x0 + S * 0.65f, y, c - 1.2f }, { x1 - 1.5f, y + rail, c + 1.2f }, partM);
                glm::vec3 from{ x0 + S * 0.5f, y, c - 1.2f - 13.0f };
                flight(from, { 0, 0, 1 }, 13.0f, 4.0f, STEP, wallM[(col[i][j] + 3) % 4]);
                occ.push_back(flightRect(from, { 0, 0, 1 }, 13.0f, 4.0f));
                occ.push_back({ x0, c - 3.0f, x1, c + 3.0f });
            }
        }

    // ---- 방 사이 벽과 문 ----
    int nLights = 0;
    for (int i = 0; i < G; ++i)
        for (int j = 0; j < G; ++j)
            for (int ax = 0; ax < 2; ++ax) {
                int a = i + (ax == 0), b = j + (ax == 1);
                if (a >= G || b >= G) continue;
                bool alongZ = ax == 0;   // 동서 이웃이면 벽이 z 를 따라 선다
                float wc = alongZ ? rx(a) : rz(b);                     // 벽 가운데 선
                float s0 = alongZ ? rz(j) : rx(i);                     // 벽이 덮는 구간 시작
                glm::vec3 nrm = alongZ ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);   // (i,j) → (a,b)
                glm::vec3 lat = alongZ ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
                float top = std::max(L[i][j], L[a][b]) * STEP + STEP + 3.0f;
                const Material& wm = wallM[col[L[a][b] >= L[i][j] ? a : i][L[a][b] >= L[i][j] ? b : j]];
                std::vector<float> doors;
                for (int k = 0; k < 2; ++k) {
                    if (k == 1 && U(0, 1) > 0.6f) continue;
                    float off = s0 + S * (k == 0 ? 0.3f : 0.7f);
                    glm::vec3 p = nrm * wc + lat * off;
                    glm::vec3 pa = p - nrm * 2.0f, pb = p + nrm * 2.0f;
                    float ha = floorH(i, j, pa.x, pa.z), hb = floorH(a, b, pb.x, pb.z);
                    float lo = std::min(ha, hb), hi = std::max(ha, hb);
                    glm::vec3 up = hb > ha ? nrm : -nrm;               // 낮은 쪽 → 높은 쪽
                    glm::vec3 face = p - up * (T * 0.5f);              // 낮은 쪽 벽면
                    bool ok = false;
                    if (hi - lo < 0.1f) ok = true;
                    else if (hi - lo < STEP + 0.1f) {
                        // 가운데 안뜰 쪽은 짧게 (바닥 가운데 비움 자리를 피함)
                        float len = (std::abs(face.x) < 20.0f && std::abs(face.z) < 20.0f) ? 8.0f : 13.0f;
                        glm::vec3 from = face - up * len;
                        from.y = lo;
                        glm::vec4 r = flightRect(from, up, len, 4.2f);
                        if (isFree(r)) {
                            flight(from, up, len, 4.2f, STEP, wallM[(col[i][j] + 1) % 4]);
                            occ.push_back(r);
                            ok = true;
                        }
                    } else if (hi - lo < 2.0f * STEP + 0.1f) {
                        // 층계참: 벽 앞 깊이 11m, 폭 10m, 높이 lo + 6. 층계참 옆으로 벽 따라 오르는 계단, 층계참에서 문으로 계단
                        glm::vec3 c = face - up * 5.5f;
                        glm::vec4 deck = rectOf(c - up * 5.5f - lat * 5.0f, c + up * 5.5f + lat * 5.0f);
                        float sg = off < s0 + S * 0.5f ? 1.0f : -1.0f;      // 방 안쪽으로
                        glm::vec3 sDir = lat * -sg;                         // 층계참 옆에서 시작해 층계참 쪽으로 오른다
                        glm::vec3 sFrom = face - up * 8.0f + lat * (sg * 18.0f);
                        sFrom.y = lo;
                        glm::vec4 sr = flightRect(sFrom, sDir, 13.0f, 3.4f);
                        if (isFree(deck) && isFree(sr)) {
                            const Material& dm = wallM[(col[i][j] + 2) % 4];
                            bo::span({ deck.x + 0.4f, lo, deck.y + 0.4f }, { deck.z - 0.4f, lo + STEP, deck.w - 0.4f }, dm);
                            flight(sFrom, sDir, 13.0f, 3.4f, STEP, wallM[(col[i][j] + 3) % 4]);
                            glm::vec3 dFrom = face - up * 10.0f;
                            dFrom.y = lo + STEP;
                            flight(dFrom, up, 10.0f, 3.4f, STEP, wallM[(col[i][j] + 1) % 4]);
                            occ.push_back(deck);
                            occ.push_back(sr);
                            ok = true;
                        }
                    }
                    if (!ok) continue;
                    doors.push_back(off);
                    // 문턱 (벽 두께만큼, 높은 쪽 높이) + 문 위 상인방 + 문 옆 벽등
                    if (hi > 0.0f) bo::span(p - nrm * (T * 0.5f + 0.1f) - lat * 2.0f + glm::vec3(0, hi - 0.6f, 0),
                                            p + nrm * (T * 0.5f + 0.1f) + lat * 2.0f + glm::vec3(0, hi, 0), wm);
                    bo::span(p - nrm * (T * 0.5f) - lat * 2.0f + glm::vec3(0, hi + 4.5f, 0), p + nrm * (T * 0.5f) + lat * 2.0f + glm::vec3(0, top, 0), wm);
                    for (float sgn : { -1.0f, 1.0f }) {
                        glm::vec3 lp = p - up * (T * 0.5f + 0.15f) + lat * (sgn * 2.8f) + glm::vec3(0, lo + 3.2f, 0);
                        bo::box(lp, glm::abs(up) * 0.3f + glm::abs(lat) * 0.5f + glm::vec3(0, 0.6f, 0), lamp, false);
                    }
                    if (nLights < 30 && U(0, 1) < 0.55f) {
                        bo::light(p - up * 3.0f + glm::vec3(0, lo + 3.5f, 0), glm::vec3(1.0f, 0.8f, 0.6f) * 1.4f, 14.0f);
                        ++nLights;
                    }
                }
                // 벽 몸통: 문 자리(폭 4m)를 비우고 나머지
                std::sort(doors.begin(), doors.end());
                float prev = s0;
                doors.push_back(s0 + S + 2.0f);
                for (float d : doors) {
                    float e = std::min(d - 2.0f, s0 + S);
                    if (e > prev + 0.1f) bo::span(nrm * (wc - T * 0.5f) + lat * prev, nrm * (wc + T * 0.5f) + lat * e + glm::vec3(0, top, 0), wm);
                    prev = d + 2.0f;
                }
            }

    // ---- 방마다 덩어리 셋 + 오르는 짧은 계단 (사진의 네모 기둥·턱) ----
    for (int i = 0; i < G; ++i)
        for (int j = 0; j < G; ++j) {
            if (!split(i, j)) continue;
            float x0 = rx(i), z0 = rz(j);
            for (int placed = 0, tries = 0; placed < 3 && tries < 40; ++tries) {
                float s = (float)(5 + (int)U(0, 2.99f));
                float bx = x0 + U(5.0f + s * 0.5f, S - 5.0f - s * 0.5f), bz = z0 + U(5.0f + s * 0.5f, S - 5.0f - s * 0.5f);
                const glm::vec3 dirs[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                glm::vec3 d = dirs[(int)U(0, 3.99f)];
                glm::vec3 from = glm::vec3(bx, 0, bz) - d * (s * 0.5f + 8.0f);
                glm::vec4 br = rectOf({ bx - s * 0.5f, 0, bz - s * 0.5f }, { bx + s * 0.5f, 0, bz + s * 0.5f }, 0.6f);
                glm::vec4 fr = flightRect(from, d, 8.0f, 2.6f);
                if (!isFree(br) || !isFree(fr)) continue;
                if (fr.x < x0 + 1.5f || fr.z > x0 + S - 1.5f || fr.y < z0 + 1.5f || fr.w > z0 + S - 1.5f) continue;
                float y = floorH(i, j, bx, bz);
                if (floorH(i, j, from.x, from.z) != y || floorH(i, j, br.x, br.y) != y || floorH(i, j, br.z, br.w) != y) continue;
                int k = (int)U(0, 3.99f);
                bo::span({ bx - s * 0.5f, y, bz - s * 0.5f }, { bx + s * 0.5f, y + 4.0f, bz + s * 0.5f }, wallM[k]);
                from.y = y;
                flight(from, d, 8.0f, 2.6f, 4.0f, wallM[(k + 1) % 4]);
                occ.push_back(br);
                occ.push_back(fr);
                ++placed;
            }
        }

    // ---- 바깥: 서·북 높은 벽 (북벽 네모 구멍), 동·남 난간 ----
    const float OH = 48.0f;
    bo::span({ -H, 0, -H }, { -H + 3.0f, OH, H }, wallM[1]);
    bo::span({ -H, 0, H - 3.0f }, { -64.5f, OH, H }, wallM[0]);
    bo::span({ -55.5f, 0, H - 3.0f }, { H, OH, H }, wallM[0]);
    bo::span({ -64.5f, 0, H - 3.0f }, { -55.5f, 26.0f, H }, wallM[0]);
    bo::span({ -64.5f, 35.0f, H - 3.0f }, { -55.5f, OH, H }, wallM[0]);
    bo::span({ -64.5f, 26.0f, H - 0.4f }, { -55.5f, 35.0f, H }, dark, false);
    for (int k = 0; k < G; ++k) {
        float ye = floorH(G - 1, k, H - 1.0f, rz(k) + 1.0f);
        bo::span({ H - 0.8f, 0, rz(k) }, { H, std::max(ye, floorH(G - 1, k, H - 1.0f, rz(k) + S - 1.0f)) + 1.1f, rz(k) + S }, wallM[1]);
        float ys = std::max(floorH(k, 0, rx(k) + 1.0f, -H + 1.0f), floorH(k, 0, rx(k) + S - 1.0f, -H + 1.0f));
        bo::span({ rx(k), 0, -H }, { rx(k) + S, ys + 1.1f, -H + 0.8f }, wallM[0]);
    }
    // 위에서 고르게 내리는 밝은 빛 (세트 조명)
    for (float x : { -45.0f, 0.0f, 45.0f })
        for (float z : { -45.0f, 45.0f }) bo::light({ x, 60.0f, z }, glm::vec3(1.0f, 0.95f, 0.95f) * 0.6f, 70.0f);
}

}  // namespace r14

REGISTER_ROOM(RoomDef{ 14, "SQUID", nullptr, r14::build, nullptr, nullptr, STYLE_TOON });

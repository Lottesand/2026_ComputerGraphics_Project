// 16번 칸: 마리오 64 성. 원작 레벨 두 개를 실제 크기(1 = 1m)로 옮기고, 원작처럼 성 정문에서 구역이 바뀐다.
//   구역 0 성 마당 (164 x 162m, 하늘에 뜬 섬, 아래는 깎인 바위)   구역 1 성 안 (1층·위층·지하, 155 x 136m)
//   성 안은 원작에서도 바깥 성보다 훨씬 커서 같은 자리에 둘 수 없다 → 정문에 다가가면 화면이 잠깐 어두워지며 성 안 입구로,
//   성 안 입구 문으로 나가면 다시 마당 정문 앞으로. 문은 모두 열려 있다 (변환기가 경첩 축으로 90도 돌려 둠).
//   그림: tools/bake_level_room.py --room 16 이 OBJ 를 굽고, levelmesh.cpp 가 읽고 그린다 (rooms/level_mesh.frag).
//         색 = 텍스처 x 원작 정점 음영 그대로, 해·그림자는 살짝 (무늬 8 불투명 / 9 잎·깃발 알파 / 10 물 / 11 빛줄기 등 반투명 / 12 그림자 판)
//         원작 데칼(같은 면 위에 겹친 무늬)은 깊이를 살짝 당겨 그려 깜빡이지 않게
//         후처리는 STYLE_FLAT: 외곽선·블룸·톤 보정·비네트 없음
//   충돌: 바닥 판(위를 향한 면) + 벽 칸(가파른 면)으로 구운 보이지 않는 상자(<구역>_col.bin). 여러 층이 겹쳐도 된다
//   바닥 없음(열린 방): 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다.
//   허공 가장자리 막기: 걸어서·뛰어서 닿는 바닥 옆이 허공인 칸마다 보이는 벽 (<구역>_fence.bin, tools/room16_fence.py).
//     마당은 둘레 절벽 꼭대기·호수 모서리에 절벽과 같은 회색 돌벽, 성 안은 추출 때 벽이 빠진 지하·복도에 성 돌벽. 웹스윙으로는 넘을 수 있다 (하늘 포털 자리)
#include "../cube.h"

namespace r16 {

const char* DIR = "assets/rooms/16/";

// 정문 (방 좌표. 변환기 PRESETS[16] 의 off 를 더한 값): 문턱 가운데 발 높이, 바깥쪽 방향(z)
//   마당 정문: 원작 (0, 8.03, -31.55) + (0, 40, -6), 바깥 = +z       성 안 입구: 원작 (-10.23, 0, 22.02) + (-3, 45, -6), 바깥 = +z
const glm::vec3 GROUNDS_DOOR(0.0f, 48.03f, -37.55f);
const glm::vec3 INSIDE_DOOR(-13.23f, 45.0f, 16.02f);
const float DOOR_HALF_W = 1.6f;         // 문 폭 절반 (쌍문)
const float ARRIVE_GAP = 2.8f;          // 도착하면 문에서 이만큼 떨어져 선다 (바로 되돌아가지 않게)

LevelMesh* areas[2] = { nullptr, nullptr };     // 0 마당 castle, 1 성 안 inside
std::vector<Box> fences[2];             // 허공 가장자리 벽 (보이는 충돌 상자)
int area = 0;                           // 지금 구역
bool swapping = false;                  // 구역을 바꾸느라 build 를 다시 부르는 중 (아니면 방에 새로 들어온 것 → 마당부터)
Mesh rockMesh;
bool loaded = false;

// 섬 밑 바위: 위가 열린 깎인 깔때기 (고리를 쌓고 꼭짓점을 흔든다). 정점: 위치, 면 법선, 부드러운 법선
Mesh buildRock() {
    struct Ring { float y, r; };
    const Ring rings[] = { { 36.0f, 96.0f }, { 28.0f, 88.0f }, { 22.0f, 66.0f }, { 18.0f, 38.0f }, { 15.5f, 12.0f } };
    const int R = 5, S = 14;
    std::mt19937 rr(1616u);
    std::uniform_real_distribution<float> j(-1.0f, 1.0f);
    glm::vec3 P[R][S];
    for (int i = 0; i < R; ++i)
        for (int s = 0; s < S; ++s) {
            float a = 2.0f * PI * (s + 0.5f * (i % 2)) / S + j(rr) * 0.08f, k = 1.0f + j(rr) * (i == 0 ? 0.02f : 0.12f);
            P[i][s] = glm::vec3(cosf(a) * rings[i].r * k, rings[i].y + j(rr) * (i == 0 ? 0.5f : 2.0f), sinf(a) * rings[i].r * k);
        }
    std::vector<float> d;
    auto tri = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c) {
        glm::vec3 n = glm::cross(b - a, c - a);
        if (glm::length(n) < 1e-6f) return;
        n = glm::normalize(n);
        if (glm::dot(n, (a + b + c) / 3.0f - glm::vec3(0, 25, 0)) < 0.0f) n = -n;     // 바깥(아래·옆)을 보게
        for (glm::vec3 p : { a, b, c }) {
            glm::vec3 sn = glm::normalize(p - glm::vec3(0, 30, 0));
            d.insert(d.end(), { p.x, p.y, p.z, n.x, n.y, n.z, sn.x, sn.y, sn.z });
        }
    };
    for (int i = 0; i + 1 < R; ++i)
        for (int s = 0; s < S; ++s) {
            int t = (s + 1) % S;
            tri(P[i][s], P[i + 1][s], P[i + 1][t]);
            tri(P[i][s], P[i + 1][t], P[i][t]);
        }
    glm::vec3 tip(0.0f, 14.6f, 0.0f);
    for (int s = 0; s < S; ++s) tri(P[R - 1][s], tip, P[R - 1][(s + 1) % S]);
    return uploadMesh(d);
}

void load() {
    loaded = true;
    areas[0] = loadLevelMesh(DIR, "castle");
    areas[1] = loadLevelMesh(DIR, "inside");
    rockMesh = buildRock();
    const char* names[2] = { "castle", "inside" };
    const Material mats[2] = { { glm::vec3(0.62f, 0.62f, 0.64f), 0.05f, 8.0f, 0.0f, PAT_NOISE },     // 둘레 절벽 색
                               { glm::vec3(0.52f, 0.40f, 0.31f), 0.05f, 8.0f, 0.0f, PAT_TILE } };   // 성 안 돌벽
    for (int a = 0; a < 2; ++a) {
        std::ifstream f(std::string(DIR) + names[a] + "_fence.bin", std::ios::binary);
        char magic[4] = {};
        uint32_t n = 0;
        if (!f.read(magic, 4) || std::string(magic, 4) != "CCOL" || !f.read((char*)&n, 4) || n > 100000) continue;
        std::vector<float> d((size_t)n * 6);
        if (!f.read((char*)d.data(), d.size() * sizeof(float))) continue;
        for (uint32_t i = 0; i < n; ++i)
            fences[a].push_back({ glm::vec3(d[i * 6], d[i * 6 + 1], d[i * 6 + 2]), glm::vec3(d[i * 6 + 3], d[i * 6 + 4], d[i * 6 + 5]), mats[a], true });
    }
}

void build() {
    if (!loaded) load();
    if (!swapping) area = 0;    // 방에 새로 들어오면 마당부터
    roomOpen = true;            // 바닥도 없는 열린 방: 사방이 하늘
    addLevelCollision(areas[area]);
    localBoxes.insert(localBoxes.end(), fences[area].begin(), fences[area].end());
    glm::vec3 door = area == 0 ? GROUNDS_DOOR : INSIDE_DOOR;
    for (float s : { -1.0f, 1.0f })     // 정문 양옆 따뜻한 불빛
        localLights.push_back({ door + glm::vec3(s * 3.0f, 3.0f, 1.5f), glm::vec3(1.0f, 0.75f, 0.45f) * 1.6f, 12.0f });
}

// 구역 바꾸기: 방을 다시 짓고(충돌·조명), 플레이어를 반대 구역 정문 안쪽/바깥쪽에 세운다. 적과 총알은 지운다 (웨이브는 이어진다)
void swapArea() {
    int to = 1 - area;
    if (!areas[to]) return;
    swapping = true;
    area = to;
    buildLocalWorld(16);
    rebuildWorld();
    swapping = false;
    releaseGrapple();
    enemies.clear();
    bullets.clear();
    // 마당 정문은 바깥이 +z → 성에서 나오면 문 바깥(+z)에. 성 안 입구도 바깥이 +z → 들어오면 문 안쪽(-z)에
    glm::vec3 local = to == 0 ? GROUNDS_DOOR + glm::vec3(0, 0.05f, ARRIVE_GAP) : INSIDE_DOOR + glm::vec3(0, 0.05f, -ARRIVE_GAP);
    glm::vec3 faceDir = to == 0 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1);
    glm::mat4 W = roomToWorld();
    player.pos = glm::vec3(W * glm::vec4(local, 1.0f));
    glm::vec3 f = glm::vec3(W * glm::vec4(faceDir, 0.0f));
    player.yaw = atan2f(f.x, -f.z);
    player.vel = glm::vec3(0.0f);
    fadeT = 0.8f;
    fadeColor = glm::vec3(0.0f);
    bannerText = to == 1 ? "PEACH'S CASTLE" : "CASTLE GROUNDS";
    bannerT = 1.8f;
}

void update(float) {
    if (!loaded || player.dead) return;
    // 플레이어 발 위치를 방 좌표로
    glm::vec3 p = glm::vec3(glm::inverse(roomToWorld()) * glm::vec4(player.pos, 1.0f));
    if (area == 0) {
        // 마당: 정문 문턱을 지나 성 안쪽(-z)으로 들어서면
        glm::vec3 d = p - GROUNDS_DOOR;
        if (fabsf(d.x) < DOOR_HALF_W && d.y > -1.0f && d.y < 2.5f && d.z < 0.2f && d.z > -2.5f) swapArea();
    } else {
        // 성 안: 입구 문턱을 지나 바깥(+z)으로 나가면
        glm::vec3 d = p - INSIDE_DOOR;
        if (fabsf(d.x) < DOOR_HALF_W && d.y > -1.0f && d.y < 2.5f && d.z > -0.2f && d.z < 2.5f) swapArea();
    }
}

void draw() {
    if (!areas[area]) return;
    glm::mat4 W = roomToWorld();
    if (area == 0) drawMesh(rockMesh, W, Material{ glm::vec3(0.50f, 0.36f, 0.24f), 0.05f, 8.0f, 0.0f, PAT_PLAIN });
    drawLevelMesh(areas[area], W, area == 0 ? 1.0f : 0.0f);    // 성 안은 지붕 그림자에 묻히지 않게 원작 음영만
}

}  // namespace r16

REGISTER_ROOM(RoomDef{ 16, "PEACH CASTLE", "rooms/level_mesh.frag", r16::build, r16::update, r16::draw, STYLE_FLAT });   // 후처리 없이 원작 화면 그대로

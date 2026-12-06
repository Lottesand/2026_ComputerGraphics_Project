// 16번 칸: 마리오 64 성. 원작 성 마당을 실제 크기(1 = 1m)로 옮긴다 (164 x 162m, 하늘에 뜬 섬, 아래는 깎인 바위).
//   성 안은 들어가지 않는다: 정문 문틀 구멍을 닫힌 별 문으로 막는다 (원작 문 모델은 변환기가 열어 둔 채 구워져 있다).
//     별 문 모델 stardoor = 원작 성 안 텍스처의 나무 문짝 + 별 문 별 (tools/room16_stardoor.py). 충돌은 같은 자리 숨은 상자
//   (성 안 구역은 tools/bake_level_room.py PRESETS[16] 의 inside 로 다시 구울 수 있다. 예전 정문 구역 전환 코드는 git 기록에)
//   그림: tools/bake_level_room.py --room 16 이 OBJ 를 굽고, levelmesh.cpp 가 읽고 그린다 (rooms/level_mesh.frag).
//         색 = 텍스처 x 원작 정점 음영 그대로, 해·그림자는 살짝 (무늬 8 불투명 / 9 잎·깃발 알파 / 10 물 / 11 빛줄기 등 반투명 / 12 그림자 판)
//         원작 데칼(같은 면 위에 겹친 무늬)은 깊이를 살짝 당겨 그려 깜빡이지 않게
//         후처리는 STYLE_FLAT: 외곽선·블룸·톤 보정·비네트 없음
//   충돌: 바닥 판(위를 향한 면) + 벽 칸(가파른 면)으로 구운 보이지 않는 상자(<구역>_col.bin). 여러 층이 겹쳐도 된다
//   바닥 없음(열린 방): 밖으로 떨어지면 하늘 반대쪽에서 다시 떨어진다.
//   허공 가장자리 막기: 걸어서·뛰어서 닿는 바닥 옆이 허공인 칸마다 보이는 벽 (<구역>_fence.bin, tools/room16_fence.py).
//     둘레 절벽 꼭대기·호수 모서리·성 지붕과 탑 가장자리에 절벽과 같은 회색 돌벽. 둘레 벽은 웹스윙으로 넘을 수 있다 (하늘 포털 자리)
#include "../cube.h"

namespace r16 {

const char* DIR = "assets/rooms/16/";

// 정문 문틀 구멍 (방 좌표): 그려진 구멍 x -1.55~1.55, y 48~50.75, z -38~-37 (충돌 상자로는 x -1~1, y 48~50). 원작 정문 (0, 8.03, -31.55) + 변환기 off (0, 40, -6)
const glm::vec3 GROUNDS_DOOR(0.0f, 48.03f, -37.55f);
const Box DOOR_SHUT{ glm::vec3(0.0f, 49.375f, -37.5f), glm::vec3(3.1f, 2.75f, 1.0f), Material{ glm::vec3(0.42f, 0.25f, 0.12f), 0.1f, 12.0f, 0.0f, PAT_NOISE }, true };  // 모델이 없으면 이 나무색 상자가 보인다

LevelMesh* grounds = nullptr;
Model* starDoor = nullptr;
std::vector<Box> fences;                // 허공 가장자리 벽 (보이는 충돌 상자)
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
    grounds = loadLevelMesh(DIR, "castle");
    rockMesh = buildRock();
    starDoor = loadModel(DIR, "stardoor");
    std::ifstream f(std::string(DIR) + "castle_fence.bin", std::ios::binary);
    char magic[4] = {};
    uint32_t n = 0;
    if (!f.read(magic, 4) || std::string(magic, 4) != "CCOL" || !f.read((char*)&n, 4) || n > 100000) return;
    std::vector<float> d((size_t)n * 6);
    if (!f.read((char*)d.data(), d.size() * sizeof(float))) return;
    const Material stone{ glm::vec3(0.62f, 0.62f, 0.64f), 0.05f, 8.0f, 0.0f, PAT_NOISE };     // 둘레 절벽 색
    for (uint32_t i = 0; i < n; ++i)
        fences.push_back({ glm::vec3(d[i * 6], d[i * 6 + 1], d[i * 6 + 2]), glm::vec3(d[i * 6 + 3], d[i * 6 + 4], d[i * 6 + 5]), stone, true });
}

void build() {
    if (!loaded) load();
    roomOpen = true;            // 바닥도 없는 열린 방: 사방이 하늘
    addLevelCollision(grounds);
    localBoxes.insert(localBoxes.end(), fences.begin(), fences.end());
    localBoxes.push_back(DOOR_SHUT);
    if (starDoor) {     // 모델 상자(2 x 2 x 1, 가운데 원점)를 문틀 구멍 크기로
        localBoxes.back().hidden = true;
        addModel(starDoor, glm::scale(glm::translate(glm::mat4(1.0f), DOOR_SHUT.center), DOOR_SHUT.size * glm::vec3(0.5f, 0.5f, 1.0f)), modelMaterial(), false);
    }
    for (float s : { -1.0f, 1.0f })     // 정문 양옆 따뜻한 불빛
        localLights.push_back({ GROUNDS_DOOR + glm::vec3(s * 3.0f, 3.0f, 1.5f), glm::vec3(1.0f, 0.75f, 0.45f) * 1.6f, 12.0f });
}

void draw() {
    if (!grounds) return;
    glm::mat4 W = roomToWorld();
    drawMesh(rockMesh, W, Material{ glm::vec3(0.50f, 0.36f, 0.24f), 0.05f, 8.0f, 0.0f, PAT_PLAIN });
    drawLevelMesh(grounds, W, 1.0f);
}

}  // namespace r16

REGISTER_ROOM(RoomDef{ 16, "PEACH CASTLE", "rooms/level_mesh.frag", r16::build, nullptr, r16::draw, STYLE_FLAT });   // 후처리 없이 원작 화면 그대로

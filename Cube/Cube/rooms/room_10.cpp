// 10번 칸: 성수동 (낮). 디올 성수(연무장5길)를 가운데 두고 실제 거리를 1:1 로 옮겼다. 방 반경을 162m(한 변 324m)로 넓혔다.
//   범위: 지도를 반시계 20도 돌려 연무장길(방 z ≈ +120, 남쪽)과 2호선 고가(방 z ≈ -115 ~ -135, 북쪽)를 x 축과 나란히 놓았다.
//         가운데에 디올 성수와 정원, 동쪽(+x)에 에스타워(64m)·물류센터, 서쪽(-x)에 붉은 벽돌 골목, 동쪽 끝에 성수역.
//   원본: tools/seongsu_export.py 가 OpenStreetMap 건물 외곽선·층수·길·선로로 OBJ 를 만들고(텍스처도 코드로 그린다),
//         tools/bake_level_room.py --room 10 이 굽는다. 층수가 없는 건물은 크기·종류로 2~5층을 고른다.
//   디올 성수: 지도의 두 건물 자리를 합쳐 실제처럼 모서리를 깎은 큰 흰 건물(약 34 x 38m, 22m)로 따로 짓는다. 칸마다 0.38m 들어간
//         위가 둥근 창(1024 텍스처) + 흰 판 틀 + 금빛 줄, 금빛 틀 통유리 1층과 입구, 부풀었다 굽는 지붕 띠의 둥근 창, 입체 별, 정원·생울타리
//   핵심 거리(연무장길·연무장5길): 가게마다 0.5m 들어간 통유리(안쪽 조명·진열), 튀어나온 간판 상자·차양·돌출 간판, 지붕 난간,
//         1024 고퀄 벽 텍스처, 초록 보행 띠 노면, 길을 가로지르는 줄 전구, 소품을 더 촘촘히
//   프리팹: 네모나고 낮은(21m 이하) 건물은 Meshy 건물 모델 6종(벽돌 카페·3층 벽돌·창고·흰 4층·회색 5층·2층 주택)을 그 자리 크기로 늘려 놓는다.
//           방 안은 고퀄 모델 + 지도 외곽선으로 만든 보이지 않는 충돌(pfcol), 방 밖 배경은 같은 모델의 로우폴리(_lo, 300~400 삼각형).
//           자리 목록은 assets/rooms/10/prefabs.txt (종류 x z 앞방향 폭 깊이 높이 로우폴리)
//   소품: Meshy 14종 (입간판·카페 테이블·벤치·화분·은행나무·따릉이·킥보드·차·배달 오토바이·분리수거함·가로등·실외기·파라솔·팝업 부스).
//         가게 앞·길가·디올 광장·지붕 위에 assets/rooms/10/props.txt 대로 (종류 x y z 방향 충돌)
//   경계: 방 경계에 걸친 건물은 자르지 않고 통째로 둔다. 방 밖 반경 ~520m 는 실제 지도 건물(로우폴리 프리팹 + 외곽선 덩어리),
//         그 너머 ~1.1km 는 코드로 만든 서울 도시 덩어리(아파트·빌딩)를 깔아 도시 한가운데처럼 보이게 했다 (배경은 충돌 없음)
//   그림: levelmesh.cpp + rooms/room_10.frag (지도 메쉬는 level_mesh.frag 조명 방식 0 과 같고, 모델과 같은 옅은 낮 공기). 후처리 STYLE_OW
//   충돌: 바닥(땅·길·지붕) 판 + 벽 칸 (seongsu_col.bin, pfcol_col.bin). 고가 상판·기둥·전신주도 밟고 줄을 건다
//   포털: 벽 가운데는 공중 높이 162m 라 닿지 않아서, 거리 위 공중에 띄운 고리 6개 (방 좌표, +x -x +y -y +z -z)
#include "../cube.h"
#include <fstream>
#include <sstream>
#include <map>

namespace r10 {

// 실행 폴더가 Cube/Cube 든 Cube 든 읽게 (levelmesh.cpp 와 같은 규칙)
std::ifstream openAsset(const std::string& p) {
    for (const char* base : { "", "Cube/" }) {
        std::ifstream f(std::string(base) + p);
        if (f.is_open()) return f;
    }
    return std::ifstream();
}

const char* DIR = "assets/rooms/10/";
LevelMesh* city = nullptr;
LevelMesh* pfcol = nullptr;
bool loaded = false;

// +x·-x: 연무장길 양 끝 위, +z: 남쪽 끝 골목 위, -z: 고가 너머 북쪽 끝, +y: 에스타워(64m) 위, -y: 서쪽 빈터 위
const glm::vec3 PORTALS[6] = { { 150.0f, 8.0f, 121.0f }, { -148.0f, 8.0f, 120.0f }, { 115.0f, 74.0f, -75.0f },
                               { -80.0f, 6.0f, -50.0f }, { 55.0f, 8.0f, 150.0f }, { -40.0f, 8.0f, -152.0f } };

const char* PREFABS[] = { "b_brickcafe", "b_brick3", "b_warehouse", "b_white4", "b_grey5", "b_house2" };
const char* PROPS[] = { "sign", "table", "bench", "planter", "tree", "bike", "scooter", "car", "moto", "bins", "lamp", "acunit", "umbrella", "popup" };

// 모델을 바닥 가운데 기준으로 (x, z) 에 φ 만큼 돌려 폭·높이·깊이에 맞춰 놓는 행렬. 모델 +z 가 (sin φ, cos φ) 를 본다
glm::mat4 fitTo(const Model* m, float x, float z, float phi, glm::vec3 size) {
    glm::vec3 ext = glm::max(m->bmax - m->bmin, glm::vec3(1e-3f));
    glm::vec3 c((m->bmin.x + m->bmax.x) * 0.5f, m->bmin.y, (m->bmin.z + m->bmax.z) * 0.5f);
    return glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, z)) * glm::rotate(glm::mat4(1.0f), phi, glm::vec3(0, 1, 0)) *
           glm::scale(glm::mat4(1.0f), size / ext) * glm::translate(glm::mat4(1.0f), -c);
}

void build() {
    if (!loaded) {
        loaded = true;
        city = loadLevelMesh(DIR, "seongsu");
        pfcol = loadLevelMesh(DIR, "pfcol");
    }
    roomOpen = true;
    roomExtent = 162.0f;        // 한 변 324m (킹스 로우와 같은 크기)
    addLevelCollision(city);
    addLevelCollision(pfcol);   // 프리팹 건물 자리 충돌 (그리지 않는다)
    // 방 바닥 외벽 (윗면 y -0.3, 땅 메쉬 바로 밑이라 안 보인다): 테스트가 방 구조물을 다 지우고 빈 방에서 싸울 때 딛는 바닥
    Box floor{ glm::vec3(0.0f, -0.8f, 0.0f), glm::vec3(roomExtent * 2.0f + 2.0f, 1.0f, roomExtent * 2.0f + 2.0f),
               Material{ glm::vec3(0.3f), 0.0f, 1.0f, 0.0f, PAT_PLAIN }, true };
    floor.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(floor);

    std::vector<std::string> names;
    for (const char* n : PREFABS) { names.push_back(n); names.push_back(std::string(n) + "_lo"); }
    for (const char* n : PROPS) names.push_back(n);
    preloadModels(DIR, names);
    std::map<std::string, Model*> M;
    for (const auto& n : names) M[n] = loadModel(DIR, n);
    // 기본 모델 재질은 번들거리고(반짝임 0.9) 밝아서 지도 메쉬(조명 방식 0)보다 하얗게 뜬다 → 반짝임을 줄이고 조금 어둡게
    const Material mat{ glm::vec3(0.62f), 0.12f, 16.0f, 0.0f, PAT_MODEL };

    // 건물 프리팹: 종류 x z 앞방향 폭(모델 x) 깊이(모델 z) 높이 로우폴리
    std::ifstream pf = openAsset(std::string(DIR) + "prefabs.txt");
    for (std::string line; std::getline(pf, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream q(line);
        std::string type;
        float x, z, phi, w, d, h;
        int lo;
        if (!(q >> type >> x >> z >> phi >> w >> d >> h >> lo)) continue;
        Model* m = M[lo ? type + "_lo" : type];
        if (m) addModel(m, fitTo(m, x, z, phi, glm::vec3(w, h, d)), mat, false);     // 충돌은 pfcol
    }
    // 소품: 종류 x y z 방향(긴 축이 향함) 충돌. 모델 크기는 굽을 때 실제 크기로 맞췄다
    std::ifstream pp = openAsset(std::string(DIR) + "props.txt");
    for (std::string line; std::getline(pp, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream q(line);
        std::string type;
        float x, y, z, yaw;
        int col;
        if (!(q >> type >> x >> y >> z >> yaw >> col)) continue;
        Model* m = M[type];
        if (!m) continue;
        glm::vec3 ext = m->bmax - m->bmin;
        float phi = ext.x >= ext.z ? yaw - PI * 0.5f : yaw;      // 모델 x 가 긴 축이면 x 를, 아니면 z 를 그 방향으로
        glm::mat4 L = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z)) * glm::rotate(glm::mat4(1.0f), phi, glm::vec3(0, 1, 0)) *
                      glm::translate(glm::mat4(1.0f), -glm::vec3((m->bmin.x + m->bmax.x) * 0.5f, m->bmin.y, (m->bmin.z + m->bmax.z) * 0.5f));
        addModel(m, L, mat, col != 0);
    }
    for (auto& kv : M)
        if (kv.second) registerInstanced(&kv.second->mesh, kv.second->tex);
}

void draw() {
    drawLevelMesh(city, roomToWorld(), 1.0f, 0);
}

}  // namespace r10

REGISTER_ROOM(RoomDef{ 10, "SEONGSU", "rooms/room_10.frag", r10::build, nullptr, r10::draw, STYLE_OW, r10::PORTALS });

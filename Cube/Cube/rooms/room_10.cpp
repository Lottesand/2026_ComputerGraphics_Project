// 10번 칸: 성수동 (낮). 디올 성수(연무장5길)를 가운데 두고 실제 거리를 1:1 로 옮겼다. 방 반경을 162m(한 변 324m)로 넓혔다.
//   범위: 지도를 반시계 20도 돌려 연무장길(방 z ≈ +120, 남쪽)과 2호선 고가(방 z ≈ -115 ~ -135, 북쪽)를 x 축과 나란히 놓았다.
//         가운데에 디올 성수와 정원, 동쪽(+x)에 에스타워(64m)·물류센터, 서쪽(-x)에 붉은 벽돌 골목, 동쪽 끝에 성수역.
//   땅: 브이월드 항공사진(위성 WMTS, 방 둘레 줌 19 ≈ 0.24m/px, 반경 1.3km 줌 17) 을 tools/vworld_ortho.py 가 땅 판과 방 안 건물 지붕에 입힌다.
//       2호선 고가·전신주·줄 전구·길가 소품 자리는 tools/seongsu_export.py (OpenStreetMap). 굽기 bake_level_room.py --room 10
//   건물: 브이월드(국토부) 3D 건물 LoD4 실제 모델 (사진 텍스처). tools/vworld3d_fetch.py 가 방 둘레 조각(3D Tiles b3dm)을 받고
//         Blender 배경 실행 tools/vworld3d_to_obj.py 가 Draco 를 풀어 방 좌표 OBJ 로, bake_level_room.py --room 10 이 굽는다.
//         방 안 = 가장 자세한 단계 + 충돌, 반경 ~650m 배경 = 거친 단계. 그 밖 ~1.1km 는 코드 도시 고리
//   소품: Meshy 14종 (입간판·카페 테이블·벤치·화분·은행나무·따릉이·킥보드·차·배달 오토바이·분리수거함·가로등·실외기·파라솔·팝업 부스).
//         가게 앞·길가·디올 광장·지붕 위에 assets/rooms/10/props.txt 대로 (종류 x y z 방향 충돌)
//   그림: levelmesh.cpp + rooms/room_10.frag (지도 메쉬는 level_mesh.frag 조명 방식 0 과 같고, 모델과 같은 옅은 낮 공기). 후처리 STYLE_OW
//   충돌: 바닥(땅·길·지붕) 판 + 벽 칸 (seongsu_col.bin, vworld_col.bin). 고가 상판·기둥·전신주·건물 지붕도 밟고 줄을 건다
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
LevelMesh* ortho = nullptr;        // 땅 항공사진 (브이월드 위성, tools/vworld_ortho.py)
LevelMesh* vworld = nullptr;
LevelMesh* vworldBg = nullptr;     // 방 밖 배경 건물 (거친 단계, 텍스처 512, 충돌 없음)
bool loaded = false;

// +x·-x: 연무장길 양 끝 위, +z: 남쪽 끝 골목 위, -z: 고가 너머 북쪽 끝, +y: 에스타워(64m) 위, -y: 서쪽 빈터 위
const glm::vec3 PORTALS[6] = { { 150.0f, 8.0f, 121.0f }, { -148.0f, 8.0f, 120.0f }, { 115.0f, 74.0f, -75.0f },
                               { -80.0f, 6.0f, -50.0f }, { 55.0f, 8.0f, 150.0f }, { -40.0f, 8.0f, -152.0f } };

const char* PROPS[] = { "sign", "table", "bench", "planter", "tree", "bike", "scooter", "car", "moto", "bins", "lamp", "acunit", "umbrella", "popup" };

void build() {
    if (!loaded) {
        loaded = true;
        city = loadLevelMesh(DIR, "seongsu");
        ortho = loadLevelMesh(DIR, "ortho");
        vworld = loadLevelMesh(DIR, "vworld");
        vworldBg = loadLevelMesh(DIR, "vworld_bg");
    }
    roomOpen = true;
    roomExtent = 162.0f;        // 한 변 324m (킹스 로우와 같은 크기)
    addLevelCollision(city);
    addLevelCollision(vworld);  // 실제 건물 충돌 (방 안만)
    addLevelCollision(ortho);   // 땅
    // 방 바닥 외벽 (윗면 y -0.3, 땅 메쉬 바로 밑이라 안 보인다): 테스트가 방 구조물을 다 지우고 빈 방에서 싸울 때 딛는 바닥
    Box floor{ glm::vec3(0.0f, -0.8f, 0.0f), glm::vec3(roomExtent * 2.0f + 2.0f, 1.0f, roomExtent * 2.0f + 2.0f),
               Material{ glm::vec3(0.3f), 0.0f, 1.0f, 0.0f, PAT_PLAIN }, true };
    floor.shellDir = glm::vec3(0.0f, -1.0f, 0.0f);
    localBoxes.push_back(floor);

    std::vector<std::string> names;
    for (const char* n : PROPS) names.push_back(n);
    preloadModels(DIR, names);
    std::map<std::string, Model*> M;
    for (const auto& n : names) M[n] = loadModel(DIR, n);
    // 기본 모델 재질은 번들거리고(반짝임 0.9) 밝아서 지도 메쉬(조명 방식 0)보다 하얗게 뜬다 → 반짝임을 줄이고 조금 어둡게
    const Material mat{ glm::vec3(0.62f), 0.12f, 16.0f, 0.0f, PAT_MODEL };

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
    drawLevelMesh(ortho, roomToWorld(), 0.3f, 0);      // 항공사진에 그늘이 이미 있어 해는 조금만
    drawLevelMesh(vworld, roomToWorld(), 0.3f, 0);
    drawLevelMesh(vworldBg, roomToWorld(), 0.3f, 0);
}

}  // namespace r10

REGISTER_ROOM(RoomDef{ 10, "SEONGSU", "rooms/room_10.frag", r10::build, nullptr, r10::draw, STYLE_OW, r10::PORTALS });

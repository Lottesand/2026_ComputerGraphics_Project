// 10번 칸: 호그와트 (빈 방, 대연회장·움직이는 계단 예정). 성수동을 밀고 새 테마를 준비하는 중. 자료조사·배치도는 assets/rooms/10/LAYOUT.md, concept.svg
//   지금은 외벽 6면만 있고 포털은 벽 가운데 (portals = nullptr). 블록아웃은 후보를 고른 뒤에
#include "../cube.h"

namespace r10 {

void build() {
    addRoomShell(glm::vec3(0.42f, 0.36f, 0.30f), glm::vec3(0.30f, 0.24f, 0.18f));   // 성벽 돌빛 벽, 짙은 나무 바닥
}

}  // namespace r10

REGISTER_ROOM(RoomDef{ 10, "HOGWARTS", nullptr, r10::build });

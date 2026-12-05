// 11번 칸: 충칭 (빈 방). 예전 충칭 판을 밀고 새 컨셉 대기
//   지금은 외벽 6면만 있고 포털은 벽 가운데 (portals = nullptr)
#include "../cube.h"

namespace r11 {

void build() {
    addRoomShell(glm::vec3(0.40f, 0.38f, 0.36f), glm::vec3(0.20f, 0.19f, 0.18f));   // 회색 벽, 짙은 바닥
}

}  // namespace r11

REGISTER_ROOM(RoomDef{ 11, "CHONGQING", nullptr, r11::build });

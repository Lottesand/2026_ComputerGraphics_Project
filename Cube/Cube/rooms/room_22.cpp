// 22번 칸: 도심지 마천루 (빈 방). 예전 판을 밀고 새로 짓는 중
//   지금은 외벽 6면만 있고 포털은 벽 가운데 (portals = nullptr)
#include "../cube.h"

namespace r22 {

void build() {
    addRoomShell(glm::vec3(0.36f, 0.38f, 0.42f), glm::vec3(0.18f, 0.18f, 0.20f));   // 회색 콘크리트 벽, 짙은 아스팔트 바닥
}

}  // namespace r22

REGISTER_ROOM(RoomDef{ 22, "DOWNTOWN", nullptr, r22::build });

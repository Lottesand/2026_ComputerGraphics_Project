# 팀 작업 규칙 (Codex, Claude 공통)

2026-2 컴퓨터그래픽스 기말 프로젝트 "Cube". OpenGL 3.3 FPS 로그라이크 (C++20, Visual Studio, `Cube/Cube.slnx`).

## 0. 세션을 시작하면 먼저 (AI 는 반드시)

매일 **00:00** 에 담당자가 모든 브랜치를 `main` 에 머지해서 올린다. 그래서 작업 전에 새 `main` 이 나왔는지 확인한다.

1. `git fetch --all --prune`
2. 지금 브랜치가 갈라져 나온 지점과 `origin/main` 을 비교한다:
   `git merge-base HEAD origin/main` 과 `git rev-parse origin/main` 이 다르면 → **새로 통합된 main 이 있다.**
3. 새 main 이 있으면, 다른 작업을 하기 전에 **사용자에게 두 가지를 물어본다** (사용자가 답하기 전엔 하지 않는다):
   - "00:00 에 통합된 새 main 이 있습니다. pull 해서 받을까요?"
   - "받는다면, 새 main 에서 새 브랜치를 만들어 작업할까요? (브랜치 이름 제안: ...)"
   - 커밋 안 된 변경이 있으면 그것도 같이 알린다 (먼저 지금 브랜치에 커밋·푸시할지).
4. 새 main 이 없으면 묻지 않고 바로 작업한다.

사용자가 이미 프롬프트에서 답을 줬으면 (예: "새 main 받고 브랜치 파서 해") 다시 묻지 않는다.

## 1. 브랜치

- **`main` 에 직접 커밋·푸시하지 않는다.** 00:00 머지만 main 에 들어간다.
- 작업은 항상 최신 `origin/main` 에서 새 브랜치를 만들어서 한다.
  - 능력: `ability/N-이름` (예: `ability/2-ironman`)
  - 방(맵): `room/NN-이름` (예: `room/07-temple`)
  - 아이템: `item/이름`
  - 그 밖: `feat/이름`, `fix/이름`
- 그날 한 작업은 **00:00 전에 브랜치에 커밋하고 푸시**한다. 푸시 안 된 것은 그날 머지에 안 들어간다.
- 00:00 머지가 끝난 브랜치는 다시 쓰지 않는다. 남은 작업은 새 main 에서 새 브랜치로 이어 간다.

## 2. 담당과 파일 구역

| 구역 | 담당 | 파일 | 안내서 |
|---|---|---|---|
| 능력 8개 | Codex 사용자 | `Cube/Cube/abilities/ability_N.cpp` (N = 1~8) | `ABILITIES.md` |
| 아이템 | Codex 사용자 | `Cube/Cube/items.cpp` (구조는 아직 미정) | |
| 맵 27칸 | Claude 사용자 | `Cube/Cube/rooms/room_NN.cpp`, `.frag`, `assets/rooms/NN/` (13 = 허브, `hub.cpp`) | `ROOMS.md` |

- 자기 구역 파일만 고친다. 같은 파일을 두 사람이 동시에 고치지 않게 하는 게 목적이다.
- 공용 파일(`cube.h`, `game.cpp`, `render.cpp`, `hud.cpp`, `main.cpp`, `transform.cpp`, `world.cpp`, `tests.cpp`, `Cube.vcxproj`)은
  꼭 필요할 때만 최소로 고치고, 커밋 메시지에 **"공용 파일 수정: 파일명"** 을 적는다.
- `abilities/`, `rooms/` 는 vcxproj 에 와일드카드로 들어 있다. 파일을 폴더에 넣기만 하면 빌드된다
  (Visual Studio "추가 → 새 항목" 금지).

## 3. 커밋 전 확인

- Release x64 빌드 성공
- `Cube/Cube` 폴더에서 `x64\Release\Cube.exe --shot` → 끝에 `[test] done`, `FAIL` 없음
- 커밋 메시지는 한국어로, 무엇을 했는지 한 줄

## 4. 로컬 설정 (저장소에 없음)

GLEW/GLFW/GLM 은 각자 PC 에 둔다. 이 PC 는 저장소 루트의 `Directory.Build.props` + `deps/` 를 쓴다 (`.git/info/exclude` 로 제외).

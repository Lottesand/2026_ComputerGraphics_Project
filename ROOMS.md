# 방 만들기 (방 모듈)

27칸 중 허브(13번)를 뺀 26칸은 방마다 테마·셰이더·에셋이 다르다. 방 하나는 아래 세 곳에만 있고,
**방을 만드는 작업은 이 세 곳만 건드린다.** 그래서 여러 방을 동시에(병렬 세션, 두 사람) 만들어도 머지 충돌이 없다.

```
Cube/Cube/rooms/room_NN.cpp      방 만들기 (구조물, 모델, 조명, 갱신, 추가 그리기)
Cube/Cube/rooms/room_NN.frag     방 전용 장면 셰이더 (선택)
Cube/Cube/assets/rooms/NN/       방 에셋 (변환된 파일만 저장소에. raw/ 원본은 .gitignore)
```

- 번호는 두 자리(`room_07.cpp`). 파일·폴더 이름은 영문/숫자만 (이미지 로더가 ASCII 경로만 받는다).
- `rooms/*.cpp` 는 `Cube.vcxproj` 에 와일드카드로 들어 있다. **파일을 폴더에 넣기만 하면 빌드된다.**
  Visual Studio 의 "추가 → 새 항목"을 쓰면 vcxproj 가 바뀌어 충돌이 나므로 쓰지 않는다.
- 아직 파일이 없는 방은 예전처럼 테마 색 + 무작위 상자 구조물로 만들어진다.
- 견본: `rooms/room_26.cpp`, `rooms/room_26.frag` (데모 경기장).

## room_NN.cpp

```cpp
#include "../cube.h"

static Model* pillar;

static void build() {
    addRoomShell(glm::vec3(0.8f, 0.75f, 0.7f), glm::vec3(0.5f));     // 외벽 색, 바닥 색 (반드시 먼저)
    addBox({ 0, 1, 10 }, { 4, 2, 4 }, M_CONCRETE);                   // 충돌 있는 상자 (가운데, 크기, 재질)
    localLights.push_back({ glm::vec3(0, 6, 0), glm::vec3(1.0f, 0.8f, 0.6f) * 2.0f, 15.0f });   // 점광원 (위치, 색, 범위)
    pillar = loadModel("assets/rooms/07/", "pillar");                // 실패하면 nullptr (addModel 이 무시)
    addModel(pillar, TRS({ 8, 0, -6 }, glm::vec3(1.0f)), modelMaterial(), true);   // 마지막 true = 충돌 상자 자동 추가
}

static void update(float dt) { /* 매 프레임 (움직이는 장치 등) */ }
static void draw() { if (shadowPass) return; /* 방 전용 추가 그리기 (drawMesh, drawModel) */ }

REGISTER_ROOM(RoomDef{ 7, "TEMPLE", "rooms/room_07.frag", build, update, draw });
```

`RoomDef{ 칸, 이름, 셰이더(nullptr 이면 기본), build, update(선택), draw(선택), 후처리 스타일(-1 = 기본) }`

### 좌표와 크기
- 방 좌표계: 바닥 y = 0, 한 변 `ROOM_HALF * 2` (약 180m), 중심 `ROOM_C = (0, ROOM_HALF, 0)`. 단위는 m (플레이어 키 1.8).
- 방은 큐브와 함께 90도씩 돈다. 방 좌표로 만들면 회전은 엔진이 처리한다. 어느 면이든 바닥이 될 수 있다.
- **열린 방 / 닫힌 방.** `bo::shell(...)` 을 쓰면 바닥 한 면만 생기고 나머지 다섯 면은 하늘이다 (열린 방, 2·8번 빼고 전부).
  하늘로 나가면 반대쪽 면에서 다시 떨어지고(이어붙이기), 땅을 못 밟고 3번 넘어가면 마지막 땅으로 돌아오며 한 칸 다친다.
  적은 하늘로 떨어지면 부서지고(처치), 사람형은 지금 중력 기준 위를 향한 면에만, 디딜 곳이 없으면 드론으로 나온다.
  포털은 벽 없이 하늘에 뜬 불꽃 고리로 그려진다. 방을 깬 뒤에는 하늘로 나간 면이 곧 포털이다 (섬 밖으로 떨어지면 아래 방, 옆으로 날아가면 옆 방).
  포털 자리는 방마다 따로 정할 수 있다: `RoomDef` 마지막에 방 좌표 6개(+x -x +y -y +z -z)를 주면 그 자리에 떠 있는 고리가 되고,
  다른 방에서 넘어오면 그 고리 앞에 선다 (예: `rooms/room_00.cpp`, 빈 공중 찾기는 `python tools/find_portal_spots.py`). 6면 어디로 돌아도 전투 반경 안에 디딜 곳(건물 옆면·다리·떠 있는 땅)이 있게 만든다.
  벽이 필요한 방은 `addRoomShell(wall, floor)` 를 직접 부른다 (닫힌 방, 2·8번).
- **면 가운데는 포털 자리**라 비워 둔다. 면 중심에서 13m 안쪽, 가로세로 7m 안의 상자는 `clearPortalZones()` 가 지운다.
- 적과 전투는 바닥 가운데 `23 * ROOM_FILL`(약 30m) 반경에서 벌어진다. 그 밖은 풍경으로 쓴다.
- 기존 도구: `addFaceProps(면, rng, THEMES[i])` 무작위 구조물, `M_CONCRETE`/`M_CRATE`/`M_NEON` 등 재질(`cube.h`), 코드 텍스처 `TEX_*`.

## room_NN.frag

```glsl
#version 330 core
#include "scene_lib.glsl"
void main()
{
    sceneMain();                         // 기본 재질·조명·방 스타일 → outColor, outNormal
    outColor.rgb *= vec3(1.0, 0.9, 0.8); // 그 위에 덧칠하거나, main 을 통째로 새로 써도 된다
}
```
- 쓸 수 있는 입력·uniform·함수(`surface`, `shadowFactor`, 점광원 등)는 `scene_lib.glsl` 맨 위에 있다.
- 재질 무늬 번호(`pattern`)로 물체별로 다르게 칠할 수 있다: `cube.h` 의 `Pattern` (8번부터 방에서 자유롭게).
- 컴파일에 실패하면 게임은 기본 셰이더로 그리고 콘솔에 오류를 띄운다.

## room_NN_post.glsl (방 후처리, 선택)

방만의 후처리(색 보정, 비네팅, 물속 일렁임, 흑백+빨강 등)는 **이 파일에서만** 한다. `composite_lib.glsl`·`cube.h` 의 `RenderStyle`·`render.cpp` 를 고치지 않는다.

```glsl
#version 330 core
#include "composite_lib.glsl"
void main()
{
    compositeMain();                              // 기본 후처리(방 style 그대로) → FragColor (감마 적용 끝난 화면색)
    FragColor.rgb *= vec3(1.0, 0.95, 0.9);        // 그 위에 덧칠하거나, main 을 통째로 새로 써도 된다
}
```
- 등록: `RoomDef` 맨 끝 칸 `post` 에 경로. 앞 칸을 다 적어야 한다:
  `REGISTER_ROOM(RoomDef{ 7, "TEMPLE", "rooms/room_07.frag", build, update, draw, -1, nullptr, "rooms/room_07_post.glsl" });`
- 확장자는 `.glsl` (`rooms/*.frag` 는 장면 셰이더 검사에 들어가므로). `python tools/check_shaders.py` 가 같이 검사한다.
- 쓸 수 있는 입력: `uv`, `sceneTex`(HDR 장면), `normalTex`(법선 + a = 선형 깊이/`farPlane`), `bloomTex`, `texel`, `time`, `focus`(불릿타임), `hurt`, `fade`/`fadeColor`, `style` 과 함수 `aces`, `hash` 등 — `composite_lib.glsl` 맨 위.
- 컴파일에 실패하면 기본 합성 셰이더로 그리고 콘솔에 오류를 띄운다.

## 에셋

1. AI 등으로 만든 GLB 를 `assets/rooms/NN/raw/이름.glb` 에 둔다 (raw 는 저장소에 올리지 않는다).
2. 변환: `python tools/bake_model.py Cube/Cube/assets/rooms/NN/raw/pillar.glb --out Cube/Cube/assets/rooms/NN --size 2 6 2 --ground`
   → `pillar.mesh`, `pillar_color.jpg`, `pillar_orm.jpg`, `pillar_normal.png`
3. 코드에서 `loadModel("assets/rooms/NN/", "pillar")`.

예산 (방 하나): 모델 종류 20개 이하, 삼각형 합 30만 이하, 텍스처 1024 (작은 소품은 `--tex 512`), 변환 결과 합 15MB 이하.
들어간 방의 모델만 메모리에 올리고, 방을 옮기면 내린다.

## 확인

```powershell
python tools/check_shaders.py
```
- 빌드: Release x64 (`Cube/Cube.slnx`).
- 게임: Tab 큐브 화면에서 그 칸을 더블클릭하면 바로 들어간다. 방은 사람이 직접 들어가 보고 확인한다.

## 방 번호와 테마

칸 번호 = `(x+1) + (y+1)*3 + (z+1)*9` (처음 배치 기준. y = -1 아래층, 0 가운데층, 1 위층). 13 = 허브.

기획서의 방 번호는 칸 번호와 같다. 단 허브는 큐브 한가운데(칸 13)여야 하므로 **기획 0번(열차 허브) = 칸 13 (`hub.cpp`), 기획 13번(마크 지옥) = 칸 0** 으로 둘만 맞바꿨다.
파일 이름은 칸 번호를 쓴다 (마크 지옥 = `room_00.cpp`).

| 칸 | 위치 (x,y,z) | 테마 | 상태 | 담당 |
|---|---|---|---|---|
| 0 | -1,-1,-1 | 마크 지옥 맵 (기획 13번) (마크 네더 이식, 블록 1개 = 1m) | 이식 (python tools/bake_level_room.py --room 0) | |
| 1 | 0,-1,-1 | 우주 정거장 |  | |
| 2 | 1,-1,-1 | 시계태엽 | 완성. 12/06 비주얼 손질: 태엽탑 A 원통 몸통(몰딩·놋쇠 띠)·톱니 데크·부채꼴 나선 디딤판(받침 막대), B·C 원통 몸통·원뿔 지붕 망루, 둥근 기둥·굴뚝·축·등·천장 추. room_02.frag 에 놋쇠(결·때·녹청)·주철(패널 이음·리벳·녹)·나무 상자(틀·판자·못)·석회암 마름돌 외벽, 상자 모서리 베벨. 충돌은 원통 = 상자 5개, 계단은 예전 상자 그대로 | Claude |
| 3 | -1,0,-1 | 엘리베이터 | 완성 (Meshy 칸·문·버튼·권상기, 움직이는 칸 탑승) | Claude |
| 4 | 0,0,-1 | 대각선 중력 (인셉션) |  | |
| 5 | 1,0,-1 | 서든어택 웨어하우스 |  | |
| 6 | -1,1,-1 | 구멍 뚫린 테마 (노출 콘크리트 홀, 여섯 면 모두 주황 테 구멍(15~45m)·육면체 구멍(깊이 = 폭)·모서리 홈, 마주 보는 면 구멍이 같은 자리라 빠지면 반대 면으로 다시 떨어짐, 구멍 너머 공허) | 완성 (상자 + room_06.frag, Meshy 엄폐물 5종·비계·타워크레인, 비계를 세 축으로 이어 웹스윙) | Claude |
| 7 | 0,1,-1 | 귀칼 무한성 | 완성 (Meshy 목조 모듈 8종, LOD) | Claude |
| 8 | 1,1,-1 | 도서관 프랙탈 구조 | 완성 | 12/06 바스콘셀로스 사진 톤: 올리브 철골·청록 유리, 서가 탑에 층마다 엇갈린 책 블록 기둥과 번호 띠, 1층 낮은 책장 줄, 천장 확산광·회녹색 안개, room_08_post.glsl 색 보정 |
| 9 | -1,-1,0 | 프루티거 에어로 | 완성 | Claude |
| 10 | 0,-1,0 | 호그와트 (대연회장·움직이는 계단·마법 천장, 원작 요소를 180m 큐브에 맞게 새로 짬) | 블록아웃 (후보 C: 대연회장·회랑 3층·떠 있는 계단·밤하늘 천장·시계판, 상자만) + 밤 조명 room_10.frag (달빛·촛불, 밤하늘·별·구름, 스테인드글라스, 사암 벽돌·판석). + 움직임 (촛불·불빛 흔들림, 아래 계단참 4곳의 나가는 계단이 14초마다 90도 돌아 회랑 ↔ 허공). + Meshy 모델 10종 (긴 탁자·교직원 의자·부엉이 연설대·모래시계·촛불·벽난로·초상화·갑옷·돌기둥·횃불, 4.9MB) + 탁자 위 금 접시·잔. 촛불이 떠다니고 줄 걸림, 계단 6초 머물고 4초 회전, 판석 셰이더(바닥·회랑·계단), 장미창 셰이더. 3층은 닫힌 유리 돔(밑동은 네모 벽에 꽉 차고 위로 둥글게, 쇠살, 너머 밤하늘, 돔 뒤는 2.5m 칸 숨은 상자로 막아 뒤집히면 돔이 바닥, 입체 쇠 뼈대 16갈래·고리, 밑동 기숙사 색 스테인드글라스, 꼭대기 장미창), 포털 6개는 방 안에 뜬 고리, 시계는 +z 벽 회랑 사이(y 120, 청록 유리·로마 숫자) + Meshy 황동 톱니바퀴 회전(줄 걸림), 큐브가 돌아 맨 위에 온 외벽 면도 막음 | Claude |
| 11 | 1,-1,0 | 드림코어 (꿈의 들판) | 1차 완성 (2026-12-06: 노을 하늘 돔·언덕, 산울타리 미로, 풀룸스+미끄럼틀, 네온 주유소, Bar of Dreams, EXIT 문, 베개 더미, 구름 발판, 따라보는 눈) | Claude |
| 12 | -1,0,0 | 오버워치 킹스 로우 (원작 맵 이식, 밤, 176m 로 자름) | 이식 (tools/ow_crop_obj.py → py -3.13 tools/ow_decimate_obj.py → bake_level_room.py, --room 12) + 허공으로 뚫린 거리 끝 7군데에 오버워치 출발 지점 장벽(파랑 육각 막 + 숨은 충돌, 천장까지, rooms/ow_barrier.h). 포털 6개는 장벽 안 빈 하늘 (PORTALS). 후처리 room_12_post.glsl (오버워치 화면: 대기 원근·넓은 블룸·필름 톤·색 나누기·샤픈, rooms/ow_post.glsl) + 창 너머 건물 속 가리기(원작 창 뒤 가림판이 빠져 엉성한 속이 보여서, 충돌 1m 점유 격자로 창 구멍 너머 닫힌 건물 속을 어둡게·몇 칸은 불 켠 방처럼, rooms/ow_interior.h) | |
| 13 | 0,0,0 | 열차 허브 (기획 0번, `hub.cpp`) | 있음 | |
| 14 | 1,0,0 | 오징어 게임 맵 (원작 계단 미로: 에셔풍이지만 중력은 보통, 한 계단 한 색, 칠한 난간벽) | 블록아웃: 72m 홀을 진분홍·노랑·하늘색 덩어리가 둘러쌈. 층 1~6 (10/22/34/46/58/70m) 회랑이 네 벽을 한 바퀴 도는 고리, 벽마다 ㄹ자 계단 (바닥→6층, 두 줄, 꺾이는 끝마다 층계참이 회랑에 붙음), 허공 다리 계단 넷 (A 서1→동3, B 남2→북3, C 동4→서5, D 북6→남5, 회랑 → 맞은편 층계참, 10m 이상 엇갈림). 모든 계단 끝은 회랑·층계참, 난간은 닿는 자리만 틈. 가운데 21m·70m 위 비움 (포털·웹스윙). 계단 색 디딤판, 네모 문 + 번호판 (room_14.frag 가 층+두 자리 숫자를 그림), 무광 칠 석고 | Claude |
| 15 | -1,1,0 | 칼바람 맵 (원작 맵 이식, 떠 있는 다리) | 이식 (python tools/bake_level_room.py --room 15). 12/06 원작의 1.25배로 키움 (다리 한가운데 윗면 (0,58,0) 기준으로 그림·충돌·조명 같이, 방 반경 113.5m). 방벽은 아직 | |
| 16 | 0,1,0 | 마리오 64 성 (원작 성 마당 이식, 떠 있는 섬) | 이식 (python tools/bake_level_room.py --room 16) | |
| 17 | 1,1,0 | 느와르 |  | |
| 18 | -1,-1,1 | 마블 스타크 타워 |  | |
| 19 | 0,-1,1 | 오버워치 일리오스 우물 (원작 맵 이식, 저녁, 가운데 우물은 바닥 없음) | 이식 (같은 순서, --room 19) + 광장 가장자리(북서 절벽, 서·남·북·동 끝)에 오버워치 출발 지점 장벽(빨강, 천장까지, rooms/ow_barrier.h). 포털 6개는 장벽 안 빈 하늘 (PORTALS). 우물은 그대로. 후처리 room_19_post.glsl (rooms/ow_post.glsl) | |
| 20 | 1,-1,1 | 스폰지밥 물속 맵 |  | |
| 21 | -1,0,1 | 진격거 거목숲 (불규칙 거목 30그루, 굽은 흙 숲길과 가운데 함정 길목, 조사병단 발판·와이어 발사대·밧줄 다리·나선 계단) | 블록아웃 + Meshy 밑동·가지 + 이음매 없는 줄기 관·와이어 발사대·보급 마차·통나무, room_21.frag 애니 배경 칠 (FLAT: 두 단 빛·청록 그늘·고해상도 껍질 텍스처 4장을 줄기마다 골라 둘러 반복·군데군데 다른 껍질 조각·숲 바닥과 굽은 흙길 텍스처·난간 있는 나선 계단·안개 너머 초대형 거인 실루엣·먼 숲 배경 돔·잎 판·청록 안개·빛줄기·햇빛 얼룩) | Claude |
| 22 | 0,0,1 | FALLGRADE 콘크리트 바다 (게임 Fallgrade 모티프: 흑백 브루탈리즘 악몽. 잿빛 얕은 바다, 짓누르는 천장 메가스트럭처와 거꾸로 늘어진 아파트 탑, 비틀려 박히고 엉킨 판상 아파트, 거대 기계 팔·톱니 고리·피스톤·배관, 아파트 사이에 끼인 검은 구체·쇠 고리, 검은 구체) | 블록아웃 + room_22.frag(바다·아파트 창·엔진 안개 걷기) + room_22_post.glsl(흑백 저해상도 Bayer 디더·입자·줄 어긋남, 눈 피로 줄임). 돌린 물체는 겉껍질을 숨은 상자로 채워 충돌. 자료·배치: assets/rooms/22/RESEARCH.md, LAYOUT.md | Claude |
| 23 | 1,0,1 | 롯데월드 실내 |  | |
| 24 | -1,1,1 | 한국공학대학교 (시흥 정왕동 본 캠퍼스 1:1, 캠퍼스 땅에 맞춘 470x244m 직사각형 방, 35도 돌림) | 완성 (브이월드 LoD3 건물 + 항공사진, 벽은 학교 VR 투어 360° 사진 투영 + 드론 사진, 들어갈 수 있는 실내 5곳 (체육관·도서관·열람실·기숙사 2인실·4인실), 없는 제2기숙사는 OSM 으로 세움. tools/realmap_cfg.py 24 → vworld3d_fetch → Blender vworld3d_to_obj → vworld_ktx_decode → vworld_ortho → tuk_facades → tuk_vr_pose → tuk_interiors → tuk_vr_project → bake --room 24) | Claude |
| 25 | 0,1,1 | 잼못타 |  | |
| 26 | 1,1,1 | 도라에몽 집 | 견본 (도라에몽 집으로 교체 예정) | |

## 병렬 세션 브리프 양식

```
방 NN 만들기. 테마: <한 줄>. 분위기·색·빛: <두세 줄>. 에셋: assets/rooms/NN/raw/ 의 GLB (<목록>).
ROOMS.md 를 따른다. rooms/room_NN.cpp, rooms/room_NN.frag, assets/rooms/NN/ 만 만들고 고친다. 다른 파일은 건드리지 않는다.
끝나면: Release 빌드 + python tools/check_shaders.py 통과, ROOMS.md 표의 NN 줄 상태만 "완료"로, 커밋.
```

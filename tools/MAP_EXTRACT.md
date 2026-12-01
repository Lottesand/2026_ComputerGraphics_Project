# 원작 맵 추출 안내 (다른 PC 작업자·AI 용)

원작 게임 맵을 OBJ + 텍스처 + 스크린샷으로 뽑아 `assets/rooms/NN/raw/` 에 넣는 작업이다.
**뽑기만 한다.** 방 코드(`room_NN.cpp`)에 이식하는 건 사용자가 따로 시킬 때만 한다.

## 공통 규칙

- 결과는 `Cube/Cube/assets/rooms/NN/raw/<맵이름>/` 에 둔다. 이 `raw/` 폴더는 git 에서 제외되므로 **결과물은 커밋하지 않는다.**
  커밋하는 건 `tools/` 의 추출 스크립트뿐이다.
- 작업용 임시 폴더 `ext/`(외부 도구), `out/`(중간 결과), `rom/` 은 저장소 루트에 두고, 이 폴더들도 git 에서 제외된다.
- 결과 형식은 이미 뽑은 맵(방 0, 15, 16)과 맞춘다.
  - OBJ: Y 위쪽, 오른손 좌표, 단위 미터. 면 감는 방향은 바깥쪽 법선이 CCW.
  - 같은 폴더에 `.mtl` 과 `textures/*.png`. 알파가 있는 재질은 이름 끝에 `_a` 를 붙이고 `map_d` 를 준다.
  - 구운 조명이 있으면 정점 색(`v x y z r g b`)으로 넣는다. 없으면 정점 색은 생략한다.
  - `shots/` 에 Blender 로 렌더한 확인용 PNG 4~7장을 둔다.
- 스크린샷은 `tools/render_lol_shots.py` 의 `CONFIGS` 에 항목을 하나 추가해서 찍는다.
  - 명령: `blender -b --factory-startup -P tools/render_lol_shots.py -- <config이름>`
  - 이 스크립트는 `out/<이름>/` 의 `.obj` 를 전부 불러오고, 조명 없이 "텍스처 × 정점색" 으로 렌더한다.
- Python 은 `python -E` 로 실행한다. 필요한 패키지는 `numpy`, `Pillow` 다.

## 지금까지 한 것 (참고용 스크립트)

| 방 | 맵 | 스크립트 | 방식 |
|---|---|---|---|
| 16 | 마리오 64 성 | `sm64_castle_export.py`, `render_shots.py` | ROM 디컴파일 데이터 |
| 15 | 칼바람 나락 | `lol_wad.py`, `lol_mapgeo.py`, `lol_howling_export.py`, `lol_structures_export.py` | 설치된 게임 파일(WAD)을 직접 파싱. 라이트맵은 정점 색으로 넣음 |
| 0 | 마크 지옥 | `mc_nether_gen.py`, `mc_nether_export.py` | 로컬 서버로 월드를 생성한 뒤 블록 모델을 메쉬로 변환 |
| 12 | 오버워치 킹스 로우 (Night - Hybrid) | `ow_map_export.py` | DataTool `extract-maps` → `.owmap` 을 직접 파싱 (Blender 애드온 불필요) |
| 19 | 오버워치 일리오스 우물 (Evening - Elimination) | `ow_map_export.py` | 위와 같음 |

## 오버워치 (완료: 방 12, 19)

결국 메인 PC 에서 넥슨 클라이언트(`C:\Nexon\Overwatch`)로 뽑았다. DataTool v2.25.1 이상이 넥슨 클라이언트를 지원한다.
`python -E tools/ow_map_export.py "<.owmap>" <이름>` → `out/<이름>/`.
- owmdl 메쉬는 Z 위쪽이고 맵 배치는 Y 위쪽이라 메쉬만 돌려서 맞춘다 (스크립트 안 주석 참고).
- 게임에서 안 보이는 보조 메쉬("Player Only" 판, 차단 상자, 관전 카메라)와 빛 번짐 카드는 알베도 텍스처 GUID 로 거른다 (`SKIP_TEX`). 새 맵에서 이상한 판이 보이면 `textures/_sources.txt` 로 GUID 를 찾아 추가한다.
- 구운 조명은 없어서 정점 색 없이 텍스처만 나온다. 대신 노멀(`_n`, OpenGL RGB 로 복원)·AO(`_ao`)·발광(`_e`)·PBR 원본(`_pbr`, 채널 의미 미확인) 텍스처를 MTL 에 넣었다.
  오버워치 느낌은 조명에서 나오므로 볼 때는 햇빛 + 하늘빛 + 노멀맵 + AO 로 렌더한다 (`render_lol_shots.py` 의 `LIT`).
- 출력: `<이름>.obj`(정적 맵), `<이름>_entities.obj`(문·화물·부서지는/물리 소품 등 동적 엔티티), `props/<모델>.obj`(모델마다 로컬 좌표 하나씩),
  `placements.json`(모든 인스턴스의 모델·종류·4x4 행렬). 데이터에 "물리 적용" 표시는 없어서 물리 소품만 골라낼 수는 없고, 엔티티 전체를 따로 둔다.

아래는 처음에 다른 PC 용으로 쓴 안내다(애드온을 거치는 방식, 참고용).

### 도구

- **DataTool** (overtools/OWLib): 설치된 게임에서 맵을 `.owmap` 과 모델·텍스처로 뽑는다.
  - 받는 곳: https://github.com/overtools/OWLib 의 릴리스 또는 nightly 빌드.
  - 압축은 `ext/overtools/` 에 푼다. .NET 런타임이 필요하다.
- **io_scene_owm** (Blender 4.2 이상 애드온): `.owmap` 을 Blender 로 불러온다.
  - 받는 곳: https://extensions.blender.org/add-ons/io-scene-owm/

### 순서

1. 맵 이름을 확인한다.
   `ext\overtools\DataTool.exe "C:\Program Files (x86)\Overwatch" list-maps`
   게임 경로는 Battle.net 에 설정된 설치 위치로 바꾼다.
2. 맵을 뽑는다.
   `ext\overtools\DataTool.exe "<게임 경로>" extract-maps out\ow_raw "<맵 이름>"`
   텍스처 형식을 고르는 옵션(png 로 변환 등)은 `DataTool.exe --help` 에서 확인한다. dds 로 나오면 Pillow 로 png 로 바꾼다.
3. Blender 배치 스크립트 `tools/ow_owmap_to_obj.py` 를 새로 만든다. 하는 일:
   - io_scene_owm 으로 `.owmap` 을 불러온다. 애드온의 import 오퍼레이터 이름은 설치한 뒤 확인한다.
   - 인스턴스와 링크된 오브젝트를 실제 메쉬로 만든다(`make_single_user`, apply transforms).
   - 각 재질에서 디퓨즈(알베도) 텍스처 하나만 골라 png 로 `textures/` 에 복사한다.
   - OBJ 로 내보낸다(Y 위쪽, 미터). 오버워치 단위는 이미 미터에 가깝다.
   - 결과는 `out/ow_<맵>/` 에 쓴다.
4. `render_lol_shots.py` 에 `ow_<맵>` 설정을 추가해서 스크린샷을 찍고, 사람이 보고 맞는지 확인한다.
   잘 나오면 `out/ow_<맵>/` 을 `Cube/Cube/assets/rooms/12/raw/ow_<맵>/` 로 복사한다(두 번째 맵은 `19`).
5. 숫자를 확인한다: 삼각형 수, 재질 수, 텍스처 누락 수, 전체 크기(bbox, m). 그런 다음 `tools/` 스크립트만 커밋한다.

### 주의

- 맵 하나에 스카이박스, 원경, 효과 메쉬가 섞여 나온다. 원경과 하늘은 따로 빼거나 이름으로 걸러서, 플레이 구역만 남긴 OBJ 를 따로 만든다.
- 결과 OBJ 가 수백 MB 로 커지면 텍스처를 1024px 로 줄인다(`MAX_TEX`). 정점 좌표는 소수 4자리면 충분하다.
- 브랜치·커밋 규칙은 `AGENTS.md` 를 따른다. 새 main 에서 `room/12-overwatch` 같은 이름으로 브랜치를 만든다.

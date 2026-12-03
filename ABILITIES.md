# 능력 만들기 (능력 모듈)

능력(변신)은 8개다. **능력 하나 = 파일 하나** (`Cube/Cube/abilities/ability_N.cpp`, N = 1~8).
능력을 만들 때는 그 파일만 고친다. 다른 사람이 다른 능력을 동시에 만들어도 머지 충돌이 나지 않는다.

```
Cube/Cube/abilities/ability_1.cpp   캡틴 아메리카 (완성된 예시)
Cube/Cube/abilities/ability_1.h     캡틴 상태를 테스트가 보려고 여는 헤더 (다른 능력은 필요 없음)
Cube/Cube/abilities/ability_2.cpp   빈 틀 (2~8 모두 같은 틀)
...
Cube/Cube/abilities/ability_8.cpp
```

- `abilities/*.cpp` 는 `Cube.vcxproj` 에 와일드카드로 들어 있다. **파일을 폴더에 넣기만 하면 빌드된다.**
  Visual Studio 의 "추가 → 새 항목"을 쓰면 vcxproj 가 바뀌어 충돌이 나므로 쓰지 않는다.
- 능력 번호 N 은 인벤토리 휠 칸, 디버그 키 F N 과 같다. 내부 아이템 번호는 N-1 (`transformItem`).

## 바뀌는 키 5개

| 키 | 기본 플레이어 (능력 칸이 nullptr 일 때) | 능력이 가져가면 |
|---|---|---|
| 좌클 `lmb` | 사격 | 사격 없음, 이 능력 기능 |
| 우클 `rmb` | 웹스윙 | 웹스윙 없음, 이 능력 기능 |
| Q `q` | 없음 | 이 능력 기능 |
| E `e` | 없음 | 이 능력 기능 |
| Shift `shift` | 불릿타임 | 불릿타임 없음, 이 능력 기능 (또는 `sprintSlide = true` 로 달리기 + 착지 슬라이드) |

나머지 키(WASD, Space, Ctrl, R, F, C, Z, Tab)는 능력과 상관없이 늘 같다.
쓰지 않는 키는 nullptr 로 두면 기본 동작이 그대로 남는다.

## 기획서 → 코드

Codex 쪽 기획은 이 표를 채워서 주면 된다. 그 줄의 함수만 만들면 끝난다.

```
능력 N: <이름 (대문자 영문)>
좌클 : ...            → keyLmb()  / d.lmb
우클 : ...            → keyRmb()  / d.rmb
Q    : ... (쿨 n초)   → keyQ()    / d.q
E    : ... (쿨 n초)   → keyE()    / d.e
Shift: ...            → keyShift() / d.shift  (또는 d.sprintSlide = true)
```

"누르고 있는 동안" 기능(가드, 차지, 연사)은 누른 순간 함수에서 시작하고, `tick(dt)` 에서
`abilityHeld(AK_RMB)` 처럼 아직 누르고 있는지 본다. 뗀 순간이 필요하면 `d.release`.

## AbilityDef 칸 (cube.h)

| 칸 | 언제 불리나 |
|---|---|
| `id, name, help` | 번호(1~8), HUD 이름(대문자 영문), 장착 직후 도움말(`\n` 으로 두 줄까지) |
| `ready` | true 여야 랜덤 인카운터로 나온다. 만드는 중엔 false 로 두고 F1~F8 로 받아서 시험 |
| `lmb, rmb, q, e, shift` | 키를 누른 순간 |
| `release(k)` | 가져간 키를 뗀 순간 |
| `sprintSlide` | Shift = 달리기 + 착지 슬라이드 (캡틴과 같은 이동) |
| `update(dt)` | 장착 중 매 프레임 (플레이어 시간, 불릿타임에 덜 느려짐) |
| `equip, unequip` | 장착할 때, 해제(Z)하거나 다른 능력으로 바꿀 때 |
| `enterRoom` | 장착 중 다른 방으로 갈 때 (던진 물건 회수 등) |
| `reset` | 새 판 시작 (장착 여부와 상관없이) |
| `onHit(incoming, b)` | 맞기 직전. true 면 피해 없음. `b` = 날아온 총알(되쏘기 가능), 근접이면 nullptr |
| `moveMul()` | 이동 속도 배율 (가드 중 느려짐 등) |
| `drawWorld()` | 월드에 그리기 (그림자 패스에서도 불린다, `shadowPass`) |
| `drawHand(invView, bobX, bobY)` | 1인칭 손 (기본 총 대신) |
| `drawEffects()` | 반투명 패스 (불투명 다음, 블렌딩 켜짐·깊이 쓰기 꺼짐). 가산 파티클. 자기 셰이더를 쓰면 프로그램·`glBlendFunc(GL_SRC_ALPHA, GL_ONE)` 을 되돌린다 |
| `drawHud(b, w, h)` | HUD. Shift 를 가져가면 화면 아래 불릿타임 게이지 자리를 써도 된다 |

## 쓸 수 있는 것 (cube.h)

- 적: `enemies` (`e.pos`, `e.alive`, `e.spawnT >= 0.5f` 일 때만 맞힘), `damageEnemy(e, 피해, 방향)`, `killEnemy(e, 방향)`
- 판정: `segHitsCylinder`(선분-적), `segmentBlocked`(벽에 막히나), `segAABB`, `groundHeightAt`
- 플레이어: `player`, `eyePosition()`, `forwardDir()`, `player.yaw`, `player.vel`
- 효과: `spawnSparks(위치, 색, 개수, 속도)`, `bannerText`/`bannerT` (화면 가운데 글씨)
- 그리기: `drawMesh(cubeMesh, 행렬, Material)`, `drawPart`, `TRS(위치, 크기)`, `orientTo(방향)`, `loadModel`/`drawModel`
- HUD: `drawText`, `drawTextCentered`, `textWidth`, `b.rect`, `b.tri` (글꼴은 대문자 영문·숫자만)

## 규칙

- 능력의 상태(쿨타임, 던진 물체 등)는 **그 파일 안 `static` 변수**로 둔다. 다른 파일에서 볼 필요가 없게.
- 공용 파일(`cube.h`, `game.cpp`, `render.cpp`, `hud.cpp`, `main.cpp`, `transform.cpp`)을 고쳐야 하면
  꼭 필요한 만큼만, 커밋 메시지에 "공용 파일 수정"이라고 적는다. 새 훅이 필요하면 `AbilityDef` 에 칸을 추가하는 쪽으로.
- 함수 이름 `update`, `reset` 같은 흔한 이름은 공용 함수와 겹칠 수 있다. 틀은 `tick` 을 쓴다.

## 캐릭터 에셋 (게임에서 뽑은 모델)

엔진에는 뼈대 애니메이션이 없다. 1인칭 손·무기는 원작 애니메이션 클립의 한 순간으로 **굳힌 모델**을 부위·재질별로 굽고,
흔들림·반동·재장전·던지기 움직임은 능력 코드가 행렬로 붙인다. 원본(`assets/characters/<캐릭터>/raw/`)은 git 에 없다.

능력 2 트레이서 (오버워치):

```
원본   raw/ow_tracer/anim/tracer_1p.glb (뼈대+클립, tools/ow_anim_to_glb.py)  +  raw/ow_tracer/tracer_1p.obj·.mtl·textures/ (tools/ow_hero_export.py)
굽기   python -E tools/ow_viewmodel_bake.py <raw>/ow_tracer/anim/tracer_1p.glb --clip 000000000071 --time 0            --obj <raw>/ow_tracer/tracer_1p.obj --out Cube/Cube/assets/characters/tracer --name tracer
       (--list: 클립마다 길이·총구 위치·움직임. 000000000071 = 대기 자세)
게임   assets/characters/tracer/tracer_<l|r>_<arm|gun|gun_glow|lens|trim|trim_glow>.mesh + _color.jpg/_orm.jpg/_normal.png (약 3.5MB)
코드   abilities/ability_2.cpp drawHand → loadModel(…, pinned) / drawModel. 좌표가 카메라 기준이라 invView 에 바로 곱한다.
       굽기가 찍는 pivot(총구·손목)을 코드 상수 MUZZLE·WRIST 로 옮긴다
```

- 텍스처: GLB 재질 그림과 같은 원본 재질(.mtl)의 알베도·`_n` 노멀을 쓰고, 쓰는 UV 범위만 잘라 1024(노멀 512) 이하로 줄인다.
  원본 `_pbr` 은 채널 뜻을 몰라 쓰지 않는다(ORM 상수). 알베도 알파도 버린다.
- 발광: 셰이더에 발광 텍스처 칸이 없어서, `_e` 가 밝은 삼각형을 `*_glow` 모델로 떼어 발광 재질로 그린다 (총의 청록 띠).
  팔의 `_e` 는 갈색 옷감을 덮고 있어 불빛이 아니므로 떼지 않는다 (`GLOW_PARTS`).
- 소리는 엔진에 재생 기능이 없어 쓰지 않는다.

## 확인

- 빌드: Release x64 (`Cube/Cube.slnx`)
- 게임 안: F1~F8 로 능력 N 을 휠에 넣고 C 로 장착, Z 로 해제
- 자동 테스트: `Cube/Cube` 폴더에서 `x64\Release\Cube.exe --shot` → 마지막에 `[test] done`, `FAIL` 없음

## 능력 3 겐지: 원작 에셋 파이프라인

원본 → 굽기 → 게임 파일 → 코드. 원본은 git 에 없고, 굽은 결과만 커밋한다.

| 단계 | 무엇 |
|---|---|
| 원본 | `out/ow_genji/` (메인 체크아웃, git 제외): `anim/genji_1p.glb`(1인칭 팔 + 무기 + 클립), `textures/`(알베도, `_n` 노멀, `_e` 발광 마스크) |
| 굽기 | `python -E tools/bake_genji.py [원본 폴더]` — 자세·부위 표는 파일 맨 위 상수 (`POSES`, `PARTS`) |
| 게임 파일 | `Cube/Cube/assets/characters/genji/` 약 7.8MB |
| 코드 | `abilities/ability_3.cpp` 의 `models()`, `drawHand`, `drawWorld` |

- 엔진에 뼈대 애니메이션이 없어서 `tools/ow_glb_pose.py` 가 GLB 클립 한 순간의 자세로 스키닝을 굳힌다.
  자세 5개: `idle`(수리검 대기), `deflect`(칼 가로), `ult`(용검 대기), `swing_a`·`swing_b`(용검 베기 시작·가운데).
  클립 이름이 GUID 라 `python -E tools/ow_glb_pose.py <glb>` 로 손목 위치를 찍어서 골랐다.
- 던지기·베기·튕겨내기 움직임은 코드가 자세를 바꾸고 변환(밀기·회전)을 붙인다.
- 부위(재질) 하나 = 텍스처 한 벌 (`arms`, `blade`, `star`). 자세마다 메쉬만 `<자세>_<부위>.mesh` 로 두고 `ability_3.cpp` 가
  직접 읽어 `<부위>` 모델의 텍스처를 빌린다 (`<부위>.mesh` 는 삼각형 하나짜리 자리표시).
- 발광: `_e` 마스크가 켜진 삼각형을 `<부위>_glow` 로 떼어 내고, 마스크를 색 텍스처로 써서 초록 발광 재질(`glowSkin`)로 그린다.
- 날아가는 수리검 = `shot_star` (손에 든 수리검을 원점 중심, 판이 눕게).
- 원본 `_pbr` 채널 뜻을 확인하지 않아 ORM 은 부위마다 상수. 알베도에 다른 채널을 곱하지 않는다.
- 칼집(재질 2)과 작은 장식(재질 0)은 칼과 겹쳐 보일 수 있어 뺐다. 소리는 엔진에 재생 기능이 없어 없다.

## 원작 에셋 파이프라인 — 4 스티브 (마인크래프트)

```
원본 (git 밖)  out/mc_assets/<그룹>/models/*.obj + textures/*.png  (tools/mc_assets_collect.py, mc_bedrock_geo_to_obj.py 결과)
굽기          python tools/bake_mc_obj.py --src <out/mc_assets 경로>     (만들 목록은 스크립트 맨 위 JOBS 표)
게임 파일      Cube/Cube/assets/characters/steve/<이름>.mesh + _color.jpg(속은 PNG, 무손실) + _orm.jpg + _normal.png
코드          abilities/ability_4.cpp: loadModel(..., pinned) → 색 텍스처를 GL_NEAREST 로 바꿔 픽셀 그대로 → drawModel
```

- 굽기 도구는 OBJ 면을 **텍셀 한 칸 = 사각형 하나**로 잘라, 투명 텍셀(알파 < 128)은 버리고 UV 는 텍셀 가운데에 둔다.
  그래서 셰이더에 알파 버림이 없어도 아이템 스프라이트·겉옷 층의 빈 칸이 뚫리고, nearest 로 봐도 가장자리가 번지지 않는다.
- 몸(철 골렘, 스티브 팔)은 뼈 그룹(`g`)마다 따로 `.mesh` 를 만들고 원점을 그 뼈의 피벗(`*_bones.json`)에 둔다.
  엔진에 뼈대 애니메이션이 없으므로 코드가 부위마다 피벗에서 회전시켜 움직인다.
- 단위는 원작 그대로 1 블록 = 1 m, 앞 = -Z. 아이템(검·활·사과·화살·TNT)은 상자 가운데를 원점에.

## 능력 6 야스오: 원작 에셋 파이프라인

```
원본 (git 제외)                      굽기                              게임 파일 (커밋)                              코드 (ability_6.cpp)
out/lol_yasuo/weapon/yasuo_sword.*   python tools/yasuo_bake.py        assets/characters/yasuo/yasuo_sword.mesh      drawHand: loadModel(..., "yasuo_sword", true) + drawModel
out/lol_yasuo/vfx/meshes/*.obj        (고를 파일은 스크립트 상수 표)    assets/characters/yasuo/vfx/*.mesh            drawEffects: 자체 가산 셰이더 (FX_VS/FX_FS)
out/lol_yasuo/vfx/textures/*.png                                       assets/characters/yasuo/vfx/*.png             loadTexture2D
```

- 원본은 `tools/lol_champ_export.py`·`tools/weapon_from_obj.py` 결과(메인 체크아웃 `out/lol_yasuo/`). 다른 곳이면 `python tools/yasuo_bake.py <원본 폴더>`.
- 검: 손잡이 가운데 원점, 날 끝 +Y. 손 공간에서 `SWORD_SCALE` 0.5 배, 휘두르기·찌르기·돌진은 `drawHand` 의 변환. 전신 모델·뼈대는 쓰지 않는다.
- 효과는 공용 훅 `AbilityDef::drawEffects` (render.cpp `drawTransparent`, 불투명 다음·깊이 쓰기 없음)에서 `GL_ONE, GL_ONE` 가산으로 그린다.

| 기술 | 원작 메쉬 | 원작 텍스처 |
|---|---|---|
| 좌클 베기 | `Yasuo_basic_attack_mesh_01` (호) | `Yasuo_Basic_attack_trail`, 맞은 자리 `Yasuo_base_Q_wind_hit_flash` |
| E 찌르기 / 충전된 칼날 | 사각형 줄기 | `Yasuo_Q_sword` |
| E 3타 회오리 | `yasuo_base_e_big_tonado_shape` 6겹 깔때기 | `Yasuo_base_Q_tonado_wind_cas`, `Yasuo_base_E_tonado`, `Yasuo_Q_tornado_blast` |
| 우클 바람 장막 | `yasuo_w_windwall_mesh`, `_behind_mesh` | `Yasuo_W_windwall_main_02`, `Yasuo_w_wind_wall_mult`, 바닥 `Yasuo_base_W_windwall_groud_crack_alpha` |
| Shift 돌진 | `yasuo_base_e_dash_afterimage` (잔상) | `Yasuo_base_E_dash_afterimage`, `Yasuo_base_E_dash_white`, `Yasuo_E_dash_flash` |
| Q 공중 연속 베기 | `Yasuo_base_R_sword_wind2` 3줄 | `Yasuo_base_r_wind_blast`, `Yasuo_Base_R_land_exp_ring`, `Yasuo_base_R_hit_flash_tar_2` |

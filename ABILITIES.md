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

## 확인

- 빌드: Release x64 (`Cube/Cube.slnx`)
- 게임 안: F1~F8 로 능력 N 을 휠에 넣고 C 로 장착, Z 로 해제
- 자동 테스트: `Cube/Cube` 폴더에서 `x64\Release\Cube.exe --shot` → 마지막에 `[test] done`, `FAIL` 없음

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

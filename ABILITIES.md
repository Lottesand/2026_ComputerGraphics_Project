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

## 능력 3 겐지: 원작 에셋 파이프라인

원본 → 굽기 → 게임 파일 → 코드. 원본은 git 에 없고, 굽은 결과만 커밋한다.

| 단계 | 무엇 |
|---|---|
| 원본 | `out/ow_genji/` (메인 체크아웃, git 제외): `anim/genji_1p.glb`(1인칭 팔 + 무기 + 클립 129개), `textures/`(알베도, `_n` 노멀, `_e` 발광 마스크) |
| 굽기 | `python -E tools/bake_genji.py [원본 폴더]` — 부위·클립 표는 파일 맨 위 상수 (`PARTS`, `CLIPS`) |
| 게임 파일 | `Cube/Cube/assets/characters/genji/` 약 5.1MB |
| 코드 | `abilities/ability_3.cpp`: `assets()` 읽기, `advanceAnimation` 클립 상태, `samplePalette`·`skin` CPU 스키닝, `drawHand`, `drawWorld` |

- 1인칭 손은 원작 뼈대 애니메이션을 그대로 튼다. 엔진에 스키닝이 없어 `ability_3.cpp` 가 매 프레임 CPU 로 정점을 섞어 올린다
  (팔 1.7만 정점). 클립은 30fps 로 구워 프레임 사이를 보간하고, 클립을 바꿀 때는 뼈 행렬을 0.12초 섞는다.
- 뼈 행렬은 굽을 때 카메라 공간으로 바꿔 둔다 (OW 카메라 +z 앞 → OpenGL -z 앞, y 축 180°). 코드는 시점 행렬만 곱한다.
- 클립 이름이 GUID 라 손목·손가락 궤적(`python -E tools/ow_glb_pose.py <glb>`)과 클립에 붙은 소리로 역할을 골랐다:
  대기 2439, 좌클 242E, 우클 3645, 튕겨내기 342C → 3576 → 3555, 용검 뽑기 33F1, 용검 대기 124B, 베기 1259 / 125C 번갈아, 질풍참 249F.
- 무기는 원작처럼 상태마다 켜고 끈다: 수리검(대기·던지기), 와키자시(튕겨내기·질풍참), 용검(궁극기). 원본 엔티티 연결로 확인:
  용검 = 모델 DA9D, 와키자시 = DAA1 (`Deflect-*` 엔티티), 수리검 = DA9E (`Shuriken-5400`).
- 부위(재질) 하나 = 텍스처 한 벌 (`arms`, `blade`, `trim`, `waki`, `star`). `<부위>.mesh` 는 삼각형 하나짜리 자리표시 (loadModel 이 텍스처를 읽게).
- 발광: `_e` 마스크가 켜진 삼각형을 `<부위>_glow` 로 떼어 내고, 마스크를 색 텍스처로 써서 초록 발광 재질(`glowSkin`)로 그린다.
- 날아가는 수리검 = `shot_star` (판이 날아가는 방향을 마주 보게, 그 축으로 돈다).
- 원본 `_pbr` 채널 뜻을 확인하지 않아 ORM 은 부위마다 상수. 알베도에 다른 채널을 곱하지 않는다.

### 원작 이펙트 (VFX): 원본에 없음

`out/ow_genji_raw` (DataTool `extract-unlocks "Genji|skin=Overwatch"`, `out/ow_genji_skin.log`) 를 확인했다.
- 모든 `.owanim` 이 가리키는 `Models\<모델>\AnimationEffects\<GUID>\<GUID>.oweffect` 가 **하나도 없다**. 효과 정의(언제·어디에 무엇을 띄우나)가 빠졌다.
- `Effects/*.00D` 92개 폴더에는 소리(ogg)만 있다.
- 이펙트용으로 보이는 메쉬는 있다 (`out/ow_genji/models/`): `0EE9` (3.5×4.9×40.7m, 엔티티 12D5·1331, 룩 3개), `29DC` (0.47×0.59×0.23m, 엔티티 1207·1208·120E·120F),
  판 모양 `197B`, `3159`, `327C`, `1BAC` 등. 어느 기술의 것인지, 타이밍·UV 흐름·색 변화가 `.oweffect` 에 있어서 지금은 쓸 수 없다.
- 궤적·베기 호·튕겨내기 빛 같은 파티클은 DataTool 이 내보내지 않는다 (raw/README.txt).
- 필요한 것: DataTool 로 `.oweffect` 까지 나오게 다시 뽑기 (`DataTool.exe --help extract-unlocks` 에서 효과 출력 옵션 확인), 파티클은 다른 도구가 있어야 한다.
- 그래서 원작 이펙트는 아직 하나도 안 썼다. 새로 지어내지도 않았다. 이식 전부터 있던 질풍참 초록 띠와 불꽃(`spawnSparks`)만 남아 있다.

### 소리 (공용 소리 모듈이 쓸 목록)

경로 앞부분 `A` = `out/ow_genji_raw/Heroes/Genji/Skin/Overwatch/Overwatch/Models/00000000DBA6.00C/AnimationEffects`.
폴더 하나에 같은 소리의 변형 여러 개가 있다 (원작은 무작위로 하나).

| 순간 | 1P 클립 | 소리 폴더 | 개수 | 확실성 |
|---|---|---|---|---|
| 용검 뽑기 (Q) 외침 | 33F1 | `A/0000000033F1/Sounds/0000000016DC.02C/` | 31 | 클립에 붙어 있음 |
| 용검 뽑기 칼 소리 | 33F1 | `A/0000000033F1/Sounds/000000002D92.02C/` | 6 | 클립에 붙어 있음 |
| 질풍참 (Shift) 칼 뽑기·베기 | 249F | `A/00000000249F/Sounds/000000002D90.02C/`, `.../000000002D92.02C/` | 9, 6 | 클립에 붙어 있음 |
| 튕겨내기 끝 (칼 넣기) | 3555 | `A/000000003555/Sounds/000000002D90.02C/`, `.../00000000FF84.02C/` | 9, 8 | 클립에 붙어 있음 |
| 궁극기 외침 (음성) | — | `out/ow_genji_raw/HeroVoice/Genji/Ultimate/` | | 음성 분류 이름 |
| 수리검 던지기, 부채꼴 | 242E, 3645 | 클립에 소리 없음. `…/Overwatch/Effects/*.00D/Sounds/` 92개 중 하나 | | `.oweffect` 없어 특정 불가 |
| 튕겨내기 시작·막기 | 342C, 3576 | 클립에 소리 없음. 같은 `Effects/*.00D` 중 하나 | | 특정 불가 |
| 용검 베기 | 1259, 125C | 클립에 소리 없음. 같은 `Effects/*.00D` 중 하나 | | 특정 불가 |

쓰지 않은 클립에 붙은 소리 (참고): 33F4 `16D2`(44), 24A2·24A3·344C·344D `2D10`(10), 3631·34D2·366D `2D90`·`2D92`.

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
- 펄스 폭탄(Q): 원작 투사체 모델 `0000000160BB` (원본 엔티티 `000000000045` 의 모델) →
  `python -E tools/ow_viewmodel_bake.py - --model <raw>/ow_tracer/models/0000000160BB.obj --out Cube/Cube/assets/characters/tracer --name tracer_bomb`
  → `tracer_bomb_body` + `_body_glow` (약 0.5MB). 던지는 동안 오른손에도 든다. OBJ UV 는 1-v 로 뒤집어야 GLB 와 맞는다 (권총으로 확인, 99% 일치).
- 원본에 없는 것: **파티클 이펙트 정의(.oweffect)** 는 DataTool 2.25 가 이름만 남기고 파일을 쓰지 않는다 (`out/ow_tracer_raw` 에 0개,
  `extract-unlocks`/`extract-abilities` 에 이펙트 옵션 없음). 그래서 점멸 잔상·역행 궤적·폭탄 폭발 파티클은 어떤 텍스처·메쉬를
  어떻게 움직이는지 모른다. 이펙트용 카드·플립북 텍스처(Models/0F5B, 0801 등 628장)는 있지만 어느 능력 것인지 정할 근거가 없어 쓰지 않았다.
  점멸·역행 화면 연출(시야 넓힘·조임, 청록 번쩍임, 파란 색조, 역행 중 경로 되짚기·무적)은 원작에서도 화면 셰이더·게임 로직이라 코드로 했다.
  폭발 고리·불꽃은 원래 코드(상자) 그대로다.

### 트레이서 소리 (연결됨, `assets/sounds/tracer/`)

`python -E tools/sound_convert.py tracer` 로 만든다 (모노, 효과음 원래 레이트 / 보이스 22kHz, 72개 3.6MB). 고를 파일은 `sound_convert.py` 의 `TR`·`TRACER_VO` 표.
보이스는 한국어판 `out/ow_voice_ko_tracer/HeroVoice/트레이서/<상황>/` 에서 파일 이름의 대사로 골랐다.
`ability_2.cpp` 의 `say()` 가 한 번에 한 대사만 낸다 (2.6초 잠금, 궁극기·역행·폭탄 처치·죽음은 끊고 들어감).

| 순간 | 효과음 | 보이스 (확률) |
|---|---|---|
| 장착 | — | `vo_hello` 2줄 (항상) |
| 사격 (두 발마다) | `fire` 4개 (음높이 ±6%) | — |
| 재장전 | `reload_a` → `reload_b` (0.4초) → `reload_c` (0.75초) | — |
| 점멸 | `blink` 2개 | `vo_blink` 7줄 (35%) |
| 시간 역행 | `recall` | `vo_recall` 7줄 (70%) |
| 펄스 폭탄 던지기 | `throw` 3개 | `ult` 6줄 (항상) |
| 폭탄 붙음 | `bomb_fuse` 3개 (3D) | 적에 붙으면 `vo_stuck` 6줄 (80%) |
| 폭발 | `boom` 2개 (3D) | 처치가 나면 `vo_bombkill` 4줄 |
| 처치 | — | `vo_kill` 9줄 (40%), 4초 안 3킬이면 `vo_multi` 3줄 |
| 피격 | — | `vo_pain` 4개 (60%, 4초 쿨다운, 역행 중 제외) |
| 죽음 | — | `vo_death` 3개 (항상) |

아래는 효과음 원본을 고를 때 쓴 근거표다.

경로 기준 `out/ow_tracer_raw/Heroes/Tracer/Skin/Overwatch/Overwatch/` (3인칭 이펙트 소리는 `assets/characters/tracer/raw/sounds/gameplay_3p/` 에도 같은 폴더로 있다).
파일 이름이 GUID 뿐이다. **확실** = 원본 구조상 그 대상에 묶여 있음, **추정** = 클립 움직임·길이로 짐작 (들어서 확인 필요).
한 폴더(`Sounds/<소리>/`)의 여러 .ogg 는 같은 소리의 무작위 변형이다.

| 순간 | 경로 | 근거 |
|---|---|---|
| 폭탄 붙기·삑삑·폭발 | `Entities/000000000045.003/Effects/{000000000153,00000000016E,000000006F29}.00D/Sounds/*/` | **확실**: 폭탄 투사체 엔티티(모델 160BB)의 이펙트. 셋 중 어느 것이 폭발인지는 모름 (6F29 = 4.2초 한 개, 016E = 1.1초 변형 7~9개, 0153 = 1~6초 83개) |
| 재장전 | `Models/00000000D868.00C/AnimationEffects/000000000065/Sounds/*/` | **추정**: 1인칭 클립 0065 (1.03초, 양손이 같이 움직임). 3인칭 클립 0115·011A·0192 에도 같은 꼴 묶음(FEA/FEB/FEC) |
| 폭탄 던지기 | `Models/00000000D868.00C/AnimationEffects/0000000001BC/Sounds/0000000010A6.02C/` | **추정**: 1인칭 클립 01BC (0.73초, 오른손만 크게 움직임) |
| 근접 공격 | `Models/00000000D868.00C/AnimationEffects/000000002517/Sounds/00000000334D.02C/` | **추정**: 1인칭 클립 2517 (왼손만 움직임, 변형 25개) |
| 꺼내기(장착) | `Models/00000000D868.00C/AnimationEffects/000000000070/Sounds/*/` | **추정**: 1인칭 클립 0070 (총을 아래에서 올리는 자세로 시작) |
| 사격 | `Entities/Gameplay3P/Effects/{000000000079,00000000007A,00000000007B}.00D/Sounds/*/` | **추정**: 쌍둥이 이펙트 셋, 짧은 변형이 많음 (0.16~1.2초) |
| 점멸 | `Entities/Gameplay3P/Effects/{000000000088,000000000089,00000000008A}.00D/Sounds/*/` | **추정**: 점멸 충전 3칸과 같은 쌍둥이 셋, 0.7초 |
| 시간 역행 | `Entities/Gameplay3P/Effects/000000000094.00D/Sounds/000000000FF3.02C/` | **추정**: 한 개짜리 1.58초 (역행 1.25초 + 꼬리) |

어느 이펙트가 어느 능력인지 확실히 하려면 능력 상태 스크립트(statescript)가 필요한데 DataTool 이 뽑지 않는다.
`ext/overtools/DataTool.exe <게임 폴더> extract-unlocks <out> "Tracer|skin=Overwatch"` 를 다시 돌려도 같은 결과이고,
현재 판(2.25)에는 .oweffect·파티클을 쓰는 옵션이 없다 (`DataTool.exe --help extract-unlocks` 로 확인).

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
- 칼집(재질 2)과 작은 장식(재질 0)은 칼과 겹쳐 보일 수 있어 뺐다.

### 원작 이펙트 (VFX): 원본에 없음

`out/ow_genji_raw` (DataTool `extract-unlocks "Genji|skin=Overwatch"`, `out/ow_genji_skin.log`) 를 확인했다.
- 모든 `.owanim` 이 가리키는 `Models\<모델>\AnimationEffects\<GUID>\<GUID>.oweffect` 가 **하나도 없다**. 효과 정의(언제·어디에 무엇을 띄우나)가 빠졌다.
- `Effects/*.00D` 92개 폴더에는 소리(ogg)만 있다.
- 이펙트용으로 보이는 메쉬는 있다 (`out/ow_genji/models/`): `0EE9` (3.5×4.9×40.7m, 엔티티 12D5·1331, 룩 3개), `29DC` (0.47×0.59×0.23m, 엔티티 1207·1208·120E·120F),
  판 모양 `197B`, `3159`, `327C`, `1BAC` 등. 어느 기술의 것인지, 타이밍·UV 흐름·색 변화가 `.oweffect` 에 있어서 지금은 쓸 수 없다.
- 궤적·베기 호·튕겨내기 빛 같은 파티클은 DataTool 이 내보내지 않는다 (raw/README.txt).
- 필요한 것: DataTool 로 `.oweffect` 까지 나오게 다시 뽑기 (`DataTool.exe --help extract-unlocks` 에서 효과 출력 옵션 확인), 파티클은 다른 도구가 있어야 한다.
- 그래서 원작 이펙트는 아직 하나도 안 썼다. 새로 지어내지도 않았다. 이식 전부터 있던 질풍참 초록 띠와 불꽃(`spawnSparks`)만 남아 있다.

### 소리 (연결됨, 오버워치 한국어판)

변환: `python -E tools/sound_convert.py genji` (표의 genji 줄). 결과 `Cube/Cube/assets/sounds/genji/` 24개 1.1MB.
대사 원본 `out/ow_voice_ko_genji/HeroVoice/겐지/<상황>/` (파일 이름이 대사), 효과음 원본 `out/ow_unlock_ko_genji/.../Models/00000000DBA6.00C/AnimationEffects/<1P 클립>/Sounds/`.
대사는 한 번에 하나 (`say`: 말하는 중이면 버림, 궁극기 외침만 `sayWhenFree` 로 끝나길 기다림).

| 순간 | 소리 이름 | 원본 | 대사 |
|---|---|---|---|
| 장착 (C) | `genji/equip` | HeroChange/BB1D | 겐지가 함께한다. |
| 용검 (Q) 외침 | `genji/ult` | Ultimate/1FEDD | 龍神の剣をくらえ！(용신의 검을 받아라!) |
| 용검 뽑기 칼 소리 | `genji/draw` 1-3 | 클립 33F1 의 2D92 | |
| 용검 베기 (30%) | `genji/sword` 1-2 | Ultimate/63C24, 69811 | (칼싸움하는 소리) |
| 질풍참 (Shift) | `genji/dash` 1-3 | 클립 249F 의 2D90 (2D92 와 같은 파일) | |
| 튕겨내기 끝 | `genji/sheathe` 1-3 | 클립 3555 의 FF84 | |
| 처치 (35%) | `genji/kill` 1-6 | Elimination/62FCF, 62FDC, 62FF6, 6303A, BA02, BA93 | 나를 얕보면 곤란하다 / 간단하군. 나의 승리다 / 바람이 이끄는 대로 / 너는 여기서 끝이다 / 鎌鼬！(돌풍처럼 벤다!) / 風の如く！(바람처럼!) |
| 맞음 (40%) | `genji/pain` 1-3 | Pain/B9E4 외 | (신음) |
| 죽음 | `genji/death` 1-2 | Death/BA1B 외 | (죽어가는 소리) |

비어 있는 것: 수리검 던지기·부채꼴(클립 242E·3645), 튕겨내기 시작·막기(342C·3576), 용검 베기 칼 소리(1259·125C).
한국어 추출본도 1P 클립에 붙은 소리 목록이 영어판과 같고(20개 클립), 이 클립들에는 소리가 없다. 나머지 효과음은 `Effects/*.00D` 에 있지만
어느 효과인지 잇는 `.oweffect` 가 없어 고를 근거가 없다. 튕겨내기·질풍참 대사는 원작 HeroVoice 에 분류가 없다 (원작도 말하지 않음).
다른 스킨 대사(백호·오니·전귀·음양·사이버 등)는 넣지 않았다.

쓰지 않은 클립에 붙은 소리 (참고): 33F4 `16D2`(44), 24A2·24A3·344C·344D `2D10`(10), 3631·34D2·366D `2D90`·`2D92`.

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
- 손에 든 모습은 원작 1인칭 값 그대로 (1.21.1 jar 의 `models/item/generated·handheld·bow`, `block/block` 의 `display.firstperson_righthand`
  + ItemInHandRenderer 의 팔 위치·휘두르기·먹기·활 당기기 변환). 팔은 원작 빈손 팔 방향으로 그리고 주먹을 아이템 손잡이에 붙인다.
- TNT 폭발은 원작 `textures/particle/explosion_0~15` 를 굽은 평면 16장 (씨앗이 8 틱 동안 틱마다 퍼프 6개, 퍼프 수명 6~9 틱, 폭 4→2 m).
  터지기 전 5 틱마다 흰색 75% 깜박임, 마지막 10 틱에 30% 까지 부풂.

### 소리 (연결됨, `assets/sounds/steve/`, 원본 `out/mc_assets/`, 변환 `tools/sound_convert.py steve`)

음높이 흔들기는 원작 공식 `(rand - rand) * k + 1`. 변형이 여럿이면 `audio.cpp` 가 무작위 하나.

| 순간 | 엔진 이름 | 원본 (원작 이벤트) | 재생 |
|---|---|---|---|
| 검 빗맞음 / 맞힘 / 여럿 / 떨어지며 | `weak` / `strong` / `sweep` / `crit` | `diamond_sword/.../attack/weak·strong·sweep·crit*.ogg` | 2D |
| 활 당기기 | — | 원작 소리 없음 | — |
| 활 쏘기 | `bow` | `bow/sounds/random/bow.ogg` (entity.arrow.shoot) | 2D, 음높이 1/(r*0.4+1.2) + 당김*0.5 |
| 화살 꽂힘 (적·벽) | `bowhit` 1~4 | `bow/sounds/random/bowhit*.ogg` (entity.arrow.hit) | 3D, 1.2/(r*0.2+0.9) |
| 사과 씹기 (7 틱째부터 4 틱마다) | `eat` 1~3 | `golden_apple/sounds/random/eat*.ogg` | 2D, 볼륨 0.5/1, ±0.2 |
| 사과 다 먹음 | `burp` | `golden_apple/sounds/random/burp.ogg` | 2D, 0.5, 0.9~1 |
| TNT 놓기 | `place` 1~4 | `tnt/sounds/dig/grass*.ogg` (block.grass.place) | 3D, 음높이 0.8 |
| TNT 점화 | `fuse` | `tnt/sounds/random/fuse.ogg` (entity.tnt.primed) | 3D |
| TNT 폭발 | `explode` 1~4 | `tnt/sounds/random/explode*.ogg` (entity.generic.explode) | 3D, ±0.2 × 0.7 |
| 골렘 소환 | `golem_summon` + `golem_step` | `iron_golem/.../repair.ogg` + `walk*.ogg` (원작 전용 소리 없음, 쇠 소리로 대신) | 3D |
| 골렘 공격 | `golem_attack` + `golem_step` | `iron_golem/.../throw.ogg` (entity.iron_golem.attack) | 3D |
| 골렘 맞음 / 사라짐 | `golem_hurt` 1~4 / `golem_death` | `iron_golem/.../hit*.ogg` / `death.ogg` | 3D, ±0.2 |
| 플레이어 피격 | `hurt` 1~3 | `steve/sounds/damage/hit*.ogg` | 2D, ±0.2 (체력 줄면) |

HUD 글꼴이 대문자 영문·숫자뿐이라 한국어 이름은 아직 못 쓴다. `ko_kr.json` 은 jar 가 아니라 설치본 에셋 인덱스(`assets/indexes/17.json` → `minecraft/lang/ko_kr.json`)에 있으니 한글 글꼴이 생기면 거기서 가져올 것.

## 능력 6 야스오: 원작 에셋 파이프라인

```
원본 (git 제외, 메인 체크아웃 out/lol_yasuo/)       굽기                                 게임 파일 (커밋, assets/characters/yasuo/)   코드 (ability_6.cpp)
weapon/yasuo_sword.obj, yasuo_0.png                python tools/yasuo_bake.py           yasuo_sword.mesh + _color/_orm/_normal      drawHand: loadModel + drawModel
yasuo.skn / yasuo.skl / textures/yasuo_0.png        (손: 오른손·아래팔만 잘라 손잡이에 감음)  yasuo_hand.mesh + _color/_orm/_normal       drawHand: 검과 같은 행렬
Yasuo.wad.client → tools/lol_vfx_dump.py            (SYSTEMS 표의 시스템만)               vfx/yasuo_fx.txt, vfx/*.mesh, vfx/*.png      원작 파티클 재생기 (fxPlay)
  → vfx/vfx_defs.json, vfx/meshes, vfx/textures
sounds/Yasuo_Base_SFX_events.bnk, sounds/sfx/*.wem  python tools/lol_sound_map.py Yasuo  (소리는 아직 안 넣음, 아래 표)
```

- `tools/lol_vfx_dump.py Yasuo` 가 스킨 0 bin 과 연결된 bin(Multi_Skins) 의 `VfxSystemDefinitionData` 를 JSON 으로 풀고, 빠진 텍스처·메쉬를 뽑는다.
- `tools/yasuo_bake.py` 는 `SYSTEMS` 표(게임 이름 → 원작 시스템)의 방출기 값을 `vfx/yasuo_fx.txt` 에 한 줄씩 적는다 (형식은 ability_6.cpp 머리 주석).
  값을 고치고 싶으면 손으로 고치지 말고 스크립트를 다시 돌린다.
- 손: 원작 바인드 포즈에서 오른손·손가락·아래팔(가중치 0.5 이상)만 자르고, 손가락을 손잡이에 감고(65°/85°) 손목을 35° 꺾어 검 공간에 굽는다. 검과 같은 행렬(`HAND_YAW`)로 그린다.
- 효과는 공용 훅 `AbilityDef::drawEffects` (render.cpp `drawTransparent`) 에서, 검에 붙는 효과는 `drawHand` 에서 그린다.

| 게임 동작 | 원작 시스템 (yasuo_fx.txt 이름) | 놓는 곳 |
|---|---|---|
| 좌클 베기 (4타 순환) | `Yasuo_base_BA_trail_1~4` (slash1~4) | 플레이어 발, 수평 시선 |
| 베기 적중 | `Yasuo_base_BA_hit_tar_01~04` (slash_hit1~4) | 적 가운데 |
| E 찌르기 1·2타 | `Yasuo_Base_Q_WindStrike`, `Yasuo_Base_Q_windstrike_02` | 플레이어 발 |
| 찌르기 적중 | `Yasuo_Base_Q_hit_tar` | 적 발 |
| 회오리 준비 (2스택) | `Yasuo_Base_Q_wind_ready_buff` (원작 `Q3_Hand` 는 그릴 방출기가 없어 대신 씀) | 검 |
| E 3타 회오리 | `Yasuo_Base_Q_wind_mis` (붙잡아 따라 옮김) | 회오리 아래 바닥 |
| 회오리 적중 | `Yasuo_Base_Q_wind_hit_tar` | 적 발 |
| 우클 바람 장막 | `Yasuo_Base_W_windwall5` ×1.1, `Yasuo_Base_W_windwall_activate` | 장막 바닥 |
| 장막이 총알 막음 | `Yasuo_Base_W_windwall_big_impact` | 막은 점 |
| Shift 돌진 | `Yasuo_Base_E_Dash` (돌진 동안 따라 옮김), 적중 `Yasuo_Base_E_dash_hit` | 출발 → 도착 |
| Q 공중 연속 베기 | `Yasuo_Base_R_dash`, `Yasuo_base_R_slash_cas`, `Yasuo_Base_R_tar_imp_01`, 베기마다 `Yasuo_Base_R_impact_tar`, 마지막 `Yasuo_Base_R_land_tar`, 검에 `Yasuo_Base_R_SwordGlow` | |

원작 값을 그대로 쓰는 것: 텍스처, 메쉬, 방출 속도·한 발, 지연, 방출기·입자 수명, birthScale·scale 곡선, 회전·회전 속도,
속도·끌림·가속(월드·필드), 색·birthColor 곡선, 색 램프(particleColorTexture), 곱하기 텍스처와 그 흐름, UV 흐름·시작 오프셋,
방출 위치·오프셋 무작위 범위, 플립북(칸 수·프레임·속도·무작위 시작), 부착(bindWeight), pass 순서, blendMode.

맞추지 못했거나 가정한 것:
- 크기 단위: 원작 챔피언 키 235 단위 = 1.8 m 로 가정 (`LOL_TO_WORLD`). 장막만 판정 폭에 맞춰 1.1 배.
- blendMode 번호 뜻은 가정: 4·0 가산, 1·3 알파, 2 빼기 (`*_sub`·`shadow` 층). 빌보드 크기 = 반지름 (±scale).
- 빼고 그리지 않는 방출기 12개: 왜곡(distortion) 4, 알 수 없는 프리미티브(평타 피) 4, 원작에서 꺼진 것 1, 텍스처 없는 충격파 2, `texture_swap` 1.
- 무시하는 필드: colorLookUpTypeY, 궤도 속도, isDirectionOriented, 지면 레이어·투영, fresnel, 소프트 파티클, 부모 회전 따라가기.
- 붙잡은 재생(회오리·돌진·준비·검광)은 방출기 수명이 끝나면 되풀이한다. 원작은 미사일·버프 길이로 이어 준다.
- 붙는 뼈: 몸·적 뼈 대신 플레이어 발·적 가운데/발, 검 효과는 검 모델 공간. 1인칭이라 몸에 붙는 효과는 발 기준으로 놓는다.
- 손가락 감기·손목 꺾기는 애니메이션이 아니라 굽기 단계의 고정 회전이다.
- 검은 알파 마스크 텍스처 31장: RGB 가 거의 검고 알파만 모양인 텍스처는 가산으로 그리면 안 보인다. 알파 가중 밝기가
  `DARK_TEXTURE_LUM`(40) 미만이면 RGB 를 흰색으로 바꿔 색 곡선만 입힌다 (`uMask`, 알파 블렌드 1·3 은 그대로). 원작 데이터가 아니라 근사.
- 베기 호 앞쪽 돌리기: 원작 회전(XYZ 순서)으로 놓으면 베기(`slash*`, 적중 제외)·`r_cast` 메쉬 반이 플레이어 뒤를 향한다.
  메쉬의 x 축이 뒤(+z)로 가면 y 축으로 180° 돌린다 (`turnFront`).

1인칭 손 자리 (`ability_6.cpp` 위쪽 상수): `HAND_GRIP`(주먹 위치, 화면 오른쪽 아래), `BLADE_DIR`(날이 왼쪽 위로),
`FOREARM_DIR`(아래팔이 오른쪽 아래 화면 밖으로), `HAND_SCALE`. 베기는 주먹을 조금만 옮기고 화면 축으로 돌려 아래팔이 보이게 둔다.

화면 확인: `Cube/Cube` 에서 `..\x64\Release\Cube.exe --viewshot 6 <idle|lmb|rmb|q|e|e3|shift> <폴더>` →
능력 장착, 앞에 적 3 (움직이지 않음), 1 초 뒤 키를 누르고 0.1·0.2·0.35 초 뒤 `viewshot_6_<동작>_0~2.ppm` 저장 후 끝 (`tests.cpp` `viewshotStep`).

### 원작 효과음·한국어 보이스

`python tools/lol_sound_map.py Yasuo` (효과음) / `--vo` (한국어 보이스) 가 bin 의 이벤트 이름과 Wwise 은행을 맞춰
`out/lol_yasuo/sounds/sound_map.json`, `vo_ko_map.json` 을 만들고, `tools/sound_convert.py yasuo` 가 그 표(`map:` 원본)대로
`assets/sounds/yasuo/` 에 WAV 로 바꾼다 (효과음 44.1kHz, 보이스 22kHz, 모노).
보이스는 한국어 WAD(`Yasuo.ko_KR.wad.client`) 의 기본 스킨 은행 `yasuo_base_vo_events.bnk` 와 `vo_ko/b8d559972c5f56f2/` (기본 스킨 wpk).

게임에서 재생하는 것 (`ability_6.cpp`):

| 순간 | 효과음 | 보이스 (원작 이벤트, 변형 수) |
|---|---|---|
| 장착 | | `vo_equip` ← `Move2DStandard` (이동 명령 대사, 20개 중 6) |
| 좌클 베기 / 적중 | `attack` / `attack_hit` (적 위치 3D) | 30% `vo_attack` ← `YasuoBasicAttack_cast3D` (기합 4) |
| E 찌르기 1·2타 / 적중 | `q` / `q_hit` | `vo_qa` ← `YasuoQ1_cast3D` (4), `vo_qb` ← `YasuoQ2_cast3D` (2) |
| 2스택 (회오리 준비) | `q3_ready` | |
| E 3타 회오리 / 적중 | `q` + `q3_launch` / `q3_hit` | `vo_q3` ← `YasuoQ3Wrapper_cast3D` (2) |
| 우클 바람 장막 / 막음 | `w` / `w_hit` (막은 점 3D) | `vo_w` ← `YasuoW_cast3D` (3, bin 에 이름이 없어 해시로 찾음) |
| Shift 돌진 | `e` + `e_hit` | `vo_e` ← `YasuoEDash_cast3D` (4) |
| Q 공중 연속 베기 | `r` + `r_combo`, 마지막 베기 `r_land` | `vo_r` ← `YasuoR_cast3D` (3) |
| 적 처치 | | 35% `vo_kill` ← `Attack2DGeneral` (공격 명령 대사, 15개 중 6) |
| 죽음 | | `vo_death` ← `Death3D` (4) |

- 보이스는 한 번에 한 줄: 말하는 동안(그 파일 길이 + 0.15초) 새 대사는 건너뛴다. 변형은 무작위 하나.
- 원작 기본 스킨 은행엔 **처치·피격 대사가 없다** (이벤트 29개: 이동·공격 명령, 스킬, 평타 기합, 죽음, 농담·도발·웃음, 첫 만남). 처치는 공격 명령 대사로 대신, 피격은 넣지 않았다.

원작 효과음 이벤트 전체 (경로는 `out/lol_yasuo/sounds/` 기준, 이벤트 이름 앞 `Play_sfx_Yasuo_` 는 줄임):

| 기술 | 원작 이벤트 | 파일 |
|---|---|---|
| 평타 휘두름 | `YasuoBasicAttack_OnCast` (2~6 도 있음) | `sfx/3870801.wem`, `sfx/16490758.wem`, `sfx/53146187.wem`, `sfx/139461946.wem`, `sfx/334587674.wem`, `sfx/375158352.wem` |
| 평타 적중 | `YasuoBasicAttack_OnHit` (16개) | `sfx/136033610.wem`, `sfx/268183591.wem`, `sfx/274810394.wem`, `sfx/316775153.wem`, `sfx/406877763.wem`, `sfx/421782670.wem`, `sfx/422527362.wem`, `sfx/563957907.wem`, … (sound_map.json) |
| 치명타 휘두름·적중 | `YasuoCritAttack_OnCast` / `_OnHit` | `sfx/210432626.wem`, `sfx/311993855.wem`, `sfx/489598087.wem`, `sfx/550992090.wem` / `sfx/639754685.wem`, `sfx/681417778.wem`, `sfx/829935143.wem`, `sfx/1066891347.wem` |
| Q 베기 (1·2·3타 공통) | `YasuoQW_OnCast`, `YasuoQ2_OnCast`, `YasuoQ3W_OnCast` | `sfx/40323603.wem`, `sfx/179472225.wem`, `sfx/201613502.wem`, `sfx/341735549.wem`, `sfx/792958081.wem` |
| Q 적중 | `YasuoQ_hit` | `sfx/5144442.wem`, `sfx/50008070.wem`, `sfx/72091670.wem`, `sfx/73914012.wem` |
| Q 2스택 (회오리 준비) | `YasuoQW_buffactivate`, `YasuoQ3W_OnBuffActivate` / 끝 `_OnBuffDeactivate` | `sfx/676623010.wem`, `sfx/294804316.wem`, `sfx/844394267.wem` / `sfx/37847536.wem`, `sfx/145990103.wem`, `sfx/568575597.wem`, `sfx/649224946.wem` |
| Q 회오리 날림 | `YasuoQ3W_missilelaunch` | `sfx/122167141.wem`, `sfx/706858599.wem`, `sfx/931892081.wem` |
| Q 회오리 적중 | `YasuoQ3W_hit` | `sfx/51421876.wem`, `sfx/153026395.wem`, `sfx/270102972.wem` |
| W 바람 장막 시전 | `YasuoWMovingWall_OnCast`, `YasuoWindWallBuff_missilecast` | `sfx/86902261.wem`, `sfx/530452173.wem`, `sfx/777197246.wem`, `sfx/800477876.wem` / `sfx/261475262.wem`, `sfx/487345676.wem`, `sfx/663920909.wem`, `sfx/678986111.wem`, `sfx/761313841.wem`, `sfx/800947086.wem` |
| W 장막 유지 | `YasuoWMovingWall_buffactivate` | `sfx/635296455.wem` |
| W 투사체 막음 | `YasuoWMovingWall_hit` | `sfx/104069209.wem`, `sfx/732394805.wem`, `sfx/835030654.wem`, `sfx/975342771.wem` |
| E 돌진 | `YasuoDashWrapper_cast` | `sfx/124809428.wem`, `sfx/452488687.wem`, `sfx/591673493.wem`, `sfx/950142591.wem` |
| E 돌진 적중 | `YasuoDashWrapper_hit` | `sfx/44870897.wem`, `sfx/160836289.wem`, `sfx/327728017.wem`, `sfx/521954670.wem` |
| E+Q 회전 베기 적중 | `YasuoEQComboSoundHit_OnBuffActivate` | `sfx/342139670.wem`, `sfx/426690287.wem`, `sfx/558685910.wem` |
| R 시전 | `YasuoRDummySpell_OnCast` | `sfx/35601773.wem`, `sfx/291879118.wem`, `sfx/631005646.wem` |
| R 연속 베기 | `YasuoRKnockUpCombo_OnBuffActivate` | `sfx/98633466.wem`, `sfx/219493840.wem`, `sfx/306007610.wem`, `sfx/372517854.wem` |
| R 내려찍기 | `YasuoRKnockUpCombo_hit_land` | `sfx/547998393.wem`, `sfx/826044039.wem`, `sfx/866036652.wem`, `sfx/996382666.wem` |

이벤트 이름 앞의 `Play_sfx_Yasuo_` 는 줄였다. 게임 Q 는 원작 R, 게임 E 는 원작 Q, Shift 는 원작 E 에 해당한다.

## 소리 (공용, `audio.cpp`)

XAudio2 (Windows 기본, 외부 라이브러리 없음). 파일은 `Cube/Cube/assets/sounds/<그룹>/<이름>.wav` 하나뿐 (PCM 16bit, 모노).
그룹 = 능력 이름 소문자 (`tracer`, `genji`, `steve`, `yasuo` ...). 처음 부를 때 읽어 메모리에 둔다. 동시에 64개.

```cpp
playSound("steve/sweep");                         // 2D: 내 무기·UI. 볼륨 1, 피치 1
playSound("tracer/blink", 0.7f, 1.1f);            // 볼륨, 피치(재생 속도 0.25~4)
playSoundAt("steve/explode", pos);                // 3D: 거리 감쇠(6m 까지 그대로, 140m 에서 0) + 카메라 기준 좌우
playSoundAt("yasuo/q_hit", e.pos, 1.0f, 1.0f, 60.0f);   // 마지막 = 들리는 최대 거리
int h = loopSound("yasuo/w", 0.5f);               // 반복. 0 이면 실패(파일 없음)
int h2 = loopSoundAt("steve/fuse", tntPos);       // 3D 반복. moveSound(h2, 새위치) 로 따라가게
setSoundVolume(h, 0.3f);  stopSound(h);           // 0 을 넘겨도 안전
preloadSound("genji/ult");                        // 선택: 첫 재생 때 디스크 읽기를 미리 (onEquip 등에서)
```

- **변형 무작위**: `sweep.wav` 가 없고 `sweep1.wav`, `sweep2.wav` ... 가 있으면 `playSound("steve/sweep")` 가 그중 하나를 고른다.
- 파일이 없으면 콘솔에 `[audio] 소리 없음: ...` 한 번 찍고 조용히 넘어간다 (게임은 안 멈춘다).
- 볼륨: ESC 설정 창 `SOUND VOLUME` (`gfx.volume`, settings.ini `volume`). `--shot`·`--bench`·`--tour`·`--loadtime` 은 소리를 켜지 않는다.
- 매 프레임 `updateAudio` 가 3D 소리의 좌우·거리를 카메라(`eyePosition()`, `sceneVP`)로 다시 맞춘다.
- 능력을 바꾸거나 해제할 때 반복 소리는 직접 `stopSound` 할 것 (`onUnequip`).

### 원본 → WAV 변환 (`tools/sound_convert.py`)

디코더는 메인 체크아웃의 `ext/vgmstream/vgmstream-cli.exe` (마크 .ogg, 오버워치 .ogg, 롤 Wwise .wem 모두). 원본은 메인 체크아웃 `out/` (저장소에 없음).
worktree 에서 돌려도 메인 체크아웃의 `ext/`, `out/` 을 알아서 찾는다.

1. 스크립트 맨 위 `SOUNDS` 표에 한 줄 추가: `("그룹", "이름", "원본", 옵션)`.
   - 원본: `out/` 기준 glob (`"mc_assets/steve/sounds/step/stone*.ogg"`). 여러 개 맞으면 변형 1..N (옵션 `n` 개까지).
   - 롤: `"lol:lol_yasuo/sounds/Yasuo_Base_SFX_events.bnk:Play_sfx_Yasuo_YasuoQW_OnCast"` (Wwise 이벤트 이름 → .wem 자동).
   - 옵션: `max` 최대 초(뒤를 잘라 페이드), `n` 변형 수, `rate` 22050/44100 (기본 44100, 대사는 `VO` = 22050), `gain`, `norm=False`.
2. `python -E tools/sound_convert.py 그룹` → 그 그룹만 다시 만든다 (같은 이름의 옛 변형 파일은 지운다). 앞 무음 자르기, -1 dBFS 정규화.
3. 소리 고르기 도구:
   - `--list` 표와 원본 개수.
   - `--scan out/ow_tracer_raw` 폴더별 개수·길이. **오버워치 효과음은 파일 이름이 해시**라 이걸로 후보 폴더를 찾고,
     `--audition <폴더> <저장소 밖 출력 폴더>` 로 전부 WAV(길이가 이름 앞에 붙음)로 풀어 들어 보고 고른다. 대사(`HeroVoice/...`)는 파일 이름에 대사가 있다.
   - `--lol-events out/lol_yasuo/sounds/Yasuo_Base_SFX_events.bnk` 이벤트 이름 → .wem 목록 (이름은 FNV 해시를 추측해 맞춘다. 못 맞춘 건 `?`).

지금 들어 있는 소리: 능력별 목록과 원본 경로는 `tools/sound_convert.py` 의 `SOUNDS` 표 (트레이서·겐지는 한국어판 대사, 스티브는 효과음만, 야스오는 한국어 대사 + 효과음).
트레이서 총소리, 겐지 수리검·질풍참 같은 오버워치 효과음은 아직 없다 (위 `--audition` 으로 골라 추가).

**용량 기준**: 효과음 한 개 1.5초 이하(44.1kHz 모노 ≈ 130 KB), 대사 2.5초 이하(22kHz), 변형은 4개까지, 능력 하나에 1 MB 안쪽.

확인: `Cube/Cube` 에서 `x64\Release\Cube.exe --soundtest` (창 없이 대표 소리 8개 → 40개 동시 → 왼쪽에서 오른쪽으로 움직이는 3D 반복, 끝에 `[soundtest] done`).
`--soundtest steve/sweep yasuo/q` 처럼 이름을 주면 그것만 차례로.

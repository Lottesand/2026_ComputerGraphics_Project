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

### 트레이서 소리 (공용 소리 모듈이 생기면 연결)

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

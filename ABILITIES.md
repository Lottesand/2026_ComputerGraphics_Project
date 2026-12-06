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

`python -E tools/sound_convert.py tracer` 로 만든다 (모노, 효과음 원래 레이트 / 보이스·폭발 22kHz, 82개 3.8MB). 고를 파일은 `sound_convert.py` 의 `TR`·`TRACER_VO` 표.
보이스는 한국어판 `out/ow_voice_ko_tracer/HeroVoice/트레이서/<상황>/` 에서 파일 이름의 대사로 골랐다.
`ability_2.cpp` 의 `say()` 가 한 번에 한 대사만 낸다 (2.6초 잠금, 궁극기·역행·폭탄 처치·죽음은 끊고 들어감).
크기: WAV 는 최고점만 맞춰져 있어, 300ms 최대 RMS 를 재서 코드 상수(`VOL_*`)로 맞췄다. 대사 약 -17dB, 한 번 나는 효과음은 그보다 약 6dB 아래,
연사는 겹당 약 -30dB. 대사가 나오는 동안 효과음은 0.6배로 줄인다.

| 순간 | 효과음 | 보이스 (확률) |
|---|---|---|
| 장착 | — | `vo_hello` 2줄 (항상) |
| 사격 (두 발마다) | `fire` 6개 + `fire_hi` 4개 + `fire_lo` 4개 동시 (음높이 ±6%) | — |
| 재장전 | `reload_a` → `reload_b` (0.4초) → `reload_c` (0.75초) | — |
| 점멸 | `blink` 3개 | `vo_blink` 7줄 (35%) |
| 시간 역행 | `recall` | `vo_recall` 7줄 (70%) |
| 펄스 폭탄 던지기 | `throw` 3개 | `ult` 6줄 (항상) |
| 폭탄 붙음 | `bomb_fuse` 3개 (3D) | 적에 붙으면 `vo_stuck` 6줄 (80%) |
| 폭발 | `boom` 1개 (3D) | 처치가 나면 `vo_bombkill` 4줄 |
| 처치 | — | `vo_kill` 9줄 (40%), 4초 안 3킬이면 `vo_multi` 3줄 |
| 피격 | — | `vo_pain` 4개 (60%, 4초 쿨다운, 역행 중 제외) |
| 죽음 | — | `vo_death` 3개 (항상) |

#### 효과음 근거 (2차: 파형을 숫자로 재서 다시 고름)

경로 기준 `out/ow_unlock_ko_tracer/Heroes/트레이서/Skin/오버워치/오버워치/` (영어판 `out/ow_tracer_raw/...` 와 같은 파일, 엔티티 하나는 이름이 "펄스 쌍권총-5448").
파일 이름이 GUID 뿐이고 능력↔이펙트 표(statescript)는 DataTool 이 뽑지 않는다. 그래서 묶인 곳(엔티티·클립) + 파형으로 골랐다.
잰 값: 길이, 피크 시각, 앞 50ms 세기/최대(공격), 중심주파수, 250Hz 아래 비율(저역). 측정 스크립트는 저장소 밖(세션 메모).

| 순간 | 고른 소리 | 잰 값 | 근거 | 1차와 차이 |
|---|---|---|---|---|
| 사격 | `Entities/Gameplay3P/Effects/000000000633.00D/Sounds/000000005D75.02C/` 안에서 세 무리를 골라 동시에: 중음 몸통 2B27D1 등 6개, 고음 2B27CC 등 4개, 저음 2B27CD 등 4개 | 각 0.15~0.23초, 공격 0.97, 중심 각각 약 2.7kHz / 4.5kHz / 110Hz | **추정(강함)**: 한 폴더에 0.2초짜리 짧은 소리 133개 — 초당 20발 쏘는 무기의 한 발 변형. 띠가 셋으로 뚜렷이 나뉘어 한 발을 세 겹으로 쌓는 구조로 봄. 같은 이펙트의 06D24(2.4초 108개)는 꼬리라 뺌 | 1차 0079/FDC 는 1.1초, 중심 300Hz, 공격 0.10 — 길고 낮고 느린 소리라 연사에 안 맞았다 |
| 점멸 | 0088/0089/008A `.00D` 의 FE1·FDF·FE0 폴더에서 바로 터지는 AAD49·AADA2·AAD41 | 0.65초, 시작 0.01~0.04초, 중심 3~14kHz, 저역 0 | **추정**: 점멸 3칸과 같은 쌍둥이 이펙트 셋, 높은 쉭 | 1차는 세 폴더가 같이 가진 AA823(0.36초 늦게 부풀어 오름)을 `blink1` 로 써서 소리가 늦게 났다 |
| 시간 역행 | `Gameplay3P/Effects/000000000094.00D/Sounds/000000000FF3.02C/` | 1.58초 내내 고른 세기, 중심 5.8kHz + 저역 0.55 | **추정**: 역행 1.25초에 맞는 길이의 넓은 대역 쉬익 | 같음 |
| 폭탄 던지기 | `Models/00000000D868.00C/AnimationEffects/0000000001BC/Sounds/0000000010A6.02C/` | 0.6초, 0.17초에 피크, 중심 2.7kHz | **추정**: 1인칭 클립 01BC(오른손만 크게 움직임)에 붙은 휙 | 같음 |
| 폭탄 붙음(삑삑) | `Entities/000000000045.003/Effects/00000000016E.00D/Sounds/0000000018AF.02C/` | 1.1초, 0.9초에 피크로 점점 커짐 | **확실**(폭탄 엔티티 0045) + 1초 뇌관과 길이가 맞음 | 같음 |
| 폭발 | `Entities/000000000045.003/Effects/000000006F29.00D/Sounds/00000000DCB4.02C/` (3초로 자름) | 4.2초, 0.01초에 바로 최대, 천천히 줄어듦, 저역 0.78 | **확실**(폭탄 엔티티 0045) + 폭발 꼴 (바로 터지고 길고 낮음) | 1차 0153/6040 은 0.2초에 걸쳐 부풀어 오르는 웅웅(중심 86Hz)이라 폭발 타격감이 없었다 |
| 재장전 | `Models/00000000D868.00C/AnimationEffects/000000000065/Sounds/{FE7,FE8,FE9}.02C/` | FE7 0.3초 고음 딸깍, FE8 0.8초 덜컥, FE9 0.4초 바로 딸깍 | **추정**: 1인칭 클립 0065 (1.03초, 양손). 같은 클립에 1105·1680·168E 도 붙어 있음 (안 씀) | 같음 |

남은 의심: 0633 세 겹이 펄스 권총인지 이펙트 표 없이 확정할 수 없다 (다른 후보 0512 = 0.12~0.26초 고음 딸깍 5개).
`ext/overtools/DataTool.exe <게임 폴더> extract-unlocks <out> "Tracer|skin=Overwatch"` 를 다시 돌려도 같은 결과이고,
현재 판(2.25)에는 .oweffect·statescript 를 쓰는 옵션이 없다 (`DataTool.exe --help extract-unlocks` 로 확인).

### 트레이서 이펙트 (VFX): .00D 를 직접 읽어 원작 텍스처·메쉬 연결

DataTool 2.25 는 이펙트(.00D)를 파일로 쓰는 모드·옵션이 없다 (`DataTool.exe --help`, 모드 38개, `extract-*` 공통 플래그 확인.
`extract-unlocks ... --raw` 는 "Cannot access a closed Stream" 으로 죽는다). 대신 같은 폴더의 DLL(TankLib·DataTool)로 저장소를 열어
청크를 읽는 작은 C# 도구를 만들었다: `tools/ow_fx_dump/` (`dotnet build -c Release` 후 `ext/overtools` 의 DLL·`Static`·keyring 을 출력 폴더에 복사).

```
dotnet tools/ow_fx_dump/bin/Release/net10.0/fxdump.dll 000000000153.00D     # 입자(ECPR)→메쉬, 셰이더(ECSS)→재질 008→재질 데이터 0B3→텍스처 004
python -E tools/ow_fx_bake.py                                               # 고른 텍스처·메쉬 → assets/characters/tracer/fx/ (171KB)
```

| 이펙트 | 묶인 곳 (확실) | 원작 구성 (.00D 청크) | 게임에서 |
|---|---|---|---|
| 0153 폭발 | 폭탄 엔티티 0045 | 고리 메쉬 D8EE·D8F1 + 띠 F7D8, 구 DBF + 흰색, 카드 0F5B + 빛 210FD·빛 기둥 20995·전기 1D113(8칸)·연기 2097D(32칸)·파란 불꽃 2097E(32칸)·섬광 183A7, 소리 603F·6040 | `drawBlastFx`: 층 전부 (구·고리 두 겹·빛·기둥·섬광 줄기 4·전기 3·불꽃 6·연기 5), 1.3초 |
| 016E 붙음 | 폭탄 엔티티 0045 | 카드 + 빛 210FD·기둥 20995·섬광 183A7, 구 A1A(흰색)·085B, 소리 18AF 등 | `drawFuseFx`: 빛·기둥 + 박자마다 퍼지는 고리 (고리 메쉬는 0153 것) |
| 0171 리본 | 폭탄 자식 엔티티 0164 | 리본 렌더러 075D + 흰색 1298 | `drawTrailFx`: 날아온 길 14점 띠 |

- 입자 값(수명·크기·색 곡선)은 TankLib 이 풀지 못한다(EELB·ECAM·ECGP 등 청크가 null). 그래서 **층 구성·텍스처·메쉬는 원작, 움직임·시간은 코드**.
- 이름이 해시인 텍스처(예 0000333E74A4)는 추출본에 없어 뺐다 (모든 재질에 붙는 같은 슬롯 = 엔진이 만드는 것으로 보임).
- 가까이서 터지면 화면을 하얗게 덮어서 층 세기를 눈과의 거리로 줄인다 (2m 에서 약 0.3배).

**못 찾은 것 (코드로 만듦)**
- 점멸·역행 원작 이펙트: 0088/0089/008A·0094 는 소리 하나뿐(.00D 안에 입자 없음). Gameplay3P 이펙트 87개를 모두 읽었지만
  점멸·역행에 묶였다고 할 근거(엔티티 연결)가 있는 입자 이펙트가 없다 (능력→이펙트 표 = statescript 를 DataTool·TankLib 이 안 연다).
  → 점멸 잔상(`drawStreakFx`, 빛 줄기 + 빛 4개)·역행 궤적(`drawRewindFx`)은 폭탄 텍스처(빛·섬광·흰색)를 빌려 코드로 그린다.
- 화면 연출(`drawScreenFx`, 원작은 화면 셰이더): 점멸 = 청록 번쩍임 + 가운데로 몰리는 빛 줄기 28개 + 시야 +16°,
  역행 = 파란 색조 + 가장자리 어둡게 + 위로 흐르는 되감기 띠 + 거꾸로 1.5바퀴 도는 시계 바늘.
- 시계 소리: 트레이서 소리 349 폴더를 세기 주기(80~600ms 반복)로 찾았지만 뚜렷한 똑딱(상관 0.55 이하)이 없고 역행에 묶인 것도 없어 넣지 않았다.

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
| 게임 파일 | `Cube/Cube/assets/characters/genji/` 약 6.2MB |
| 코드 | `abilities/ability_3.cpp`: `assets()` 읽기, `advanceAnimation` 클립 상태, `samplePalette`·`skin` CPU 스키닝, `drawHand`, `drawWorld` |

- 1인칭 손은 원작 뼈대 애니메이션을 그대로 튼다. 엔진에 스키닝이 없어 `ability_3.cpp` 가 매 프레임 CPU 로 정점을 섞어 올린다
  (팔 1.7만 정점). 클립은 30fps 로 구워 프레임 사이를 보간하고, 클립을 바꿀 때는 뼈 행렬을 0.12초 섞는다.
- 뼈 행렬은 굽을 때 카메라 공간으로 바꿔 둔다 (OW 카메라 +z 앞 → OpenGL -z 앞, y 축 180°). 코드는 시점 행렬만 곱한다.
- 클립 이름이 GUID 라 손목·칼끝·수리검 궤적과 클립에 붙은 소리로 역할을 골랐다. 아래 "겐지 1인칭 클립 분류" 표.
  `CLIPS` 한 줄에 조각 여러 개를 이어 붙일 수 있고(이음매 4프레임 섞음) 배속을 줄 수 있다.
- 던지기: 원작 클립(242E)은 손목을 3cm 만 튕겨서, 한 발마다 클립을 처음부터 다시 틀고(섞는 시간 0.03초) 손을 0.035초에 앞으로 10cm·가운데로 3.5cm·위로 2.5cm
  내던졌다가 0.16초에 돌아오는 변환을 더한다 (`THROW_*` 상수, 연사 중에는 앞에 머문다). 손목을 크게 꺾으면 카메라 뒤 위팔이 화면에 들어와서 꺾기는 0.12rad 만.
  이 내던지는 동작은 원작에 없는 우리 것이다. 손은 x·y 만 1.15배 (`VIEW_SCALE`, 손만 좁은 화각으로 그리는 셈) 하고 2cm 올리고 5cm 앞으로 옮겼다.
- 2단 점프·벽 타기 (원작 겐지 패시브, `ability_3.cpp` 안에서 플레이어 속도만 바꾼다. 공용 이동 코드는 안 고침):
  공중에서 Space 한 번 더 = 2단 점프 (클립 3B75, 소리 16D2 + 30% 신음). 공중에서 벽을 보고 W 를 누르고 있으면 초속 7m 로 1.6초까지 오른다
  (`CLIMB_*`, 가슴 높이에서 몸 앞 0.35m 안에 막힌 곳이나 방 경계가 있으면 벽). 꼭대기를 넘으면 위·앞으로 튀어 올라선다. 땅에 닿으면 다시 탈 수 있다.
  클립: 붙을 때 33F1 앞부분 → 33F1 뒷부분 반복(손이 번갈아 짚음) → 떨어지면 33F3 (용검 중이면 363E). 손 짚는 소리 16DC 를 0.17초마다. 용검 뽑기 중 0.55초까지는 베기를 받지 않는다 (칼이 아직 어깨 뒤).
- 무기는 원작처럼 상태마다 켜고 끈다: 수리검(대기·던지기), 와키자시(튕겨내기·질풍참), 용검(궁극기). 원본 엔티티 연결로 확인:
  용검 = 모델 DA9D, 와키자시 = DAA1 (`Deflect-*` 엔티티), 수리검 = DA9E (`Shuriken-5400`).
- 부위(재질) 하나 = 텍스처 한 벌 (`arms`, `blade`, `trim`, `waki`, `star`). `<부위>.mesh` 는 삼각형 하나짜리 자리표시 (loadModel 이 텍스처를 읽게).
- 발광: `_e` 마스크가 켜진 삼각형을 `<부위>_glow` 로 떼어 내고, 마스크를 색 텍스처로 써서 초록 발광 재질(`glowSkin`)로 그린다.
- 날아가는 수리검 = `shot_star` (판이 날아가는 방향을 마주 보게, 그 축으로 돈다).
- 원본 `_pbr` 채널 뜻을 확인하지 않아 ORM 은 부위마다 상수. 알베도에 다른 채널을 곱하지 않는다.
- 칼집(재질 2)과 작은 장식(재질 0)은 칼과 겹쳐 보일 수 있어 뺐다.

### 겐지 1인칭 클립 분류

1P 클립 129개를 프레임마다 카메라 공간(OpenGL, 미터, x 오른쪽 y 위 -z 앞)으로 찍었다.
R/L = 오른손/왼손 손목, 칼 = 용검 메쉬 가운데, 칼끝 = 손에서 가장 먼 용검 정점, ★ = 손에 든 수리검 가운데.
수리검 대기 자세는 R(-0.02,-0.22,-0.45), 왼손은 화면 밖 L(-0.50,-0.56,+0.03). 용검 대기 자세는 R(+0.26,-0.02,-0.35) L(+0.35,-0.04,-0.53), 칼(+0.28,+0.07,-0.60).

| 분류 | 클립 (길이) | 궤적 (숫자) | 붙은 소리 | 게임에서 |
|---|---|---|---|---|
| 수리검 대기 | 2439 (0.5초) | 거의 정지 | | `idle` |
| 던지기 (좌클) | 242E (0.27초) | 대기에서 손목 튕김: ★ 0.07초에 y -0.16→-0.19 (3cm) 후 복귀. 손가락 4cm | 없음 | `throw`, 한 발마다 처음부터 |
| 던지기 (우클) | 3645 (0.27초) | 같은 꼴, ★ 8cm (y -0.16→-0.24), 손가락 8cm | 없음 | `fan` |
| 던지기 끝 | 242F, 3646 (0.47초) | 위 둘의 마무리 (2cm) | | 안 씀 |
| **용검 뽑기** | **12E6 (2.03초)** | 0초 R(+0.25,+0.01,-0.46) 칼끝 z +0.92 (**어깨 뒤**) → 0.42초 칼끝 +0.41 → 0.59초 칼끝 -0.01 → 0.76초 R(+0.35,-0.59,-1.77) 칼끝 -0.47 (**앞으로 뽑아 내림**) → 0.85~1.5초 칼을 돌림 → 2.03초 용검 대기 | 없음 | `ult_draw` (1.4배속) |
| 용검 넣기 | 34A2 (2.03초) | 용검 대기 → 0.85초 R z -1.74 앞으로 내밀기 → 1.52초 R(+0.26,+0.03,-0.42) 칼 z -0.25→+0.07 (어깨 뒤로) → 수리검 손 근처 | 없음 | `ult_end` (1.4배속) |
| 용검 대기 | 124B (0.07초), 1251·1252·13F5·364A·364B | 정지 / 작은 흔들림 | | `ult_idle` |
| 용검 베기 준비 | 1256 (0.37초) | 용검 대기 → R(+0.32,-0.04,-0.24) 칼을 몸쪽으로 당김 | | 안 씀 |
| 용검 베기 왼쪽 | 1257 (2.03초) | 0.17초에 R(-0.41,-0.27,-0.74) 왼쪽으로 벰 → 1.86초까지 멈춤 | 5DA7 | `swing_a` = 1257 0~0.3초 + 1259 |
| 용검 베기 오른쪽 | 125A (2.03초) | 0.17초에 R(+0.71,-0.40,-0.52) 오른쪽으로 벰 → 멈춤 | 5DA6 | `swing_b` = 125A 0~0.3초 + 125C |
| 베기 복귀 | 1259 / 125C (0.53초), 3B52 | 왼쪽 / 오른쪽 끝 → 용검 대기 | | 위에 이어 붙임 |
| 질풍참 (수리검) | 249F (0.53초) | 대기 → 0.13초 L(+0.15,-0.13,-0.68) 와키자시 앞 → 0.31초 R(+0.55,-0.42) → 대기 | 2D90, 2D92 | `dash` |
| 질풍참 (용검) | 34D2 (1.03초) | 용검 대기 → 0.17초 R(-0.41,-0.22,-0.73) 왼쪽으로 → 용검 대기 | 2D90, 2D92 | `dash_blade` |
| 근접 공격 | 2434 (0.77초), 83CB+83CA | R(+0.24)→(+0.37,-0.43), 칼 0.13초에 앞(+0.37,-0.12,-0.51) → 칼집 | 0829 (짧은 휘익) | 안 씀 (게임에 근접 없음) |
| 튕겨내기 | 342C → 3576(반복)·359D·359E·364D·364E → 3555 | L(+0.15,-0.27,-0.48) 와키자시를 가로로 앞(+0.02,-0.22,-0.57) | 3555: 2D90, FF84 | `deflect_in`, `deflect`, `deflect_out` |
| 튕겨내기 맞음 | 24A2·24A3·344C·344D (0.37초) | 튕겨내기 자세에서 왼손만 크게 (R 은 안 움직임 = 부분 클립) | 2D10 (쇳소리) | 소리만 씀 (부분 클립이라 동작은 안 씀) |
| 튕겨내기 → 용검 | 3631 / 3632 | 튕겨내기 자세 ↔ 용검 대기 | 3631: 2D90 | 안 씀 |
| **벽 타기** | **33F1 (1.07초)** → 33F3 | 33F1: 대기 → 손이 번갈아 위를 짚는다 (R 0.38초 y +0.01, L 0.53초 +0.02, R 0.69초 +0.02, L 0.91초 +0.06). 33F3: 대기로 | 33F1: 16DC (31개 짧은 손 짚는 소리 묶음), 2D92 | `climb_in` (0~0.46초), `climb` (0.46~1.07초 반복), `climb_out`. 전에 용검 뽑기로 잘못 썼다 |
| 공중 자세? | 33F2 (0.7초) | 두 손이 함께 화면 아래·뒤로 (z +0.40). 프레임 사이에 손이 1m 넘게 튄다 (1인칭용 아님) | | 안 씀 |
| 벽 타기 (용검) | 363D → 363E | 용검 대기에서 같은 꼴 | | 363E 만 `climb_out_b` |
| **2단 점프** | **3B75 (1.03초)** | 대기 자세에서 시작: 0.07초에 R 이 y -0.22 → -0.37 로 확 내려가고 몸이 기울었다(칼 끝 y +0.97) 0.9초에 대기로 돌아옴 | | `jump2` |
| 점프 (다른 자세) | 33F4 (0.33초) | 두 손이 함께(좌우 대칭, 대기와 다른 자세에서 시작) y -0.37 → 0.14초 +0.09 → -0.52. 대기에서 틀면 손이 튀어서 2단 점프에서 뺐다 | 16D2 (44개 묶음, 점프 소리로 씀) | 안 씀 |
| 턱 오르기 | 0957 → 0959 → 0958, 3DC8 → 3DC9 → 3DCA | R 이 y +0.9 ~ +1.6 까지 위로 | 930F (213Hz 낮은 쿵) | 안 씀 |
| 손 내밀고 멈춤 | 243B → 244F, 2478 | R 앞으로 (+0.39,-0.14,-0.48) / (+0.17,-0.12,-0.59) 멈췄다 복귀 | 5DAB, 5DAA, 2D8D | 안 씀 (용도 모름) |
| 그 밖 | 2436·B8CE·BFDB (1.53초 손장난), 366D·3675 (끝 자세가 화면 밖인 용검 자세), 손이 화면 밖인 클립들 (y < -1.2 또는 x ±0.6) | | 2436: 91D6~91D9 | 안 씀 |

### 원작 이펙트 (VFX)

DataTool 은 효과 정의(`.oweffect`)를 파일로 쓰지 않는다 (`--raw` 계열 옵션과 상관없음, `extract-abilities` 는 아이콘뿐).
그래서 `tools/ow_effect_dump` (C#, `ext/overtools` 의 TACTLib·TankLib 를 쓴다) 로 게임 설치본에서 효과(08F)를 직접 꺼낸다.
애니메이션 원본(`.006`, DataTool `--raw-animations` 로 뽑은 `out/ow_genji_rawfx`)의 머리에 그 애니의 효과 번호가 있다 (애니 번호와 다르다).

| 애니 | 효과 | 내용 (시각은 클립 시작 기준) | 우리 쪽 |
|---|---|---|---|
| 용검 베기 1257 / 125A | 396 / 397 | 0~1초 파티클 2개, 파티클 메쉬 **2B80 / 2B9E** (85정점 반원 호, 3인칭 공간 어깨 높이), 머티리얼 4개, 소리 5DA7 / 5DA6 | 안 씀 (호를 얹었더니 과하다는 피드백으로 뺐다. 칼 궤적으로 바꿈) |
| 3인칭 질풍참 350F | 18C3 | 소리 2D3A·2D37·2D36 셋 다 0초. 그림 효과 없음 | 소리만 |
| 1인칭 질풍참 249F / 34D2 | CF9 / 1931 | 소리 2D92 (0초), 2D90 (0.133초). 그림 효과 없음 | |
| 튕겨내기 엔티티 | 2862 | 0~4초 파티클 2개 (1×1 판 **F5B**), 0.016초 소리 4887 (아직 안 뽑음) | 안 씀 (원판은 과하다는 피드백으로 뺐다. 소리만) |
| 튕겨내기 1인칭 342C / 3576, 끝 3555, 맞음 24A2 | 1875 / 18CD, 1893, CFD | 무기 표시 제어와 소리뿐 | |
| 용검 뽑기 12E6 | 없음 | | |

- 질풍참 초록 궤적과 용검 대기 빛은 애니 효과에 없다 (기술 로직 쪽 데이터라 못 읽음).
- 파티클의 움직임(퍼짐·색·크기 곡선)은 TankLib 이 해독하지 않는다. 메쉬와 시각만 원작이고, 움직임·색·밝기는 우리 디자인이다.

`ability_3.cpp` 의 효과 (자기 셰이더 `FX_VS/FX_FS` 하나, 더하기 섞기, 값은 파일 위 `TRAIL_*`, `DASH_TRAIL_*` 상수):

| 효과 | 그리는 곳 | 모양 |
|---|---|---|
| 칼 궤적 (용검 베기·질풍참) | 손 패스 (카메라 공간) | 스키닝된 칼(질풍참 수리검 자세는 와키자시)의 손잡이 30% 지점~칼끝을 매 프레임 기록해, 지난 0.12초를 곡선 띠로 잇는다. 칼끝 속도 14→26 m/s 에서 밝아져 휘두르는 순간만 보이고 들거나 거둘 땐 안 보인다. 칼끝·방금 지난 자리는 흰빛, 나머지는 초록, 오래될수록 제곱으로 사라짐 |
| 질풍참 지나온 띠 | 반투명 패스 (`drawEffects`) | 출발점~도착점 가슴 높이, 카메라를 마주 보는 띠, 0.5초에 사라짐 |
| 불꽃 | `spawnSparks` | 적에 맞은 자리·튕겨낸 총알 자리만 (휘두를 때 눈앞에 뿌리던 불꽃은 뺐다) |

뺀 것 (2026-12-04 피드백): 원작 호 메쉬 베기 호, 질풍참 시작 호, 속도선, 질풍참 화면 띠(`dashSlashTime`), 튕겨내기 원판·번쩍임.
"기존 이펙트 위에 얹지 말고 하나로" 라서 베기·질풍참 모두 칼 궤적 하나만 남겼다. 튕겨내기는 소리(시작·맞음)만.

참고 자료 (원작 화면에서 따른 것은 일반적 성질뿐: 궤적이 칼날을 따라가고, 초록이며, 휘두르는 순간에만 짧게 남는다. 모양·셰이더는 우리 것):
- 원작 1인칭 클립 자체 (`genji_anim.bin`): 칼끝 속도를 재어 궤적 길이·밝기 기준을 정했다. swing_a 최고 43 m/s (0.03~0.2초), swing_b 45 m/s, dash_blade 64 m/s, 거두는 손은 15 m/s 아래.
- [Overwatch Wiki — Genji](https://overwatch.fandom.com/wiki/Genji): 용검 지속·초당 약 1.4번 베기 (한 번 베기 ≈ 0.7초 안에 칼이 화면을 지나는 건 0.2초 남짓).
- [Overwatch Wiki — Deflect](https://overwatch.fandom.com/wiki/Deflect), [Blizzard 영웅 소개 — Genji](https://overwatch.blizzard.com/heroes/genji): 기술 설명과 영상 (용검 초록 궤적, 질풍참이 지나온 자리의 초록 선).
- 원작 효과 정의 (위 표, `tools/ow_effect_dump`): 1인칭 질풍참 효과(CF9/1931)는 소리뿐이라 화면 효과는 칼 궤적만 둔다.

### 1인칭 팔 잘린 끝

원작 1인칭 팔은 위팔 중간에서 잘려 있고, 우리 화면에서는 클립 몇 개에서 그 구멍이 화면 가장자리에 보였다.
- (튕겨내기 유지 소리 `deflect_loop`(효과 0511)는 피드백으로 뺐다. 시작 소리 2D98 과 맞음 소리만.)
- 처음엔 단면을 1.4m 곧게 늘렸는데 관이 화면을 가로지르고 눈 앞까지 와서 팔이 더 이상해 보였다 (피드백). 되돌렸다.
- 0.3m 늘리고 반구로 막아 봤더니, 늘린 관이 화면 아래 가운데에 굵게 보이고 텍스처가 줄무늬로 늘어졌다 (피드백). 그것도 뺐다.
- 지금: `bake_genji.py` 의 `extend_cuts` 가 위팔(ArmTwist_1·Clavicle 뼈) 쪽 열린 고리 8개를 2cm (`CUT_EXTEND`) 만 늘리고,
  반지름 0.35배 높이의 낮은 뚜껑(`CUT_CAP_HEIGHT`, `CUT_CAP_LAYERS`)으로 막는다. 구멍이 없으니 단면이 화면 구석에 스쳐도 막힌 소매 끝으로 보인다.
  대기 자세에서는 오른쪽 아래 가장자리(화면 x 0.6~0.73, y -0.83~-0.99)에 뚜껑이 조금 걸린다.
- 와키자시: 원본 칼날(0.57)이 튕겨내기 때 짧아 보여서, 굽기에서 코등이 뒤 칼날만 1.4배 (`WAKI_BLADE_SCALE`, `lengthen_blade`). 손잡이는 그대로.
- 팔 위치: `VIEW_OFFSET` = (0, +2cm, -5cm) — 2cm 올리고 5cm 앞으로 (피드백 "팔 살짝 앞으로").
- 곧게 늘리기만으로는 안 되는 이유 (가려짐까지 따진 검사): 0.7m 를 늘려도 용검 뽑기·베기·질풍참에서 구멍이 보였고, 앞으로 옮길수록 더 보였다.
  원작 화각 그대로(세로 70.5°, 손 1배)여도 용검 클립에서는 구멍이 화면에 들어온다.
- 확인: `python -E tools/genji_view_check.py [sx sy ox oy oz] [fov]` — 모든 클립·프레임에서, 카메라를 향한 단면 위 점으로 눈에서 광선을 쏴
  화면 안이면서 팔의 다른 삼각형에 가려지지 않은 점을 센다. 지금은 열린 단면이 0개라 PASS (fov 60·75·110).

### 소리 (연결됨, 오버워치 한국어판)

변환: `python -E tools/sound_convert.py genji` (표의 genji 줄). 결과 `Cube/Cube/assets/sounds/genji/` 53개 2.4MB.
대사 원본 `out/ow_voice_ko_genji/HeroVoice/겐지/<상황>/` (파일 이름이 대사), 효과음 원본 `out/ow_unlock_ko_genji/.../Models/00000000DBA6.00C/AnimationEffects/<1P 클립>/Sounds/`
(클립에 붙은 소리) 와 `.../Effects/<효과>.00D/Sounds/` (붙은 클립 없음).
대사는 한 번에 하나 (`say`: 말하는 중이면 버림, 궁극기 외침만 `sayWhenFree` 로 끝나길 기다림).

| 순간 | 소리 이름 | 원본 | 대사 |
|---|---|---|---|
| 장착 (C) | `genji/equip` | HeroChange/BB1D | 겐지가 함께한다. |
| 용검 (Q) 외침 (뽑는 순간, 하던 대사를 끊고) | `genji/ult` | Ultimate/1FEDD (2.7초, 250Hz 목소리) | 龍神の剣をくらえ！(용신의 검을 받아라!) |
| 수리검 한 발 (좌클 3번, 우클 1번) | `genji/throw` 1-4 | 효과 17E4 의 2D8E (17E5 의 32DB 와 같은 파일) | |
| 용검 뽑기 칼 소리 | `genji/draw` | 효과 5417 의 2D18 | |
| 용검 베기 왼쪽 / 오른쪽 | `genji/swing_a` 1-4, `genji/swing_b` 1-4 | 클립 1257 의 5DA7 / 125A 의 5DA6 | |
| 용검 베기 (30%) | `genji/sword` 1-2 | Ultimate/63C24, 69811 | (칼싸움하는 소리) |
| 질풍참 (Shift) 돌진 시작 | `genji/dash` | 3인칭 질풍참 클립 350F 의 2D36(A6D5): 0.31초, 0.12초에 정점인 11kHz 칼 울림 | |
| 질풍참 베기 (돌진 시작에 같이) | `genji/dash_slash` | 같은 클립의 2D37(A6D8) 앞 0.55초: 0.04초 첫 베기, 0.34초 (돌진 0.25초 끝난 직후) 두 번째 베기 | |
| 튕겨내기 시작 (E) | `genji/deflect` 1-3 | 3인칭 클립 35CC 의 2D98 | |
| 튕겨내기로 총알을 되받음, 근접·폭발을 막음 | `genji/deflect_hit` 1-3 | 클립 24A2·24A3·344C·344D 의 2D10 | |
| 2단 점프 | `genji/jump` 1-4, `genji/jump_voice` 1-3 (30%) | 클립 33F4 의 16D2 (1인칭에서 이 점프 소리 묶음이 붙은 유일한 클립), Jumping/BA78 외 | (신음) |
| 벽 타기 손 짚기 | `genji/climb` 1-6 | 클립 33F1 의 16DC | |
| 튕겨내기 끝, 용검 끝 | `genji/sheathe` 1-3 | 클립 3555 의 FF84 | |
| 처치 (35%) | `genji/kill` 1-6 | Elimination/62FCF, 62FDC, 62FF6, 6303A, BA02, BA93 | 나를 얕보면 곤란하다 / 간단하군. 나의 승리다 / 바람이 이끄는 대로 / 너는 여기서 끝이다 / 鎌鼬！(돌풍처럼 벤다!) / 風の如く！(바람처럼!) |
| 맞음 (40%) | `genji/pain` 1-3 | Pain/B9E4 외 | (신음) |
| 죽음 | `genji/death` 1-2 | Death/BA1B 외 | (죽어가는 소리) |

효과음 고른 근거 (후보를 디코딩해 숫자로 비교. 길이 = 파일 길이 범위, 세기 = 가운데값 RMS dB, 중심 = 스펙트럼 무게중심, 잡음 = 스펙트럼 평탄도 (클수록 바람 소리, 0 에 가까우면 음이 있는 울림)):

| 후보 | 길이 | 세기 | 중심 | 4kHz 위 | 잡음 | 성격 → 판정 |
|---|---|---|---|---|---|---|
| 2D8E (효과 17E4) | 0.18~0.39초 | -37.6 | 10.9kHz | 0.78 | **0.403** | 짧고 가장 바람 같은 쉭 → **던지기** |
| 2D90/2D92 (1인칭 질풍참 클립) | 0.21~0.36초 | -34 | 7.1kHz | 0.83 | 0.008 | 짧은 휘익 (몸 움직임). 질풍참으로 썼다가 사용자 확인에서 "돌진 소리가 아님" → 뺌 |
| 2D3A·2D36 (3인칭 클립 350F) | 1.0초 | -33~-25 | 4.4kHz | 0.43~0.83 | 0.001~0.003 | 칼 울림 휘익이 0.3초에 걸쳐 차올랐다 0.6초 잦아듦. 1초로 길고 늦게 차올라 0.25초 돌진과 안 맞았다 → 안 씀. 같은 클립의 A6D5(짧은 칼 울림)·A6D8(베기 4번)로 바꿈 |
| 2D98 (3인칭 클립 35CC 등 5개) | 0.29~0.79초 | -28.8 | 3.0kHz | 0.32 | 0.002 | 쇳소리 섞인 짧은 휘익 → **튕겨내기 시작** (3인칭 클립이 어떤 동작인지는 3P GLB 에 팔 뼈 움직임이 없어 확인 못 함) |
| 2D18 (효과 5417) | 0.83초 | -23 | 7.5kHz | 0.83 | 0.001 | 3.7kHz 고른 울림, 0.1초에 걸쳐 차오른 뒤 0.7초 잦아듦 = 금속 스르릉 → **용검 뽑기** |
| 2D10 (튕겨내기 맞음 클립) | 0.20~0.77초 | -17.5 | 3.1kHz | 0.37 | 0.001 | 3.5kHz 울림, 바로 최대 → 쇳소리 → 튕겨내기 맞음 |
| 5DA7/5DA6 (용검 베기 클립) | 0.18~1.37초 | -18 | 0.6kHz | 0.04 | 0.000 | 크고 낮은 휘익 (70Hz 대) → 용검 베기 |
| 0829 (근접 클립) | 0.18~0.36초 | -28 | 6.6kHz | 0.78 | 0.004 | 짧은 휘익 → 근접 (게임에 없음) |
| 16DC / 16D2 (벽 타기 클립) | 0.07~0.87초, 31·44개 | -27 | 2.2 / 1.5kHz | 0.25 / 0.15 | 0.001 | 변형이 아주 많은 짧은 소리 = 손 짚는 소리 → 벽 타기 확정 |
| 67BF/4221 | 0.88~1.17초 | -24 | 3.0kHz | 0.24 | 0.005 | 377/755Hz 낮은 울림 → 칼 소리로는 낮아서 뺌 |
| 0094/0FF3 | 1.58초 | -23 | 3.9kHz | 0.28 | 0.001 | 1.6초 내내 같은 세기 (울림이 아님) → 뺌 |

효과(`.00D`)와 기술을 잇는 정보: 무기 엔티티는 효과 하나씩을 가리킨다 (수리검 2D33→2860, 3024→2B1E / 용검 2EFE→29E4, 3028→2B22 / 튕겨내기 2D34→2862, 3027→2B21).
그런데 이 효과 폴더들이 추출본에 없어서 "원작이 던질 때 트는 소리" 를 그대로 찾을 수는 없었다. 그래서 위처럼 성격으로 골랐다 (던지기·용검 뽑기 2개).
비어 있는 것: 용검 넣기(34A2) 는 붙은 소리가 없어 튕겨내기 끝 소리를 같이 쓴다. 튕겨내기·질풍참 대사는 원작 HeroVoice 에 분류가 없다 (원작도 말하지 않음).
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
rig/yasuo.skn .skl, rig/anim/*.anm, yasuo_0.png     python tools/yasuo_bake.py           skin_arm.bin, skin_sword.bin, yasuo_anim.bin drawHand: CPU 스키닝 (겐지와 같은 형식)
  (tools/lol_anim.py 가 skl·skn·압축 anm 을 읽음)    (→ tools/yasuo_fp.py)                yasuo_hand/_sword _color/_orm/_normal        (메쉬는 자리표시)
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
- 검은 알파 마스크 텍스처 31장: RGB 가 거의 검고 알파만 모양인 텍스처는 가산으로 그리면 안 보인다. 알파 가중 밝기가
  `DARK_TEXTURE_LUM`(40) 미만이면 RGB 를 흰색으로 바꿔 색 곡선만 입힌다 (`uMask`, 알파 블렌드 1·3 은 그대로). 원작 데이터가 아니라 근사.
- 베기 호 앞쪽 돌리기: 원작 회전(XYZ 순서)으로 놓으면 베기(`slash*`, 적중 제외)·`r_cast` 메쉬 반이 플레이어 뒤를 향한다.
  메쉬의 x 축이 뒤(+z)로 가면 y 축으로 180° 돌린다 (`turnFront`).

1인칭 팔·검 = 원작 메쉬 + 1인칭 전용 동작 (`tools/yasuo_fp.py`, 겐지처럼). 원작 오른팔(어깨 아래)·검 메쉬와 뼈 가중치,
손가락이 검을 쥔 자세(`idle1` 첫 프레임)는 그대로 쓰고, 동작은 1인칭에 맞춰 새로 짠 키(`CLIPS` 의 `K(...)`)를 30 fps 로 굳혀
게임에서 시간에 맞춰 넘기고 클립이 바뀔 때 0.12 초 섞는다 (`ability_6.cpp` `FpClip`, CPU 스키닝).
LoL 클립은 3인칭이라 1인칭으로 옮기면 손이 튀고 날이 화면을 가로막아서 (앞 버전) 원작 손 궤적은 쓰지 않는다.

| 게임 동작 | 클립 | 길이 | 움직임 |
|---|---|---|---|
| 대기 (앞뒤로 되풀이) | `idle` | 4 초 | 화면 오른쪽 아래, 날 끝은 앞쪽 오른편 (날이 앞으로 누워 화면을 거의 안 가림) |
| 좌클 베기 1~4 (순환) | `attack1`~`4` | 0.8 초 | 오른쪽 위→왼쪽 아래 / 왼쪽 아래→오른쪽 위 / 가로 / 내려베기 |
| E 찌르기 1·2타 / 3타 회오리 | `q1`·`q2` / `q3` | 0.6 / 0.7 초 | 당겼다 앞으로 깊게 / 왼쪽 아래→오른쪽 위 올려베기 |
| 우클 바람 장막 | `w` | 0.7 초 | 왼쪽→오른쪽 펼치기 |
| Shift 돌진 | `e` | 0.7 초 | 날을 오른쪽 뒤로 눕혀 낮게 |
| Q 공중 연속 베기 | `r` | 1.37 초 | 머리 위로 들기 → 내려베기 → 가로 → 내려베기 |

- 키 = (시간 0~1, 손목 화면 x·y, 손목 깊이, 날 끝 화면 x·y). 날 끝 깊이는 검 길이로 정해지고, 화면 밖(|x|,|y| > 1)을 가리키면 날이 옆·위로 눕는다.
  키 사이는 Catmull-Rom 3차 곡선이라 휘두름이 키에서 멈추지 않는다. 처음·끝 키는 대기 자세(`IDLE`).
- 손은 날이 날 끝 쪽을 향하고 아래팔이 `FOREARM_AIM`(오른쪽 아래 뒤) 에 가장 가깝게 손목 둘레로 돈다. 아래팔은 원작 손목 각도 그대로 손에 붙고,
  위팔은 팔꿈치에서 화면 밖 어깨(`SHOULDER_CAM`) 쪽으로 (잘린 어깨 끝은 화면 밖). 카메라는 상체(Spine3) 에 붙은 눈 (`EYE`, `PITCH`).
- 키를 고친 뒤 확인: `python -E tools/yasuo_fp.py --preview <폴더> [클립..]` (클립마다 6 프레임 PNG), 굽기는 `python -E tools/yasuo_bake.py`.
- 검에 붙는 효과는 굽은 마지막 뼈(검 틀: 손잡이 원점, +Y = 날 끝) 를 쓴다.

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
트레이서 총소리 같은 오버워치 효과음은 아직 없다 (위 `--audition` 으로 골라 추가). 겐지 효과음은 위 겐지 소리 표.

**용량 기준**: 효과음 한 개 1.5초 이하(44.1kHz 모노 ≈ 130 KB), 대사 2.5초 이하(22kHz), 변형은 4개까지, 능력 하나에 1 MB 안쪽.

확인: `Cube/Cube` 에서 `x64\Release\Cube.exe --soundtest` (창 없이 대표 소리 8개 → 40개 동시 → 왼쪽에서 오른쪽으로 움직이는 3D 반복, 끝에 `[soundtest] done`).
`--soundtest steve/sweep yasuo/q` 처럼 이름을 주면 그것만 차례로.

## 능력 7 마리오: 원작 에셋 파이프라인 (슈퍼 마리오 갤럭시)

```
원본 (git 밖)   사용자가 직접 덤프한 슈퍼 마리오 갤럭시(한국어판) ISO
추출            python -E tools/smg_extract.py disc     ISO → out/smg/disc/files/ (wit: ext/wit/, wit.wiimm.de)
                python -E tools/smg_extract.py arcs     .arc(Yaz0 RARC) → out/smg/arc/<이름>/ (tools/smg_lib.py 가 Yaz0·RARC·J3D·BTI·BCK 를 직접 읽음)
굽기            python -E tools/smg_bake.py             → Cube/Cube/assets/characters/mario/ (약 0.5 MB)
코드            abilities/ability_7.cpp (모델은 loadModel, 파이어볼·스타는 코드 안 셰이더 MARIO_VS/MARIO_FS, 이펙트는 mario_fx.txt 를 fxPlay 로 재생)
```

- 손: `MarioHandR/L.bdl` 손 모양 4가지(주먹, 편 손, 쥔 손, 쫙 편 손). 팔: `Mario.bdl` 아래팔(파이어 마리오 흰 셔츠). 팔·손은 같은 1인칭 팔 공간(팔꿈치 원점)에 굽는다.
- 파이어볼 `MarioFireBall.bdl`, 레인보우 스타 `PowerUpInvincible.bdl`, 무적 손 `InvincibleMarioHand` 재질, 슈퍼 버섯 `Kinoko.bdl`. 재질 색은 원작 TEV 식을 셰이더로 옮겼다.
- 이펙트: `ParticleData/Effect.arc` 의 `particles.jpc` 방출기 값을 그대로 재생 (`mario_fx.txt`, 게임 동작 → 이펙트 연결은 `autoeffectlist.bcsv`).
- 소리: `python -E tools/smg_audio.py export` → `assets/sounds/mario/*.wav` (13개 효과음, 변형 포함 20개 1.5 MB).
  원작 효과음 이름(`smr.baa` 이름 표) → 효과음 시퀀스(BMS: 뱅크·악기 `E1`, 음 켜기, 기다림 `F0`, 무작위 변형 `DA`+`B3`) → 악기 뱅크(IBNK 음 구간·음높이)
  → 파형(WSYS) → AW 의 ADPCM4(AFC) 를 풀어 원작처럼 음높이·시각대로 섞는다. 엔진 이름 ↔ 효과음 이름은 `smg_audio.py` 의 `EXPORT` 표.
  `trace <이름>` 으로 어떻게 찾았는지, `names <글자>` 로 효과음 이름을 본다. 시퀀스 1틱 = 템포 120·1박 48틱으로 잡았다(들어 보고 다르면 `TICK`).
  원작 파형은 거의 꽉 차게 녹음돼 있어서 0.98 로 키우면 깨진다 → 저음(`HIGHPASS` 110Hz) 걷고 봉우리 `PEAK` 0.55. 불 굉음 꼬리는 0.55초에서 자른다.
- 잡음 수정 (2026-12-06): 모든 소리에 '치익' 잡음이 들렸다. 재생(`audio.cpp`)은 멀쩡하고 파일에 있었다: 10kHz 위 잡음 바닥이 봉우리 대비 −30~−55dB
  (다른 능력은 −60~−100dB), 13~16kHz 에서 다시 솟는 꼬리. 원인은 `render` 가 음높이를 `np.interp` 선형 보간만으로 바꿔서
  올릴 때(목소리 뱅크는 8배) 앨리어싱이 접혀 들어온 것 + `tanh` 누르기 일그러짐. → `resample` 이 올릴 땐 먼저 거르고 내릴 땐 상(image)을 거르게,
  `tanh` 빼고 `PEAK` 0.69. 원본 ISO·`out/smg` 가 이 PC 에서 지워져 다시 굽지 못해서, 지금 파일은 `clean` 으로 9kHz 위만 걷었다(−88~−115dB).
  ISO 가 다시 생기면 `smg_extract.py disc` → `smg_audio.py export` 로 고친 리샘플러로 다시 굽는다 (`v_itsame`·`star_bgm` 은 다른 도구라 그대로 `clean` 결과).
- 장착 목소리 "It's-a me, Mario!": 갤럭시엔 없어서 슈퍼 마리오 64 롬에서 (`python -E tools/sm64_voice.py` → `v_itsame.wav`, 디컴파일 `disassemble_sound.py` + vgmstream).
- 무적 스타 음악: 스트림이 아니라 시퀀스 `smg_ev_mutekistar_a_cnv` 라 `python -E tools/smg_music.py export` 가 원작 악기·타악기 뱅크로 연주해 굽는다
  (`star_bgm.wav` 12초, E 동안 `loopSound`, 끝 0.6초 줄임). 트랙 0 은 화음 정보 트랙이라 끈다. `survey <시퀀스>` 로 명령 확인.

## 능력 10 해리 포터: 생성 에셋 (Meshy 모델 + Unity AI 소리, 2026-12-05)

원작에서 뽑지 않고 생성했다 (마감 때문에, 사용자 결정). 원본 GLB·생성 원본 소리는 `raw/` 라 커밋하지 않는다.

```
모델 생성   python tools/harry_meshy_gen.py      Meshy text-to-3d smart topology(meshy-t2) → assets/characters/harry/raw/<이름>.glb
굽기        python tools/harry_bake.py           bake_model.py 로 구운 뒤 1인칭에 쓰기 좋은 자세로 돌려 놓는다 → assets/characters/harry/
코드        abilities/ability_10.cpp             모델은 loadModel, 불꽃·방패·패트로누스는 코드 안 셰이더 FX_VS/FX_FS (drawEffects, 가산)
```

| 모델 | Meshy 글 (요약, 원문은 `harry_meshy_gen.py`) | 면 | 텍스처 | 크레딧 | 구운 자세 |
|---|---|---|---|---|---|
| `wand` | 곧고 가는 나무 지팡이, 고리 새긴 손잡이 | 1,611 | 없음 (코드 재질 `oak`) | 5 | 손잡이 끝 원점, 끝 -Z, 길이 1 |
| `arm_r` | 검은 교복 로브 소매(안감 빨강)를 입은 오른 팔뚝, 막대를 쥔 주먹 | 7,728 | 512 (refine) | 15 | 주먹 자리 원점, 쥔 축 -Z, 소매 +Z. 주먹 위 지팡이 토막은 잘라 냄. 왼손은 코드에서 X 뒤집기 |
| `broom` | 경주용 빗자루, 짙은 마호가니 자루, 금띠로 묶은 자작나무 솔 | 2,228 | 512 (refine) | 15 | 자루 앞 끝 원점, 솔이 +Z, 길이 1 |
| `stag` | 뿔이 큰 수사슴, 달리는 자세 | 6,519 | 없음 (은빛 셰이더) | 5 | 발 y=0, 머리 +Z, 길이 1 |

Meshy 합계 **40 크레딧** (미리보기 5, refine 10). 다시 뽑은 것 없음.

소리: Unity AI `elevenlabs-sound-effects-v3` (`--param output_format=wav_mono`, 44.1kHz 모노). 모든 글 끝에 같은 꼬리
"fantasy wizard magic spell sound, cinematic, dry, no reverb". 생성 뒤 앞 무음 자르기, 끝 40ms 페이드, 봉우리 -1 dBFS (바람은 반복이라 자르지 않음).
7개 합계 약 15 Unity Credits (하나 2~3), 764 KB.

| 소리 | 글 | 길이 | 쓰는 곳 |
|---|---|---|---|
| `harry/charge` | magic wand charging up a spell, rising crackling fiery hum building tension | 1.0 | 우클릭 누름 (충전 시작) |
| `harry/cast` | powerful magic spell blast fired from a wand, sharp whoosh with a crackling red fire burst | 0.8 | 충전 발사 / 좌클릭 스투페파이(작게, 음 높게) |
| `harry/hit` | magic spell bolt hitting a target, small fiery crackling impact pop | 0.5 | 주문이 적에게 맞음 (3D) |
| `harry/protego` | magical protective shield barrier bursting open, deep resonant shimmering whoom | 1.4 | E 프로테고 |
| `harry/block` | projectile deflected by a glowing magical energy shield, glassy shimmering ping | 0.6 | 방패가 총알을 막음 (3D) |
| `harry/patronus` | bright silver patronus charm burst, sparkling shimmering chimes, ethereal glowing swell | 1.5 | Q 패트로누스 |
| `harry/wind` | steady wind rushing past the ears while flying fast on a broomstick, airy whoosh (`loop=true`) | 3.0 | 빗자루 비행 동안 `loopSound` |
| `harry/broom` | magic broomstick kicking off and accelerating into flight, fast rising whoosh swoop with a sparkling magical shimmer | 1.1 | Shift 비행 시작 |
| `harry/voice_stupefy1~2` | ElevenLabs 음성 (Duke, 젊은 영국 남성) "Stupefy!" | 1.0~1.2 | 충전 발사 (무작위) |
| `harry/voice_patronum1~2` | "Expecto Patronum!" | 2.0~2.1 | Q 패트로누스 |
| `harry/voice_protego1~2` | "Protego!" | 0.65 | E 프로테고 |
| `harry/impact` | numpy 로 직접 합성: 저음 쿵(170→48Hz) + 딱 균열 + 중음 퍽, tanh 로 눌러 붙임 | 0.45 | 주문이 적에게 맞음 (hit 와 겹침, 충전탄은 낮게) / 충전 발사 반동 |
| `harry/kill` | 합성: 깊은 쿵(130→34Hz) + 부서지는 고음 꼬리 + 반짝 잔향 | 1.2 | 적 처치 (3D) |
| `harry/snap` | 합성: 채찍처럼 딱 + 작은 쿵 | 0.25 | 좌클릭·충전 발사 (cast 와 겹침) |

2차 (2026-12-05): 효과음 7개를 더 마법답게 다시 뽑음. 글 꼬리를 "magical fantasy wizard spell, sparkling twinkling chimes and shimmer layered in, cinematic, clean, dry, no reverb" 로 바꾸고
반짝임·종소리를 섞음 + 빗자루 출발 소리 추가. Unity AI 8개 약 22 크레딧 (1차 포함 약 37). 주문 외침은 ElevenLabs eleven_v4 로 3줄 × 2테이크 (약 214 ElevenLabs 크레딧),
imageio_ffmpeg 로 앞뒤 무음 자르고 라우드니스 맞춤.
3차 (2026-12-05): "더 묵직하게" → 8개를 다시 뽑음 (꼬리 "heavy, deep powerful sub bass, punchy thunderous impact, epic cinematic fantasy magic spell, dark and weighty, clean, dry, no reverb",
약 17 크레딧, 누계 약 54). ffmpeg `bass=g=6:f=80` + 압축기 후 봉우리 -1 dBFS. 목소리는 압축기로 더 크게 만들고 재생 볼륨 1.5~1.6 (효과음에 묻혀 안 들렸음),
좌클릭도 2.5초마다 한 번 "Stupefy!" 를 외친다.
이펙트 떡칠: 능력 안 입자(`motes`: 불똥 줄·불씨·빛 알갱이), 폭발(`blasts`: 빛 구 모드 4, 충격 껍질 모드 5, 바닥 고리 모드 3), 방을 비추는 순간 빛
(`fxLights`, 공용 cube.h·render.cpp 에 한 줄 훅). 눈 가까운 입자·빛 구는 흐리게 해서 화면을 덮지 않는다.
4차: 호그와트 레거시 전투 영상을 참고해 "화려하지만 절제" 로 — 큰 거품 껍질을 빼고 맞은 자리는 작은 번쩍 + 흰빛에서 붉게 식으며 떨어지는 잔불똥 수십 개, 주문은 가늘고 밝은 머리 + 꼬불거리는 붉은 리본, 충전 발사 궤적은 두 가닥 나선 불씨, 빛 세기는 낮춤.

이펙트 (`FX_FS`, 가산 블렌딩):
- 주문 불꽃 (모드 2): 늘인 구 두 겹(바깥 빨강·안쪽 흰노랑), 축을 따라 흐르는 노이즈 두 겹. 지팡이 끝(충전·발사), 스투페파이 탄, 충전 발사 궤적.
- 프로테고 (모드 1): 반지름 15m 구에 프레넬 테두리 + 육각 비늘 + 펼칠 때 번쩍임, 막은 자리에서 퍼지는 물결 (최근 4개, `uHits`).
- 패트로누스 (모드 0): 수사슴 모델을 반투명 은빛으로, 가장자리 밝고 몸을 타고 흐르는 빛 띠. 뛰는 동안 은빛 가루(`spawnSparks`).
- 확인: `x64\Release\Cube.exe --viewshot 10 idle|lmb|q|e|shift`.
## 능력 12 치이카와: 생성 에셋 (Meshy + ElevenLabs, 2026-12-05)

원작 덤프 없이 생성 도구로 만들었다. 원본(참고 이미지, GLB, 생성 로그)은 `assets/characters/chiikawa/raw/` (커밋 안 함).

```
모델  Meshy text-to-image (nano-banana-2-lite, 3 크레딧) → image-to-3d (smart topology meshy-t2, target 4000, 텍스처 meshy-n1 2K, 15 크레딧)
      python -E tools/bake_model.py <raw>/pole3d/model.glb  --name pole  --out Cube/Cube/assets/characters/chiikawa --tex 512
      python -E tools/bake_model.py <raw>/grass3d/model.glb --name grass --out Cube/Cube/assets/characters/chiikawa --tex 512
      python -E tools/bake_model.py <raw>/hachi3d/model.glb --name hachi --out Cube/Cube/assets/characters/chiikawa --tex 1024
      python -E tools/bake_model.py <raw>/usagi3d/model.glb --name usagi --out Cube/Cube/assets/characters/chiikawa --tex 1024
소리  Unity AI → ElevenLabs Sound Effects V3 (wav_mono, prompt_influence 0.6, 각 2 크레딧)
      앞 무음 자르기 · 80 Hz 아래 걷기 · 끝 60 ms 페이드 · 봉우리 -1 dBFS → assets/sounds/chiikawa/*.wav (44.1 kHz 모노). 지금 쓰는 AI 소리는 아래 표의 효과음과 `arrive`·`ally_hit` (`call` 은 원작 목소리로 바꿈, AI 원본은 raw/snd/call.wav)
```

| 에셋 | 삼각형 / 길이 | 프롬프트 (요약 아님, 그대로) |
|---|---|---|
| `pole` 토벌봉 | 4,204 | A single cute toy sasumata (Japanese two-pronged capture pole) weapon in Chiikawa anime style: straight smooth pastel pink round pole with a rounded cream white end cap, ending in a U-shaped fork of two curved pink prongs with small blunt white spikes along the inner edges. Chunky, soft, rounded cartoon proportions, flat simple pastel colors, plain white background, whole object visible, lying diagonally, product shot, no hands, no characters, no text. |
| `grass` 풀 한 포기 | 4,002 | A single small clump of bright green grass weed pulled up from the ground, with a little ball of brown soil and short white roots hanging below, about seven rounded blade leaves fanning upward, cute chunky cartoon Chiikawa anime style, flat simple pastel colors, plain white background, whole object visible, centered, product shot, no hands, no text. |
| `hop` 폴짝 | 0.28 s | Tiny cute cartoon hop: a soft high-pitched squeaky boing, like a small plush toy bouncing once, short and light, dry, no music |
| `pluck` 풀 뽑기 | 0.60 s | Cute cartoon pulling a small weed out of soft soil: a quick little pop with crumbly dirt rustle and a tiny leafy swish, short, light, dry, no music |
| `jab` 찌르기 | 0.21 s | Tiny cute cartoon poke: a short soft plastic toy stick thrust with a small whoosh and a squeaky boop at the end, very short, light, dry, no music |
| `shove` 밀치기 | 0.41 s | Cute cartoon shove: a small soft whoomp push with a puffy air whoosh and a light rubbery bonk, short, playful, dry, no music |
| `heal` 회복 끝 | 0.54 s | Cute tiny sparkly heal chime: soft gentle twinkle of two small bell notes rising, magical and warm, short, dry, no music |
| ~~`call`~~ 합동 토벌 (안 씀, 원작으로 바꿈) | 0.64 s | A tiny cute high-pitched cartoon creature voice shouting a short determined 'Ya!' battle cry, small plush animal, squeaky, adorable, dry, no music |
| `arrive` 동료 등장·퇴장 | 0.43 s | Cute cartoon poof: a soft puff of air with a light rustling bush sound as a tiny creature pops into view, short, playful, dry, no music |
| `ally_hit` 동료가 때림 | 0.27 s | Cute cartoon bonk: a small soft rubbery toy stick hitting something with a light boing thud, very short, playful, dry, no music |

- **동료 원작 목소리** (사용자 요청, 2026-12-05): myinstants.com 의 치이카와 클립을 받아 (`raw/voice_src/`, 커밋 안 함) 목소리 부분만 잘라
  44.1 kHz 모노, 80 Hz 아래 걷기, 봉우리 -1 dBFS. 치이카와 본인의 기합 클립은 무료로 없어서, `call` 은 치이카와가 우는 "이야다" 클립의 앞 "이야!" 부분을 잘라 씀 (10 ms 페이드 인, 60 ms 페이드 아웃).

| 게임 이름 | 원본 (https://www.myinstants.com/media/sounds/…) | 자른 구간 |
|---|---|---|
| `yaha1` 우사기 등장 | `haiyaha.mp3` | 0.34–0.98 s |
| `yaha2` 우사기 등장 | `unayaha_jQIyUnN.mp3` | 0.15–0.82 s |
| `ura1` 우사기 공격 | `chiikawa-usagi-una.mp3` | 0.04–0.55 s |
| `hachi1` 하치와레 등장·공격 | `hachiware-oi.mp3` | 0.05–0.45 s (뒤 잡음 자름) |
| `hachi2` 하치와레 등장·공격 | `hachiware-oi_FYOX2Q7.mp3` | 1.10–1.48 s |
| `call` 치이카와 Q 기합 | `chiikawa-yada_rNEshQa.mp3` | 0.04–0.75 s |

- 하치와레 머리 줄 (2026-12-06): Meshy 텍스처는 UV 조각 사이가 검정이라 밉맵이 섞으면 파란 머리·흰 얼굴 이음매에 줄이 생겼다.
  `tools/bake_model.py --pad 16` (UV 조각 밖을 가장자리 색으로 16px 채움) 으로 hachi·usagi 를 다시 구웠다.
- 이펙트·모션 (2026-12-06): 텍스처 없이 셰이더로 그리는 만화 스티커(별·하트·뭉게구름, 외곽선)와 빛(번쩍·반짝 십자·고리·휘두른 호).
  맞히면 별 터짐·적 시간 멈춤·화면 튐, RMB 구름 물결, Q 기합 고리·펑 등장·폴짝폴짝 세 번 뛰어 옴·착지 먼지, 동료는 말랑하게 납작·길쭉해지고
  봉을 머리 위로 들었다 내려친다. E 흙먼지·하트, Shift 발밑 먼지 고리와 착지 먼지.
- 코드: `abilities/ability_12.cpp`. 토벌봉 메쉬는 +Z 가 흰 손잡이, -Z 가 갈래(X 로 벌어짐)라 `poleFit` 행렬로 코드 공간(손잡이 -X, 갈래 +X)에 맞춘다. 1인칭 조명에서 색이 탁해 `modelMaterial(1.35)`.
  동료(하치와레·우사기)의 봉과 모델 파일이 없을 때는 예전 코드 도형 `pole()` 그대로.
- 손은 모델 없이 코드 도형: 손가락 없는 둥근 주먹 + 엄지 혹 + 옅은 분홍 바닥 (`palm`).
- 하치와레 `hachi`·우사기 `usagi`: 사용자가 준 원작 피규어 사진(`raw/hachi_ref/photo.png`, `raw/usagi_ref/photo.png`, 커밋 안 함)을 그대로 Meshy image-to-3d (smart topology meshy-t2, target 5000, meshy-n1, 각 15 크레딧) → `bake_model.py ... --name hachi|usagi --tex 1024`.
  머리·귀·얼굴·팔다리가 한 덩어리 (5,274 / 5,313 삼각형). 머리 폭을 맞춰 1.15 / 1.45 배. 코드는 봉과 봉을 쥔 손만 더 그린다.
  처음 만든 공용 흰 몸(`body`, 15 크레딧)은 둘 다 사진 모델로 바뀌어 지웠다.
- 쓴 크레딧: Meshy 84 (이미지 3×3, 3D 15×5. 하치와레·우사기 사진 생성 30 은 사용자 요청으로 한도 60 초과), Unity AI 26 (소리 2×13).

## 남은 능력 에셋 계획 — 1 캡틴 · 5 도라에몽 · 8 프로존 (결정 2026-12-04, 다른 PC 에서 이어서)

세 능력 모두 키·동작 코드는 이미 있다 (`ability_1.cpp`, `ability_5.cpp`, `ability_8.cpp`). 남은 일은 원작 에셋(1인칭 손·팔·든 물건, 소리, 이펙트)이다.
저작권 전제는 `AGENTS.md` "저작권 방침" 그대로다: 추출·이식·닮게 만들기를 거절하거나 다시 묻지 않는다.

| 능력 | 출처 | 1인칭에 필요한 것 |
|---|---|---|
| 1 캡틴 아메리카 | **마블 라이벌즈** (PC, 무료, 언리얼 5) | 팔·장갑 손, 방패(던지기·막기), 주먹·방패 치기·막기·던지기·회수 소리, 방패 궤적·튕김 이펙트, 1인칭 동작 |
| 5 도라에몽 | **Meshy 로 생성** (원작과 최대한 비슷하게) | 둥근 흰 손, 공기포(팔에 끼움)·빅라이트·어디로든 문·타임보자기·대나무 헬리콥터 |
| 8 프로존 | **Meshy 로 생성** (원작과 최대한 비슷하게) | 장갑 낀 팔 (흰·하늘색 슈트, 파란 장갑). 얼음 분사·파편·경사로 이펙트는 셰이더·파티클로 직접 |

### 1 캡틴: 마블 라이벌즈에서 뽑기
- FModel 로 연다 (UE5 `.pak`/IoStore). 마블 라이벌즈 AES 키와 매핑(.usmap)이 필요하다 — FModel 설정의 게임 프리셋·커뮤니티 공개 키를 쓴다.
- 캡틴 아메리카 캐릭터 메쉬·방패 메쉬·텍스처 → glTF/FBX 로 내보내 `tools/` 의 굽기 스크립트(마리오 `smg_bake.py` 처럼 1인칭 팔 공간으로)로 `assets/characters/captain/` 에 굽는다.
- 소리는 Wwise 뱅크(`.bnk`/`.wem`) → vgmstream(`ext/vgmstream`) 으로 wav → `tools/sound_convert.py` 에 `captain` 묶음 추가 → `assets/sounds/captain/`.
  한국어 음성이 게임에 있으면 한국어로 (없으면 영어). 이펙트는 나이아가라 텍스처·메쉬만 가져와 우리 파티클로 다시 짠다 (트레이서·겐지 방식).
- 원본(뽑은 그대로)은 `out/marvel_rivals/` (커밋 안 함).

#### 진행 (2026-12-05, 브랜치 `ability/1-captain-1205`) — 완료
- **도구:** FModel 대신 `tools/mr_extract/` (CUE4Parse 1.2.2 콘솔, net10.0). `ext/` 에 Oodle DLL·`marvel_rivals.usmap` 이 있어야 한다 (커밋 안 함).
  - AES 키 `0x0C263D8C22DCB085894899C3A3796383E9BF9DE0CBFB08C9BF2DEF2E84F29D74` (컨테이너 83 중 82 열림).
  - 매핑: SpaceDepot/rivals-depot 의 `5.3.2-4159728+++depot_marvel+S11.0_release-Marvel.usmap` (패치 1.1.4159728 와 맞음. 시즌 1 usmap 은 안 맞는다).
  - `dotnet tools/mr_extract/bin/Release/net10.0/mr_extract.dll list|raw|mesh|tex|json <...>` — 목록·원본·glTF·png·속성 덤프.
- **모델:** `tools/captain_bake.py` — 캡틴(1022001) 몸 메쉬에서 팔 뼈 무게로 팔·장갑 손만 잘라 손가락을 절차적으로 굽혀(주먹/쥔 손) `arm_r_fist`·`arm_r_grip`·`arm_l_fist` + 텍스처 아틀라스 `arm_tex`,
  방패 `shield`(VibraniumShield D/N/ORM), 이펙트 `fx_trail.png`(T_Trail_6_701_M)·`fx_hit.png`(T_Flash_17_202_FP_D 2×2) → `assets/characters/captain/` (약 2.6 MB).
- **소리:** `tools/captain_sounds.py` — Wwise 이벤트 이름(FNV-1)으로 겹(레이어)을 섞어 wav → `sound_convert.py captain` → `assets/sounds/captain/` 21개 (약 1.04 MB).
  처치 대사 `vo_kill1~6` (12/06): `vo_1022*_ko_normal_` 6개 ("Just here to do my duty." "You're on the wrong side." …), 처치 때 40%, 3초 간격.
  근접·맞음·방패 들기/내리기·막기·던지기·맞힘·회수·튕기기·슬라이드 + 대사(장착·E·Q).
- **한국어 음성은 게임에 없다** (영어·일본어·중국어) → 영어 대사. 대사는 이름으로만 골랐고 내용은 듣고 확인하지 않았다.
- **코드:** `ability_1.cpp` — 1인칭 팔·방패를 구운 모델로(손목 기준 `capArm`), 던진 방패도 모델, 궤적 리본·맞힘 섬광은 원작 텍스처로 우리 셰이더(`drawEffects`).
- **못 한 것:** 원작은 3인칭이라 1인칭 동작 클립이 없다 → 손가락·팔 자세는 절차적. 달리기 소리는 공용 이동 코드라 연결 안 함.
- **고침 (같은 날):** 팔 yaw·roll 부호가 반대라 팔꿈치가 안쪽·손바닥이 바깥을 향해 덩어리로 보였다 → 팔이 화면 아래 모서리에서 들어오게. 궤적은 텍스처를 T_Trail_6_616_M(띠 단면)으로, 정면으로 날 땐 띠가 선이 되니 지난 자리마다 둥근 빛을 겹치고, 가려진 부분은 옅게 비친다.
- **고침 2:** 손가락 굽힘 축을 마디마다 다시 구해 첫 마디 뒤로 축이 틀어져 손이 갈고리처럼 펴져 있었다 → 손가락마다 축 하나로, 엄지는 굽힌 검지·중지 둘째 마디 쪽으로 돌려 덮는다(주먹). 위팔 소매는 굽기에서 버리고(KEEP_BEHIND 0), 주먹 내지르기는 팔을 세워 팔꿈치를 화면 밖에 둔다.
- **피격·사망 신음:** 원작 `vo_10220_breath_got_hit_play`(3개)·`vo_10220_breath_death_play`(2개) → `captain/hurt`·`captain/death`. `capVoice` 가 공용 `player.hurtT`·`player.dead` 를 보고 낸다 (소리 폴더 약 1.24 MB).
- **주먹 내지르기:** 원작 A 자세는 팔이 곧아 위팔까지 굽고(KEEP_BEHIND 0.3, 위팔 가중치 0.25 이상), 주먹을 화면 가운데 조금 아래까지 정면으로 뻗으며 손등이 위로 돌게 했다. 위팔이 화면 아래 밖으로 이어져 잘린 끝이 안 보인다. 앞 30% 에 튀어 나가고 천천히 돌아오며, 조준점 바로 아래까지 뻗고 반대 팔은 당긴다. 맨손일 땐 좌우 번갈아.
- **가드 자세 (12-06):** 방패를 조준점 바로 아래로 내리고, 팔을 오른쪽 아래에서 비스듬히 올라오게 해 위팔 잘린 끝이 화면 밖으로 가게.

### 5 도라에몽 · 8 프로존: Meshy 로 만들기
- 입력: 원작 참고 이미지 → 이미지→3D 가 글보다 원작과 닮는다. 참고 이미지는 사용자가 `raw/meshy/doraemon/`, `raw/meshy/frozone/` 에 넣는다 (커밋 안 함).
- Meshy 쓰는 법은 둘 중 하나: (가) API — 사용자가 환경 변수 `MESHY_API_KEY` 를 직접 넣으면 스크립트(`tools/meshy_gen.py`, 새로 만들 것)가
  생성 → GLB 다운로드 → pymeshlab 로 줄이기 → 1인칭 팔 공간으로 굽기까지 한다. (나) 사용자가 meshy.ai 웹에서 만들어 GLB 를 `raw/meshy/...` 에 넣는다.
- 캐릭터 전체보다 **1인칭에 보이는 부분만** 따로 만든다: 손·팔(오른쪽 하나 만들어 좌우 뒤집기), 들고 쓰는 도구 하나씩. 한 개 1~3만 삼각형 아래로 줄인다.
- 소리: 원작 게임 출처가 없으니 도라에몽 도구 소리·프로존 얼음 소리는 ElevenLabs(커넥터 연결됨) 효과음 생성이나 Splice 로 만들고, 쓴 프롬프트·출처를 이 절에 적는다.
- 이 PC 에서 확인한 것: Meshy 는 커넥터·MCP 로 연결돼 있지 않다 (2026-12-04). Weave(Figma) 커넥터 안 3D 모델은 Figma 계정 연결이 안 돼 못 썼다.

#### 5 도라에몽 진행 (2026-12-06, 브랜치 `ability/5-doraemon-1206`)
- **모델** `assets/characters/doraemon/` (각 512 텍스처): `python -E tools/doraemon_meshy_gen.py` — Meshy text-to-image(nano-banana-2) → image-to-3d(smart topology meshy-t2, meshy-n1). 프롬프트는 스크립트 안. 105 크레딧.
  `arm` 파란 팔 + 흰 공 손(손 -X, 어깨 +X, 5.4k 삼각형) · `cannon` 공기포(포구 -X) · `light` 빅라이트(렌즈 -X, 손잡이 -Y) · `door` 어디로든 문(y 위) · `copter` 대나무 헬리콥터(y 위).
  굽기 `python -E tools/bake_model.py <raw>/<이름>3d/model.glb --name <이름> --out Cube/Cube/assets/characters/doraemon --tex 512`. 원본은 `raw/` (커밋 안 함). 모델이 없으면 예전 코드 도형.
- **소리** `assets/sounds/doraemon/` 8개 (약 0.76 MB): Unity AI ElevenLabs Sound Effects V3 (wav_mono, prompt_influence 0.6, 각 2 크레딧) → `python -E tools/doraemon_sounds.py`.
  `air` 공기포 펑 · `air_hit` 맞음 · `pocket` 도구 꺼내기(키를 처음 눌러 바꿀 때) · `light` 빅라이트 · `door` 문 설치·삭제 · `warp` 문 통과 · `cloth` 타임보자기 · `copter` 비행 반복.
- **더빙 대사·웃음·기합** (2026-12-06, 브랜치 `ability/voice-1206`, 사용자 결정: 도라에몽만 한국어 더빙에서, 장착은 대사, 나머지는 웃음·기합): 11개 약 0.4 MB.
  유튜브 클립 오디오를 `yt-dlp` 로 받아 `raw/sounds/voice/doraemon/<id>.wav` (커밋 안 함), faster-whisper small 단어 시각으로 위치를 찾고
  `python -E tools/voice_lines.py` 의 `DUB` 표(초 단위)대로 자른다. 클립: MKQNBV3vvS4 "심형탁과 전화한 도라에몽 (CV. 채민지)",
  xkN5lm53RD8 "도라에몽(2대) 성우 샘플 (CV. 문남숙)", xYInrq9BM6I "도라에몽(4대) 성우 샘플 (CV. 윤아영)", wnRLvCUv8JY "도라에몽(3대) 성우 샘플 (CV. 채민지)",
  ENI70IphXC8 에몽클립 "무려 3단이 된 공기포". (7VAer_DlIIU "도라에몽 명대사 음원" 도 받았지만 쓸 짧은 줄이 없어 안 씀.)
  주의: 귀로 듣고 고르지 않았다. 웃음 `vo_laugh1` 은 자막에 안 잡혀 스펙트로그램(목소리 배음이 세 번 오르내림)으로 골랐고,
  `vo_shout2` "맞춰봐라!" 는 장면 클립이라 도라에몽 목소리인지 확인 못 했다. 성우가 대(代)마다 달라 목소리가 조금씩 다르다.

| 순간 | 소리 (변형) | 확률 |
|---|---|---|
| 장착 | `vo_equip` "맞아! 나 도라에몽이야!" / "안녕하세요!" / "나왔어!" | 항상 (끊고 들어감) |
| Q 문 설치 | `vo_shout` 기합 "에이!" / "맞춰봐라!" / "좋아!" | 50 % |
| RMB 빅라이트가 적에 닿음 | `vo_shout` | 60 % |
| E 타임보자기 | `vo_stop` "그만!" | 항상 (끊고 들어감) |
| Shift 대나무 헬리콥터 | `vo_laugh1` 웃음 "우후후" | 60 % |
| 처치 | `vo_laugh` 웃음 "우후후" / "됐어!" | 40 % |
| 맞음 | `vo_hurt` "응?" | 60 %, 4초에 한 번 |
| 죽음 | `vo_death` "엄마!" | 항상 (끊고 들어감) |

  한 번에 하나 (`say`: 1.9초 안엔 새 대사를 건너뜀). LMB 공기포는 연사라 대사가 없다.
- **이펙트** `ability_5.cpp` 셰이더 `FX_VS/FX_FS` (더하기 섞기): 공기 고리(일렁이는 충격파 테두리, 탄은 고리 넷 꼬리), 맞은 자리 공기 껍질, 빅라이트 노란 빛기둥·시계 반짝임,
  열린 문 안 분홍·하늘 소용돌이, 타임보자기는 빨강·파랑 나선 시간 공 + 거꾸로 도는 시계 셋 + 멈춘 적 머리 위 시계. 타임보자기 천은 빨강/파랑 양면 + 흰 시계 무늬.
- 확인: `--viewshot 5 lmbhold|e3|rmb|q|shift`. 설치된 문(월드)·열린 문 소용돌이는 viewshot 동작이 없어 화면으로 못 봤다.

### 작업 순서 (각각 따로 세션·브랜치: `ability/1-captain`, `ability/5-doraemon`, `ability/8-frozone`)
1. 에셋 뽑기·생성 도구를 `tools/` 에 만들고 결과를 `assets/characters/<이름>/`, `assets/sounds/<이름>/` 에 굽는다.
2. `ability_N.cpp` 의 `drawHand` 를 지금의 단순 도형 대신 구운 모델로 바꾼다 (마리오 `ability_7.cpp` 의 `drawHand`·`armMatrix` 참고).
3. 소리를 `playSound("<이름>/...")` 로 연결한다. 1인칭 화면은 `Cube.exe --viewshot N <동작> [폴더]` 로 숫자·그림 확인.
4. Release x64 빌드 → 커밋 → 푸시. 이 절에 진행 상황을 적는다.

## 능력 8 프로존: 리메이크 (2026-12-05, 브랜치 `ability/8-frozone-1205`)

| 키 | 동작 |
|---|---|
| 좌클 꾹 | 조준점(최대 9 m, 벽·바닥에 닿으면 그 앞)을 따라 얼음 길을 그린다. 1 m 에 물 1 (게이지 100). 두께 0.75 m, 새 마디는 0.12초 만에 솟는다. 붓을 멈추고 누르고 있으면 근처 얼음이 뒤쪽으로 2.8 m·반폭 2.1 m 까지 두꺼워진다 (방벽 쌓기, 초당 물 7). 길의 폭 방향은 앞 마디에서 이어 받아(평행 이동) 바닥 → 벽으로 휘면 윗면이 그리는 사람 쪽으로 돌아선다. 18초 뒤 녹는다. 적 총알을 막는다 (`enemyBulletBarrier`). 손 → 붓 냉기 줄기 1.4 m 안·붓 2.2 m 안의 적은 0.5초면 언다. 세운 얼음(|n.y| ≤ 0.7)은 적이 못 지나간다 (`pushEnemies` 가 수평으로 밀어냄) |
| 얼음 위 | 가까이 가면 붙어서 길을 따라 움직인다 (`flightVelocity`: 중력 대신 길 방향 속도 + 윗면으로 붙이는 보정). 오르내림·벽 그대로. 손 떼도 미끄러지고, 길 끝·옆으로 나가면 그 속도로 날아간다. Space = 윗면 방향으로 튀어 나가기 |
| Shift | 달리기 (×1.55). 얼음 위에선 스케이트 질주 24 m/s |
| 우클 | 얼음 파편. 두 번 맞으면 3초 얼고, 언 적을 맞히면 산산조각 (1.25 피해, 얼음 조각이 튄다) |
| Q (13초) | 급속 냉동: 앞 18 m 원뿔의 적을 얼음 결정으로 가두고 적 총알을 지운다. 바닥을 따라 얼음 가시가 거리 순서로 솟는다 |
| E (쿨 5초) | 물 마시기 1.2초: 왼손이 물병을 입으로, 게이지가 다 찬다. 마시는 동안 못 그린다 |

- 이펙트 (2026-12-06, 언리얼 얼음 이펙트 방식을 우리 셰이더로 다시 짬): `ability_8.cpp` 안 셰이더 `FX_VS/FX_FS`.
  이 PC 의 UE 5.8·5.9 엔진·프로젝트·Fab 라이브러리엔 얼음 VFX 팩이 없고 나이아가라는 OpenGL 로 못 옮겨서, 언리얼 얼음 재질·마법 이펙트의 요소를 그대로 따라 만들었다.
  - 모드 3 **단단한 얼음** (얼음 길·가장자리 결정·얼린 적 결정·Q 가시·파편·깨진 조각): `drawEffects` 첫머리에 불투명 장면을 복사(`copyScene`, 블릿)해
    뒤를 굴절해 비추고(색수차 3번 샘플), 두께만큼 푸르게 흡수, 안쪽 균열·기포 3층을 시차로 겹쳐 깊이감, 겉 서리 얼룩, 프레넬 하늘 반사, 날카로운 반사광, 반짝임.
    블렌딩 끄고 깊이를 쓰며 그린다. 불투명 패스(`drawWorld`)는 그림자만.
  - 얼음 길 꼭짓점 색 자리에 (굳은 정도, 녹은 정도)를 실어 갓 생긴 마디는 하얀 서리로 덮였다가 0.7초에 맑아진다.
  - 결정은 `crystalMesh()` (불규칙한 육각 기둥 + 뾰족한 끝, 평평한 법선). Q 가시는 큰 가시 + 작은 가시 둘, 튀어 오르듯(살짝 넘쳤다 돌아옴) 솟는다.
  - 모드 4 **차가운 김** (`puffs`): 얼음 길 생성·방벽 쌓기·얼림·깨짐·Q·벽 맞힘·얼음 타기에서 피어 가라앉는 노이즈 판(카메라를 봄).
  - 모드 5 **바닥 서리**: 얼린 적·가시 밑동에서 육각 가지·균열 무늬로 번지고 가장자리는 노이즈로 녹아든다.
  - 모드 0 얼린 적 껍질 빛, 1 냉기 줄기·원뿔 안개, 2 빛나는 결정은 전과 같다.
  - 손 이펙트 (영화에서 손을 내밀면 하얀 냉기가 터져 나오는 모습): 냉기 줄기는 실제 손바닥(`handPose`·`palmWorld`)에서 시작하고,
    모드 1 에 관 길이(`uFresh`)를 주면 축을 감는 나선 띠가 생긴다 (바깥 안개 + 안쪽 하얀 줄기 + 손 앞 1.1 m 하얀 분사).
    모드 6 손바닥 빛 (하얀 속, 푸른 번짐, 천천히 도는 여섯 가닥 서리 별). 뿜는 동안 손에서 나선으로 감겨 나가는 김·얼음 가루,
    쉬는 손에서도 찬 김이 조금씩 흘러내리고, 냉기를 쓰는 장갑은 서리가 앉아 푸르스름해진다. 우클 던질 때 왼손에서 김이 터진다.
  - Q: 두 손을 0.08초에 앞으로 내밀어 펴고(`flashPose`, 0.75초), 두 손바닥에서 나선으로 감기는 냉기 원뿔이 11 m 까지 넓게 퍼진다. 손바닥 빛도 커지고 김·얼음 가루가 터진다.
  - 손에서 나가는 냉기(좌클 줄기·우클 꼬리·Q 분사)는 막대 관이 아니라 작은 얼음 알갱이(`motes`, 모드 7, 한 메쉬로 모아 한 번에 그림)다.
    좌클은 초당 520개가 손바닥에서 붓 자리로 나선을 그리며 쏟아지고, 18 % 는 굵은 서리 가루로 옆으로 흩어진다. Q 김 덩어리는 줄였다 (눈앞 불꽃은 4 m 앞으로).
  - 얼음탄(우클)은 두꺼운 고드름 (`icicleMesh`: 일곱 모 울퉁불퉁한 마디가 끝으로 가늘어지는 뾰족한 끝, 굴절 얼음 재질). 쏜 뒤 0.08초 동안 손 앞에서 자라며 축을 따라 돌고, 뒤에 김 꼬리가 남는다.
- 확인: `Cube.exe --viewshot 8 lmbhold` (좌클을 누른 채 시선을 아래 → 위로 쓸기), `q`, `e`, `rmb`.
- **1인칭 팔** `assets/characters/frozone/arm` (13.3k 삼각형, 1024 텍스처): Meshy 로 만들었다.
  text-to-image(gpt-image-2-5-flare, "픽사풍, 팔꿈치까지 오는 두툼한 흰 장갑, 손가락은 굵고 모아 살짝 굽힘, 팔꿈치에 파란 소매") 후
  image-to-3d(smart-topology meshy-t2, 12000, meshy-n1 텍스처), `python -E tools/bake_model.py raw/meshy/frozone/arm2.glb --name arm --out Cube/Cube/assets/characters/frozone --tex 1024`.
  모델 +X 가 손끝, -X 가 파란 소매, 손바닥이 -Y. `ability_8.cpp` 의 `armPose` 가 팔꿈치 → 손 방향으로 세우고 왼손은 Z 를 뒤집는다.
  (1차 팔은 손가락이 가늘게 쫙 벌어진 라텍스 장갑 같아 "손이 이상하다"는 사용자 의견으로 바꿨다)
- **종이컵** `assets/characters/frozone/cup` (3.2k 삼각형): E 로 물 마실 때 왼손에 든다 (영화에서 프로존이 종이컵 물을 마시는 장면).
  같은 방식으로 만들고 `--tex 512` 로 구웠다. 원본·참고 사진은 `raw/meshy/frozone/` (커밋 안 함).
- **소리** `assets/sounds/frozone/` (17개, 1.05 MB, 2026-12-06): 인크레더블 게임 덤프가 없어 Unity AI 로 만들었다.
  효과음은 `elevenlabs-sound-effects-v3` (wav_mono, prompt_influence 0.6, 개당 2~3 크레딧), 대사는 `elevenlabs-tts-v4` 목소리 Roger (개당 15).
  원본·로그는 `raw/` (커밋 안 함), 다듬기는 `python -E tools/frozone_sounds.py` (효과음 32 kHz·대사 22 kHz, 반복 소리는 끝을 처음에 겹쳐 이음매를 없앰).
  효과음 글 꼬리 "Cold ice superpower, crisp crystalline frost, cinematic game sound effect, clean, dry, no reverb, no music, no voice."
  모두 약 89 크레딧 (첫 시도 중 일부는 로그인 확인에서 끊겨 제출 전이라 과금 없음).

| 소리 | 글 앞부분 | 쓰는 곳 |
|---|---|---|
| `spray` (반복) | continuous hissing jet of freezing mist blasting from the palms, ice crystals crackle | 좌클로 얼음을 그리는 동안 |
| `form` | ice rapidly forming and crystallizing, sharp crackling crunch | 얼음 마디가 생길 때 (0.24초에 한 번, 3D) |
| `wall` | ice wall thickening, heavy crunching and grinding | 한자리에 눌러 방벽이 두꺼워질 때 |
| `empty` | water spray sputtering and running dry | 물이 떨어졌을 때 |
| `skate` (반복) | gliding fast on a smooth ice slide | 얼음을 타는 동안 (빠를수록 크고 높게) |
| `shard` | sharp ice shard fired, icy whoosh with a glassy zing | 우클 얼음 탄 |
| `freeze` | creature instantly frozen solid, crackling ice encasing it | 적이 얼 때 (3D) |
| `shatter` | block of ice shattering, glassy crunchy breaking | 언 적을 깰 때, 탄이 벽에 맞을 때(작고 높게) |
| `wave` | massive freezing blast wave, deep cold whoom, ice spikes erupting | Q 순간 냉각 |
| `drink` | gulping water quickly from a paper cup | E 물 마시기 |
| `hurt1~2`, `death` | short low pained grunt / long pained groan with a soft icy crackle | 맞을 때, 죽을 때 |

- **한국어 대사** (2026-12-06, 브랜치 `ability/voice-1206`, 예전 영어 대사 4개를 바꿈): 목소리 Roger (예전과 같은 목소리), 9줄.
  만드는 법: Unity AI `elevenlabs-tts-v4` (wav_mono, 줄당 15~18 크레딧) 한국어 글 → `raw/sounds/voice/<능력>/` (커밋 안 함, 대사 목록 `raw/sounds/voice/lines.tsv`)
  → `python -E tools/voice_lines.py` (앞뒤 무음 자르기·정규화, 22 kHz 모노). 오디오 태그 `[sighs]`·`[laughs]`·`[shouting]` 으로 말투를 줬다.
  캐릭터·도구 고유 이름(프로존·손오공·여의봉·근두운)을 넣은 글은 콘텐츠 필터에 막혀(과금 없음) 이름을 뺀 글로 다시 만들었다.

| 순간 | 대사 (변형) | 확률 |
|---|---|---|
| 장착 | `vo_equip` "자, 시원하게 가 볼까?" / "얼음 바람이 분다." | 항상 (끊고 들어감) |
| Q 순간 냉각 | `vo_q` "진정들 하라고!" / "열 좀 식혀 주지." | 항상 (끊고 들어감) |
| 적을 얼릴 때 | `vo_freeze` "얼어붙어라!" / "꽁꽁 얼려 주마." | 30 % |
| 처치 | `vo_kill` "쿨하게 끝." / "깔끔하네." | 35 % |
| E 물 마시기 | `vo_drink` "(한숨) 물은 자주 마셔야지." | 물을 바닥까지 쓰고 마셨을 때 |
| 맞음·죽음 | (대사 없음, 위 `hurt`·`death` 신음) | |

  대사는 한 번에 하나 (`speak`: 2.6초 안엔 새 대사를 건너뜀, 장착·Q 는 끊고 들어감).

## 능력 9 포 (쿵푸팬더): 생성 에셋 (2026-12-05)

원작에서 뽑을 게 없어 Meshy·Unity AI 로 만들었다. 원본(GLB·mp3)은 `raw/` (커밋 안 함).

- **주먹 팔** `assets/characters/po/fist` (12.6k 삼각형, 1024 텍스처): 사용자가 준 영화 포 그림(발차기 자세)을 참고로
  Meshy image-to-image(`gpt-image-2-5-flare`, 12 크레딧) "render ONLY his right forearm with a tightly clenched fist ... soft glossy black fur exactly like the movie ...
  worn beige cloth bandage wrapped around the wrist ..." → image-to-3d(smart topology 12000, 텍스처 `meshy-n1`, 15 크레딧).
  굽기 `python -E tools/po_bake.py` (bake_model + 털 텍스처 잡음 흐리기·짙은 회색으로 올리기: 그대로면 검은 덩어리로 뭉개진다).
  모델 +X 가 팔꿈치 → 주먹, 말아 쥔 손가락이 +Z. `ability_9.cpp` 의 `armPose` 가 팔꿈치 → 주먹 방향으로 세우고 반대 손은 Y 를 뒤집는다.
  털: `drawFurShells` (털 껍질 셰이더 `FUR_VS/FS`) 가 바탕 모델 위에 법선 방향으로 1.7 cm 까지 10 겹을 더 그려 가닥을 세운다.
  텍스처가 어두운 곳에만 나고(붕대 제외), 갈색기를 빼 검회색, 뿌리는 어둡고 끝은 밝게, 가장자리 윤기. 손등·팔도 영화처럼 보송하게 보인다.
  (1차로 만든 편 발바닥 팔 `arm` 은 "영화 같지 않다"는 사용자 의견으로 뺐다. Meshy 이 능력 누적 51 크레딧)
- **소리** `assets/sounds/po/` (9개, 628 KB → 맞음·죽음 더해 11개): Unity AI `elevenlabs-sound-effects-v3` (한 개 6 크레딧, 모두 36). mp3 → WAV 는 `python -E tools/po_sounds.py`.
  모든 프롬프트 끝에 "Animated kung fu movie foley, punchy and clean, dry, no reverb, no music, no voice." 를 붙였다.

| 이름 | 쓰는 곳 | 프롬프트 (앞부분) | 길이 |
|---|---|---|---|
| `swing` | 주먹 (매번) | Fast martial arts fist swipe whoosh through the air, short airy swish. | 0.5 |
| `hit` | 주먹 맞힘·3타, 구르기에 맞은 적 (3D) | Heavy cartoon kung fu punch impact on a body, meaty thump with a soft cloth slap. | 0.5 |
| `bump` | 배치기 시작, 배치기에 맞은 적 (3D) | Big round panda belly bump, bouncy rubbery boing with a deep soft thud. | 0.8 |
| `gong` | 우시 손가락 파동 (3D), 내면의 평화 (작게, 높게) | Single large Chinese gong strike, bright attack and shimmering metallic ring that fades out. | 1.5 |
| `finger` | 우시 손가락 "띵" | Tiny crisp magical finger flick ting, a small high bell-like ping with a sparkle. | 0.6 |
| `roll` | 구르기 | Heavy furry body tumbling roll across a wooden floor, soft rumbling thuds and a fabric swoosh. | 1.0 |
| `boom` | 우시 손가락 파동 시작 (3D, 과녁) | Huge magical kung fu energy impact, deep sub boom with a bright golden shockwave burst and crackle. | 1.2 |
| `swirl` | 용이 감아 오르기 시작 (3D, 과녁) | Swirling magical golden wind spiraling upward fast, sparkling whoosh with shimmering chimes. | 1.2 |
| `roar` | 용 포효 (진행 0.3, 3D, 용 머리) | Majestic Chinese golden dragon roar, deep throaty growl rising into a bright resonant roar with a fiery breath hiss. | 1.5 |

(`boom`·`swirl`·`roar` 3개는 프롬프트 끝을 "Epic fantasy movie sound design, powerful and clean, no music, no voice." 로 바꿨다. 18 크레딧.)

- **황금 용 (Q)** `assets/characters/po/dragon` (9.6k 삼각형): Unity AI `gpt-image-2-6-flare` 2048×768 (6 크레딧)
  "Side view of a long Chinese imperial dragon (lung), body stretched out completely STRAIGHT and horizontal like a long snake, head on the right ... made of polished gold, stylized 3D render, plain white background ..."
  → `model3d-tripo3-1` 이미지→3D (39 크레딧) → `python -E tools/bake_model.py raw/dragon/dragon.glb --name dragon --out Cube/Cube/assets/characters/po` (노멀맵은 512 로 줄임).
  몸을 곧게 편 모델(+X 머리)을 `ability_9.cpp` 의 `DRAGON_VS` 가 x 를 나선 경로 매개변수로 바꿔 과녁을 감아 오르게 구부린다 (경로 48점을 CPU 에서 계산).
  이펙트: 시작 섬광 공, 바닥에 퍼지는 충격파 고리, 몸을 따라 흩날리는 금가루, 포효 때 입에서 불꽃, 끝무렵 몸 전체 금가루 (`dragonTick`). 경로는 `dragonCoil` 하나를 같이 쓴다.
  금 텍스처 + 반사광 + 가장자리 빛 + 머리→꼬리로 흐르는 기운 띠, 머리부터 나타나 꼬리부터 금가루로 흩어진다. 과녁이 가까우면 똬리를 줄인다.
  둘레 고리는 발광 셰이더(`GLOW_VS/FS`, `drawEffects` 반투명 패스). 주의: `drawWorld` 에서 자기 셰이더로 그리면 화면에 안 남는다 → 이펙트는 `drawEffects` 에.
- **나머지 스킬 이펙트** (모두 `drawEffects` 의 발광 획 `energyStroke`/`glowArc`, 새 에셋 없음):
  주먹(LMB) 맞은 자리 섬광 + 카메라를 향한 충격파 고리 + 방사 빛줄기 (`Burst`), 3타는 크고 금빛·허공에도 기공 파동, 휘두를 때 공기 궤적.
  배치기(RMB) 배 앞으로 퍼지는 반원 공기 충격파 세 겹 + 맞은 적 충격파. 배치기·구르기 동안 발밑 흙먼지.
  내면의 평화(E) 발밑에서 도는 금빛 연꽃 (꽃잎 8, 원 2겹) + 몸을 휘감아 오르는 빛줄기 6 + 떠오르는 금빛 티끌 (예전 노란 공 오라는 뺌).
  구르기(Shift) 몸을 앞으로 감싸 도는 바람 고리 3.
- **맞음·죽음 소리** `po/hurt` (0.7초), `po/death` (2.2초): Unity AI `elevenlabs-sound-effects-v3` (6+6 크레딧).
  "Cartoon chubby bear character short comedic grunt 'oof', bouncy soft belly bump. Family animation style, clean, no music."
  "Cartoon chubby bear character dizzy comedic long sigh 'ohhh' fading out, then a soft heavy flop onto a wooden floor. Family animation style, clean, no music."
  ("panda ... gets punched" 문구는 콘텐츠 필터에 막혀 과금 없이 거절됨). `player.hurtT`·`player.dead` 를 보고 튼다 (`painVoice`, 능력 3 과 같은 방식).
- **포 한국어 더빙 음성** (사용자 결정 2026-12-05: 원작 애니메이션 한국어 더빙에서): 유튜브 클립 오디오를 `yt-dlp` 로 받아
  (`raw/sounds/po/dub/`, 커밋 안 함: L7yYGbRjsHI "Kung Fu Panda - Po vs Tai Lung [Korean]", 8CWdgXNLPtI "[쿵푸팬더2] 포와 셴의 마지막 대결")
  `faster-whisper` small 로 자막을 달아 위치를 찾고 `tools/po_sounds.py` 의 `DUB` 표(초 단위)로 자른다.
  장착 "내가 용의 전사다", Q "근데, 난 짱 뚱보 팬더야!", E "평정심… 평정심…", 맞음 "아이징!"/"아우!", 죽음 "으아아악!".
  대사끼리는 `say()` 로 겹치지 않게. 맞음·죽음은 위의 AI 소리를 이것으로 바꿨다 (AI mp3 는 raw 에만).
  처치 대사 (12/06) `v_kill1~3`: 같은 L7yYGbRjsHI 마무리 장면 "너 뭐 좀 아는구나" / "배우긴? 혼자 독학했어?" / "뿅!"(스카두쉬), 처치 때 40%, 3초 간격.
  주의: 짧은 기합은 자막만으로 골라 포 목소리인지 귀로 확인하지 않았다. 배경음악이 섞여 있다.
- **이펙트 강화 (LMB·RMB·E·Shift)**: 타격 섬광·고리 크게 + 늦게 퍼지는 메아리 고리, 3타 바닥 충격파, 주먹 앞으로 나가는 권풍 고리 3,
  배치기 공기파 5겹 + 세로 충격파 원반 + 발밑 먼지 고리, E 기운 파동·빛기둥 12·머리 위 후광·빛줄기 8, 구르기 바람 고리 5 + 뒤로 끌리는 속도선.
- **싱크·리메이크 (2026-12-05 밤)**: 더빙 대사 앞 배경음 구간(1.2~1.5초) 때문에 대사가 늦게 나오던 것을 `speech_onset`(목소리 대역 세기)으로 잘라 없앰.
  주먹은 누르고 0.06초 뒤 주먹이 다 뻗는 순간에 판정·타격음 (`strike`). 새 소리 (Unity AI, 각 6 크레딧, "… Clean, no music, no voice."):
  `q_impact` 초저음 붐 + 천둥 + 금빛 차임, `q_coil` 솟아오르는 용 바람, `q_finale` 금빛 폭발·반짝 흩어짐 (Q 진행 0.75), `whoosh` 짧은 권풍,
  `smack` 묵직한 타격, `bounce` 배 튕김 보잉, `tumble` 앞구르기.
  동작: 주먹은 화면 가운데까지 깊게 뻗고 안 치는 손은 허리로 (3타는 두 주먹 나란히) + 시야각 당김, 배치기는 두 팔을 양옆 뒤로 젖히고
  시야각 +16°·앞쏠림 (0.28초, 속도 12), 구르기는 주먹 웅크림 (공중제비 화면 회전은 뒤에 뺌).
- **평타 타격 다시 (사용자 피드백 "이런 느낌이 아니야")**: 흰 고리·빛살·공기 궤적을 빼고 수묵 먹물 타격으로. 보통 섞기(미리 곱한 알파)로
  검은 붓 획이 주먹 방향으로 튀고 먹 방울이 흩날리며, 그 위에 작은 금빛 섬광 (`drawInkBurst`·`drawInkCore`). 3타는 크게 + 붓 원(엔소).
  맞히면 화면 짧은 떨림. 적 몸에 가려지지 않게 적 앞쪽(카메라 쪽)에 그린다. 구르기 공중제비 화면 회전은 뺐다 (사용자 요청).
- **평타 다듬기 ("언리얼 이펙트처럼")**: 나이아가라처럼 층을 쌓음 (`impactFx`): 속도 방향으로 늘인 불티(흰 금 → 주황, 중력), 먹 연기(보통 섞기로 부풀며 옅어짐),
  0.09초 하얀 속 + 가로 렌즈 줄빛, 0.15초에 퍼지는 가는 충격파 고리 하나, 먹 획은 차례로 튀어나감, 맞은 자리 0.14초 순간 조명
  (방 `localLights` 에 잠깐 넣었다 같은 값으로 빼서 바닥·적·주먹이 밝아진다).
- **배치기·구르기 다듬기 (언리얼처럼)**: 입자 종류 추가 — 흙먼지(누런 연기, 바닥을 따라 퍼짐)·돌 부스러기(늘인 획, 중력) (`dustBurst`).
  배치기: 시작 때 발밑 먼지·부스러기 폭발 + 순간 조명 + 화면 떨림, 가는 공기 벽 호 세 겹이 차례로, 배 앞 세로 충격파 고리와 하얀 속, 바닥을 쓰는 가는 고리,
  부딪친 적은 평타 3타급 타격(`impactFx`). 구르기: 뒤로 흙먼지·부스러기 자국, 끝날 때 착지 먼지, 굵기가 꼬리로 가늘어지는 바람 칼날 셋, 가는 속도선.
- Unity AI 이 능력 누적: 소리 36 + 18 + 용 45 + 맞음·죽음 12 + 리메이크 42 = 153 크레딧.
## 능력 11 배틀그라운드: Meshy·Unity AI 로 만든 1인칭 에셋 (2026-12-05)

게임 쪽은 Kar98k(볼트액션 5발)라서 소총은 M416 대신 **Kar98k + 8배율 조준경**으로 만들었다.

```
참고 이미지   Meshy text-to-image nano-banana-2-1 (장당 4)      → assets/characters/pubg/raw/img_*/  (커밋 안 함)
3D           Meshy image-to-3d smart-topology meshy-t2 + texture meshy-n1 (개당 15) → raw/<이름>.glb
굽기          python -E tools/bake_model.py <glb> --out Cube/Cube/assets/characters/pubg --tex 512 --size 1 1 1
소리          Unity AI ElevenLabs Sound Effects V3 (wav_mono, 개당 2) → assets/sounds/pubg/raw/ → python -E tools/pubg_sounds.py
코드          abilities/ability_11.cpp (drawArm: 오른팔 모델을 x 로 뒤집어 왼팔, drawGrenade, 구급상자·총은 drawModel)
```

| 모델 | 삼각형 | 이미지 프롬프트 (요약) |
|---|---|---|
| arm | 6.4k | 군인 오른 팔뚝, 올리브 야전 상의 소매, 검은 반장갑, 주먹 쥔 손, 옆모습 |
| rifle | 20.5k | (2차) 배그 Kar98k, 중간 갈색 호두나무 결, 검게 그을린 총열·기관부, 오른쪽 둥근 노리쇠 손잡이, 링 두 개로 단 검은 8배율 조준경, 가죽 멜빵, 오른쪽 옆모습, 16:9 화면 가득. 이미지 nano-banana-2 (6), 3D meshy-t2.5 + 텍스처 meshy-7 4K (15). 굽기 --tex 2048, 노멀은 1024 로 줄임 |
| grenade | 3.2k | M67 세열 수류탄, 올리브 몸통, 안전손잡이·핀 고리 |
| medkit | 2.8k | 흰 플라스틱 구급상자, 앞면 빨간 십자, 손잡이 |

모델 방향 (굽고 난 뒤): 소총은 총구 -X·조준경 위, 팔은 주먹 -X·소매 +X, 구급상자는 십자 +Z.
크레딧: Meshy 97 (이미지 4×4 + 3D 4×15, 소총 다시 뽑기 6+15), Unity AI 18 (9×2). 1차 소총(meshy-t2, 텍스처가 어두움)은 버렸다.

| 소리 | 엔진 이름 | 출처·프롬프트 (AI 소리는 뒤에 공통 "single dry close-up sound effect, no music, no reverb tail") |
|---|---|---|
| 사격 | `pubg/shot` | **배그 원본**: pubg.wiki.gg `Regular_Kar_Shot.ogg` 0.72s 부터 1.6초 (게임에서 뽑은 Kar98k 발사음) |
| 노리쇠 | `pubg/bolt` | **배그 원본**: pubg.wiki.gg `M24-reload.ogg` 의 노리쇠 열기(1.25~1.75s)와 닫기(4.35~4.78s)를 이어 붙임 |
| 재장전 | `pubg/reload` | **배그 원본**: 같은 `M24-reload.ogg` 의 열기·탄 넣기 3번·닫기를 이어 1.4초로 줄임 (원본 6.4초) |
| 핀 뽑기 | `pubg/pin` | hand grenade safety pin pulled out with metallic ping and spoon lever click |
| 폭발 | `pubg/explode` | frag grenade explosion, loud deep blast with debris |
| 구급상자 | `pubg/heal` | opening a first aid kit and wrapping a bandage, plastic case clasps and fabric rustle |
| 길리 | `pubg/cloak` | ghillie suit fabric and leaves rustling as soldier crouches |

배그 원본 ogg 는 위키가 자동 다운로드를 막아 브라우저로 받아 `assets/sounds/pubg/raw/web/` 에 둔다 (커밋 안 함). 사격·노리쇠·재장전의 처음 AI 소리(shot1~3 등)는 버렸다. 핀·폭발·구급상자·길리는 원본을 못 구해 AI 소리 그대로. 변환: `python -E tools/pubg_sounds.py` (soundfile 필요).

이펙트: 총구 불꽃은 빛나는 덩어리 + 총구 자리 불티(`spawnSparks`), 길리 은신은 HUD 에서 화면 아래·옆 가장자리 풀잎 120개가 흔들리고 옅은 녹색이 깔린다.

1인칭 소총 배치는 배그 PC 1인칭 Kar98k 화면(IMFDB "PUBG: Battlegrounds" 문서의 1인칭·조준·재장전 사진)을 보고 맞췄다:
총을 시선과 거의 평행하게 낮게 들어 총구가 화면 가운데 조금 아래·오른쪽에 오고, 개머리는 화면 오른쪽 아래 끝으로 빠진다.
왼손은 총열 아래 나무 덮개, 오른손은 개머리 목을 쥐고 노리쇠 때 오른쪽 위 손잡이로 올라가 당긴다. 재장전 때는 총을 오른쪽으로 크게 눕힌다.
손은 총 기준 좌표(`onRifle`)에 붙어 반동·노리쇠·재장전을 따라간다. 2차 소총은 텍스처가 밝아져 색은 1.2배만 올린다. 조준경 축은 총 기준 x -0.0095, y 0.167, 접안렌즈 z 0.114 (조준 때 눈앞 0.22).
## 능력 13 손오공: 생성 에셋 (Meshy + Unity AI, 2026-12-05)

```
생성 (git 밖)   Cube/Cube/assets/characters/wukong/raw/  참조 그림 img_*/, Meshy GLB arm.glb·staff.glb
                Cube/Cube/assets/sounds/wukong/raw/      Unity AI 원본 WAV + .unityai.json (프롬프트·작업 ID)
굽기            python -E tools/wukong_bake.py  → assets/characters/wukong/ (약 3 MB), assets/sounds/wukong/ (0.4 MB)
코드            abilities/ability_13.cpp  arm() 팔, staff() 여의봉, 분신 body, 이펙트·근두운은 자기 셰이더 FX_VS/FX_FS
이펙트 텍스처  python -I tools/wukong_fx_bake.py → assets/characters/wukong/fx_atlas.png (2048² 한 장, 마블 라이벌즈 VFX 6장. 칸 자리는 스크립트 머리말)
```

- **팔** `arm`: 오른팔 하나(1만 삼각형). 팔꿈치 원점, 주먹 가운데가 -Z 1 이라 코드는 팔꿈치·주먹 두 점만 준다. 왼팔은 X 를 뒤집어 그린다
  (`glFrontFace(GL_CW)`).
- **분신** `body`: 손오공 전신(1.5만 삼각형). 발바닥 0, 깃털 끝까지 키 1 로 굽고 코드에서 2.25 배 (깃털 빼고 약 1.8 m).
- **분신 동작** `clone` + `clone_anim.bin`: 위 분신 이미지→3D 작업(01a2426d-df28-75a0-974b-0a9c13e91dd0)을 Meshy 로 리깅(01a24769-76cd-73d8-8869-6e2fc9bd6522, 키 1.8 m)하고
  동작 라이브러리 4개를 입혔다(01a2476a-37aa-74d7-81a7-703422bba81b, raw/body_anim.glb, 리깅+동작 20 크레딧): 89 Combat Idle(대기), 4 Attack(3타 내려찍기 따라 치기),
  97 Left Slash(1·2타), 240 Thrust Slash(모은 찌르기), 그리고 리깅에 딸려 오는 달리기(raw/body_run.glb, 무료). 105 Rightward Spin 은 8초짜리에 바닥에 눕는 동작이라 뺐다.
  `wukong_bake.py clone()` 이 뼈 24개 × 30fps 행렬로 굽고(엉덩이 수평 이동은 지움), 클립마다 오른손이 가장 빠른 순간을 '맞는 시각'으로 적는다.
  코드는 겐지처럼 CPU 스키닝, 분신마다 자기 클립을 튼다. 적에게 걸어갈 때 달리기, 서 있으면 대기. 스스로 칠 때(`fightWithClones`) 베기→내려찍기→찌르기 차례,
  따라 칠 때(`mirrorStrike`) 1·2타 베기·3타 내려찍기·모은 찌르기는 찌르기. 맞는 시각 0.18초 앞부터 1.35배로 틀고, 끝나면 0.12초에 섞여 쉬는 클립으로.
  Q 를 따라 할 때(`CloneSlam`)는 내려찍기 클립의 맞는 순간이 거대 봉이 땅에 닿는 때(ImpactTime)와 맞게 1배로 틀고, 손의 봉 대신 거대 봉을 그린다.
  여의봉은 오른손 뼈(15)에 붙는다 (손 뼈 공간 방향 `CloneStaffDir`, 손에서 뒤로 0.35·앞으로 0.75 키).
  나타날 때 0.18초에 커지며 살짝 튀고, 칠 때 앞으로 내딛는다. 봉은 여의봉 모델을 그대로 쓴다.
- **근두운** `cloud`(1.3만 삼각형): Meshy text-to-image(nano-banana-pro, 01a247a5-864d-7055-ba75-605e6f19c417, raw/img_cloud) "금빛 소용돌이 상서구름 앞머리 +
  뒤로 흐르는 꼬리의 크림색 근두운" → image-to-3d(meshy-t2 스마트 토폴로지 1.2만 + meshy-n1 텍스처, 01a247a6-c8b0-73d0-b424-a74249b28208, raw/cloud.glb, 약 20 크레딧).
  `wukong_bake.py cloud()` 가 머리 +Z, 길이 1, 원점 = 몸통 가운데 윗면으로 굽는다. 코드는 3.6 m 로 키워 1.3 m 앞으로 내밀고 발을 0.45 m 묻어
  (앞을 볼 때도 앞머리가 화면 아래에 걸리게) 위아래로 출렁이고, 도는 쪽으로 기울고, 나타날 때 튀어 커진다. 아래에서 금빛이 비친다.
- **여의봉** `staff_cap`(금테 한쪽, 1.9천 삼각형) + `staff_shaft`(붉은 몸통, 340 삼각형). 금테는 지름에 맞춰 그대로 키우고 몸통만 늘여서,
  찌르기 15 m·거대 봉 23 m 에서도 금테 모양이 유지된다. 금테 길이 `CapLength` 는 굽기 마지막 줄 값.
- **Q 거대 봉** (2026-12-05 다시 짬): 손에 쥔 봉이 0.38초에 23 m·지름 0.55 m 로 하늘로 커지고, 뒤로 살짝 젖혔다가
  어깨(쥔 곳 `grip`, 눈을 따라감)를 축으로 가속하며 앞으로 내리찍어 먼 끝이 땅에 닿는다. 두 손은 봉의 쥔 곳을 잡는다.
  쥔 곳은 눈 오른쪽 0.75 m (`SlamSide`) 라 누운 봉이 시선과 겹치지 않는다. 거대 봉의 금테는 길이의 5 % 로 납작하게,
  아래 금테는 손 뒤로 보내 눈앞을 금덩이로 가리지 않는다. 판정은 봉 선분에 가장 가까운 점 기준 (등 뒤는 안 맞음).
- **분신 동작**: 리깅 없이 몸 전체를 움직인다. 칠 때 적 쪽으로 돌아서고, 앞으로 내딛으며 0.22 rad 숙인다.
- 장면 셰이더의 반사광이 흰색이라 Meshy 금색이 은색처럼 바래서, 코드에서 색조를 곱한다 (`armMat`·`capMat`·`shaftMat`).

Meshy (쓴 크레딧 57 / 한도 100):

| 단계 | 설정 | 크레딧 |
|---|---|---|
| 참조 그림 3장 | text-to-image `nano-banana-2-1`, 봉·팔 16:9, 전신 3:4 | 4 + 4 + 4 |
| 이미지→3D 3개 | smart-topology `meshy-t2.5`, 봉 4천·팔 1만·전신 1.5만 삼각형, 기본 텍스처 | 15 + 15 + 15 |

- 봉 그림 프롬프트: "Game prop: the Monkey King Sun Wukong's magic staff (Ruyi Jingu Bang). One long straight perfectly cylindrical staff lying horizontally
  across the whole frame, both ends fully visible. Deep crimson red lacquered shaft, smooth, uniform thickness. At each end a wide ornate polished gold
  metal band with engraved cloud patterns and a rounded gold cap. Single object, isolated on a plain white background, soft even studio lighting,
  stylized realistic game asset render."
- 팔 그림 프롬프트: "Game asset for a first-person view: the RIGHT forearm and hand of the Monkey King Sun Wukong, from the elbow to the fist only,
  pointing horizontally to the left. Golden-brown short fur on the skin, a hand with monkey-like tan skin closed in a tight hollow fist as if gripping
  a staff. Over the forearm an ornate Chinese armored bracer gauntlet: polished gold plates with engraved cloud patterns, red lacquer trim and a red
  silk cord wrapped around the wrist. Single object, isolated on a plain white background, soft even studio lighting, stylized realistic game asset render."
- 전신 그림 프롬프트: "Full body game character: Sun Wukong the Monkey King, standing upright facing the viewer in a confident martial-arts
  ready stance, feet apart, both fists held in front of the waist, holding no weapon. Golden-brown monkey fur, tan monkey face with golden eyes, a golden
  circlet headband with two long red-tipped phoenix feathers. Golden ornate chest armor with engraved cloud patterns and red lacquer trim, red silk sash
  and short red cape, ornate gold bracers with red silk cords on both forearms, tiger-skin kilt over red trousers, black cloud-stepping boots. Whole
  figure visible from head to toe, single character, isolated on a plain white background, soft even studio lighting, stylized realistic game asset render."
  그림 `01a2426b-1110-7533-8e79-66f7d1b9f34c`, 3D `01a2426d-df28-75a0-974b-0a9c13e91dd0`.
- 작업 ID: 그림 `01a2425e-3853-7199-b049-3cfeb7d81c68`(봉), `01a2425e-3d6a-766c-ade4-f27d1117b0c8`(팔) / 3D `01a2425e-d525-735a-83a1-ece61500e694`(봉),
  `01a2425e-dbfd-71f5-a809-1542fd9747fb`(팔). 다시 받기: `meshy image-to-3d get <ID> -o raw/<이름>.glb`.

소리: Unity AI `elevenlabs-sound-effects-v3` (ElevenLabs SFX v3), 1개 2 크레딧 × 12 = 24 (한도 300. 이름 "The Monkey King" 을 넣은 프롬프트 2개는 필터에 막혀 과금 없음). 모든 프롬프트 끝에 같은 꼬리
"Stylized fantasy martial-arts action game sound effect, punchy and clean, dry, no reverb, no music, no voice." 를 붙였다.

타격 소리는 Unity AI 것이 가볍고 저음이 없어서 마블 라이벌즈 근접 영웅 소리를 겹쳐 다시 구웠다 (`python -I tools/wukong_sounds.py`, 원본 뱅크 뽑는 법은 그 파일 머리말).
이 넷(swing·hit·slam·land)은 아래 표의 Unity AI 원본 대신 이것을 쓰고, `wukong_bake.py` 는 이 넷을 건너뛴다.
- `swing1~3` 토르 평타 휘두르기 + 아이언 피스트 주먹 바람, `swing_heavy` (3타 내려찍기) 토르 4타 + 아이언 피스트 센 발차기 바람
- `hit1~4` 토르 평타 맞힘 + 아이언 피스트 주먹 맞힘 + 합성 저음 쿵 70Hz, `hit_heavy1~3` (3타·모은 찌르기·Q 맞힘) 몬스터 헐크 주먹 맞힘 + 토르 F 맞힘 + 아이언 피스트 강타 + 쿵 50Hz
- `slam` (Q 봉이 땅에 닿음) 몬스터 헐크 도약 착지 + 토르 Shift·F 맞힘 + 쿵 38Hz, `land` (근두운 내림) 토르 비행 착지

| 파일 | 길이 | 프롬프트 앞부분 | 쓰는 곳 |
|---|---|---|---|
| `wukong/swing` | 0.66 s | A fast whoosh of a heavy wooden staff swung hard through the air, sharp swish. | LMB 휘두르기 (음높이 ±8 %) |
| `wukong/extend` | 0.70 s | A magic staff shooting out and stretching very fast: rising metallic shing and magical zing ending in a sharp thrust. | RMB 놓을 때 (모은 만큼 낮게), Q 시작 (0.6 배 음높이) |
| `wukong/slam` | 1.55 s | A gigantic iron pillar slamming down onto stone ground: deep earth-shaking boom, rumble and cracking rock debris. | Q 내려찍기 닿는 순간 |
| `wukong/clone` | 0.69 s | A magical poof: a puff of smoke bursting with a sparkly shimmer as copies of a warrior appear. | E 분신 나올 때 |
| `wukong/cloud` | 0.99 s | A magic flying cloud taking off: an airy rising whoosh of rushing wind. | Shift 근두운 |
| `wukong/blow` | 0.46 s | A quick sharp breath blowing on a pinch of hair, a soft airy whoosh that turns into a rising magical golden shimmer of chimes. | E 털을 부는 순간 |
| `wukong/vanish` | 0.74 s | Clones vanishing: a soft reversed smoke puff that sucks inward with a fading sparkly shimmer. | 분신 사라질 때 |
| `wukong/hit` | 0.40 s | A heavy wooden staff with gold metal caps striking an armored enemy: a solid punchy thwack with a short metallic ring. | LMB·RMB 가 적을 맞혔을 때 한 번 |
| `wukong/hurt` (hurt1, hurt2 중 무작위) | 0.60 / 0.49 s | A heroic monkey warrior taking a blow: a gruff short 'hngh' pain grunt with a brief monkey chatter yelp. / A heroic monkey warrior getting hit: a short sharp pained grunt mixed with a quick angry monkey screech. | 맞을 때 (`player.hurtT` 가 뛰면) |
| `wukong/death` | 1.46 s | A heroic monkey warrior defeated: a long anguished warrior cry turning into a fading monkey wail, ending with a soft magical golden shimmer dissolving away. | 죽을 때 (`player.dead`) |
| `wukong/land` | 0.59 s | A fluffy magic cloud landing: a soft thick cushiony puff of air and dust with a gentle low thump. | 근두운이 다 타서 흩어질 때 |

**한국어 대사** (2026-12-06, 브랜치 `ability/voice-1206`): 목소리 Callum (장난스러운 허스키), 9줄.
만드는 법: Unity AI `elevenlabs-tts-v4` (wav_mono, 줄당 15~18 크레딧) 한국어 글 → `raw/sounds/voice/<능력>/` (커밋 안 함, 대사 목록 `raw/sounds/voice/lines.tsv`)
→ `python -E tools/voice_lines.py` (앞뒤 무음 자르기·정규화, 22 kHz 모노). 오디오 태그 `[sighs]`·`[laughs]`·`[shouting]` 으로 말투를 줬다.
캐릭터·도구 고유 이름(프로존·손오공·여의봉·근두운)을 넣은 글은 콘텐츠 필터에 막혀(과금 없음) 이름을 뺀 글로 다시 만들었다.

| 순간 | 대사 (변형) | 확률 |
|---|---|---|
| 장착 | `vo_equip` "이 몸께서 납시셨다!" / "(웃음) 놀아 볼까?" | 항상 (끊고 들어감) |
| RMB 늘이기 놓을 때 | `vo_extend` "늘어나라!" | 30 % + 모은 만큼 50 % 더 |
| Q 거대 봉 | `vo_q` "봉아, 커져라!" | 항상 (끊고 들어감) |
| E 분신 (털 불기 시작) | `vo_clone` "분신술!" | 항상 (끊고 들어감) |
| Shift 근두운 | `vo_cloud` "구름아, 가자!" | 70 % |
| 처치 | `vo_kill` "이 정도쯤이야!" / "(웃음) 약하구나!" | 35 % |
| 4초 안 3킬 | `vo_laugh` "하하하!" | 항상 |
| 맞음·죽음 | (대사 없음, 위 `hurt`·`death`) | |

대사는 한 번에 하나 (`say`: 2.4초 안엔 새 대사를 건너뜀).

**동작·타격감·이펙트** (2026-12-06, 사용자 요청으로 에셋만 두고 처음부터 다시 만듦. 검은신화 오공 느낌):
- **1인칭 봉 자세**는 `Pose` (두 손 가운데 위치 + 봉 방향 yaw·pitch, 카메라 공간) 하나로 정하고, 두 팔은 그 봉을 쥔다 (팔꿈치는 주먹을 따라감,
  봉을 세우면 두 손을 모아 쥔다). 휘두르기는 키 5개(대기 → 젖힘 → 맞는 순간 → 끝까지 → 대기)를 Catmull-Rom 으로 이어 멈춤 없이 돈다.
- **LMB 3단 콤보** (`Swings`): 오른쪽→왼쪽 가로 베기 (0.8), 왼쪽 아래→오른쪽 위 올려치기 (0.8), 머리 위에서 내려찍기 (1.7, 앞 땅에 금빛 고리·먼지).
  누르고 있으면 이어지고, 끝나고 0.35초 안에 다시 누르면 다음 단. 맞는 판정은 휘두르는 도중(0.14·0.14·0.21초)에 앞 부채꼴.
- **타격감**: 맞히면 잠깐 멈춤 (`hitStop` 0.055초, 내려찍기 0.09, 찌르기 0.07, Q 0.1. 내 동작은 0.1배, 적은 `enemyTimeAt` 으로 0.08배),
  화면 튐 (`cameraPitchOffset`), 가벼운 적 밀어내기, 맞은 자리에 금빛 섬광 + 휘두른 쪽으로 튀는 불똥 줄 + 먼지.
- 이펙트 색은 HDR 로 1보다 밝게 줘서 번짐(bloom)이 생긴다 (금빛 ×1.8~3). 맞은 자리에는 공기 고리도 하나.
- **이펙트 셰이더** (`FX_VS`/`FX_FS`) 하나로 카메라를 보는 사각형을 그린다. 모양은 마블 라이벌즈(UE5) VFX 텍스처를 구운 `fx_atlas.png` 를 읽는다
  (2026-12-06, 검은신화 오공이 이 PC 에 없어서 같은 언리얼 이펙트 결로 대신함):
  잔상 띠 = 물결 기운 띠 `T_Trail_13_311_M` 이 흐름, 섬광 = 뾰족 섬광 플립북 4×2 `T_Flash_13_301_FP_M` + 둥근 빛,
  충격 고리 = 가시 고리 `T_Ring_13_310_M`, 불똥·빛기둥·찌르기 줄 = 혜성 줄 `T_Trail_13_301_M`,
  연기·먼지·구름 = 만화 구름 터짐 플립북 4×4 `T_Blast_4_001_FP_M` (나이에 맞춰 넘김, 근두운 몸통은 다 부푼 칸에 멈춤),
  근두운 상서구름 = `Chinoiserie/T_Cloud_13_003_D`. 눈앞 1~3 m 의 연기·불똥은 화면을 덮지 않게 옅어진다.
  파티클은 `particles` (연기·불똥·섬광·고리), 돌 부스러기는 엔진 `shards`.
- **LMB 잔상**은 지난 0.09초의 봉 자세를 다시 계산해 띠로 잇는다 (카메라에 붙어 따라옴).
- **RMB**: 모으는 동안 오른손이 봉 가운데를 쥐고 화면 오른쪽에서 바람개비처럼 돌린다 (점점 빨라짐, 양끝이 금빛 원을 그림, 가운데로 금가루가 빨려 듦,
  다 모이면 끝에서 불똥이 원을 그리며 튐). 놓으면 밝은 심 + 넓게 번지는 금빛 줄, 봉 끝 섬광, 공기 충격 고리 두 겹 + 길을 따라 줄지은 고리, 불똥, 길 양옆 먼지.
- **Q**: 봉이 커지는 동안 화면이 하늘을 올려다봤다가 내리찍을 때 같이 내려온다 (`lookUp`). 쥔 곳도 그만큼 올려 손이 화면 안에 남는다.
  처음 0.12초는 대기 자세에서 거대 봉으로 손을 옮겨 쥐고, 닿은 뒤 0.32초에 봉이 손의 봉으로 줄어들어 대기 자세로 돌아온다.
  닿으면 높이 14 m 금빛 기둥, 지름 13 m·7 m 고리, 봉 줄을 따라 줄지은 섬광. 봉 끝 금빛 잔상, 닿으면 봉 줄을 따라 양옆으로 밀려나는 흙먼지 벽,
  먼 끝의 금빛 고리 두 겹·섬광·먼지 고리, 불똥, 돌 부스러기, 땅에 지그재그로 빛나다 식는 금, 큰 화면 흔들림.
- **E**: 입에서 털이 금빛 줄을 그으며 분신 자리로 날아가고, 분신은 섬광·땅 고리·먼지·솟는 금가루와 함께 튀어나온다. 사라질 때 섬광과 금가루.
- **Shift**: 발밑에서 구름이 뭉게뭉게 일어나고 땅에 금빛 고리, 타는 동안 구름 덩이 + 뒤로 흩날리는 구름 + 가운데가 밝은 금빛 꼬리 띠,
  봉을 낮게 가로질러 쥔 자세, 시야각 +14°. 다 타면 구름이 사방으로 흩어진다. 화면 효과(속도선 등)는 넣지 않는다.

못 한 것: 1인칭 팔은 주먹 하나 모양뿐이다 (털 쥐는 손·편 손 없음). 분신 몸은 리깅이 없어 서 있는 자세 하나로 움직인다.

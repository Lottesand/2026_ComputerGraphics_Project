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

### 원작 효과음 (아직 재생하지 않음)

`python tools/lol_sound_map.py Yasuo` 가 bin 의 이벤트 이름과 `Yasuo_Base_SFX_events.bnk` 를 맞춰 `out/lol_yasuo/sounds/sound_map.json` 을 만든다.
경로는 `out/lol_yasuo/sounds/` 기준. 한 이벤트에 여러 파일이면 원작은 그중 하나를 무작위로 고른다 (랜덤 컨테이너).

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

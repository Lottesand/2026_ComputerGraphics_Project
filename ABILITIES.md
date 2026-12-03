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

### 소리 (공용 소리 모듈이 생기면 연결. 경로는 `out/mc_assets/` 아래, 여러 개면 원작처럼 무작위 하나)

| 순간 | 원작 이벤트 | 파일 |
|---|---|---|
| 검 휘두름 (안 맞음) | entity.player.attack.nodamage | `diamond_sword/sounds/entity/player/attack/weak1~4.ogg` |
| 검으로 맞힘 | entity.player.attack.strong (여럿 맞으면 .sweep) | `diamond_sword/sounds/entity/player/attack/strong1~6.ogg`, `sweep1~7.ogg` |
| 활 당기기 | (원작 소리 없음) | — |
| 활 쏘기 | entity.arrow.shoot | `bow/sounds/random/bow.ogg` |
| 화살이 적에 맞음 | entity.arrow.hit_player | `bow/sounds/random/successful_hit.ogg` |
| 화살이 벽에 박힘 | entity.arrow.hit | `bow/sounds/random/bowhit1~4.ogg` |
| 사과 먹는 중 (4 틱마다) | entity.generic.eat | `golden_apple/sounds/random/eat1~3.ogg` |
| 사과 다 먹음 | entity.player.burp | `golden_apple/sounds/random/burp.ogg` |
| TNT 놓기 | block.grass.place (TNT 블록 소리 = 풀) | `tnt/sounds/dig/grass1~4.ogg` |
| TNT 점화 | entity.tnt.primed | `tnt/sounds/random/fuse.ogg` |
| TNT 폭발 | entity.generic.explode | `tnt/sounds/random/explode1~4.ogg` |
| 골렘 소환 | (원작 전용 소리 없음. 걸음 소리로 대신 가능) | `iron_golem/sounds/mob/irongolem/walk1~4.ogg` |
| 골렘 공격 | entity.iron_golem.attack | `iron_golem/sounds/mob/irongolem/throw.ogg` |
| 골렘이 맞음 / 사라짐 | entity.iron_golem.hurt / .death | `iron_golem/sounds/mob/irongolem/hit1~4.ogg` / `death.ogg` |

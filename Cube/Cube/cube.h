// Cube 공용 헤더: 모든 .cpp 가 공유하는 타입, 상수, 전역 변수(extern), 함수 원형
#pragma once

#include <GL/glew.h>
#include <GL/glfw3.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>
#include <gl/glm/gtc/type_ptr.hpp>
#include <gl/glm/gtc/quaternion.hpp>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <random>
#include <thread>
#include <numeric>
#include <cstdint>
#include <cstddef>

// ---------------- 타입과 상수 ----------------


const float PI = 3.1415926535f;

const float FAR_PLANE = 360.0f;    // 방 대각선(약 311)보다 길게

const int SHADOW_SIZE = 4096;     // 방이 커져 그림자 한 텍셀이 덮는 넓이가 커진 만큼 해상도를 올린다

const float PLAYER_R = 0.35f;

const float PLAYER_H = 1.8f;

const float EYE_H = 1.62f;

const float STEP_H = 0.6f;

const float ENEMY_SIZE = 0.95f;     // 적 몸 크기 배율 (몸 메쉬는 키 1.95 기준으로 만들고 이만큼 키운다)
const float ENEMY_R = 0.44f;   // 몸이 말라서 키만큼 넓히지 않는다 (어깨 반폭 약 0.36 + 팔)

const float ENEMY_H = 1.95f * ENEMY_SIZE;


const glm::vec3 SUN_DIR = glm::normalize(glm::vec3(0.5f, 0.55f, 0.65f));

   // 표면 → 태양
const glm::vec3 SUN_COLOR(1.55f, 1.25f, 0.95f);

const glm::vec3 SKY_ZENITH(0.14f, 0.2f, 0.42f);

const glm::vec3 SKY_HORIZON(1.0f, 0.66f, 0.45f);


// ===================================================================
// 메쉬
// ===================================================================
struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei count = 0;
    GLuint ebo = 0;     // 있으면 인덱스로 그린다 (count = 인덱스 수). 레벨 메쉬
    GLenum idxType = GL_UNSIGNED_INT;   // 인덱스 형식 (작은 레벨 메쉬 부분은 GL_UNSIGNED_SHORT)
};


// ===================================================================
// 텍스처: 이미지 파일 없이 코드로 그린 512x512 이미지 6장을 텍스처 배열 한 개에 올린다
//   RGB = 색(재질 색에 곱함), A = 반사(스펙큘러) 세기
// ===================================================================
enum TexLayer { TEX_CONCRETE = 0, TEX_TILE, TEX_GLASS, TEX_METAL, TEX_PANEL, TEX_CRATE, TEX_COUNT };

const int TEX_SIZE = 512;


// ===================================================================
// 월드 데이터
// ===================================================================
// 재질 무늬(pattern) 번호. scene_lib.glsl 의 surface()/sceneMain() 과 같은 번호
enum Pattern { PAT_PLAIN = 0, PAT_TILE, PAT_NOISE, PAT_GLASSWALL, PAT_BRUSHED, PAT_MODEL, PAT_CABIN, PAT_CRYSTAL,
               PAT_FACET = 63 };   // 적 몸. 8~27 은 방 셰이더가 제 무늬로 쓰므로 멀리 떨어진 번호

struct Material {
    glm::vec3 color;
    float ks, shininess, emissive;
    int pattern;
    int tex = -1;           // 텍스처 배열의 층 (-1 이면 텍스처 없음)
    float texScale = 4.0f;  // 텍스처 한 장이 덮는 월드 길이
};


struct Box {
    glm::vec3 center, size;
    Material mat;
    bool solid;
    glm::vec3 shellDir = glm::vec3(0.0f);   // 방 외벽이면 바깥 방향, 아니면 0
    bool glassy = false;                    // 반투명 유리(난간 등): 불투명한 것을 다 그린 뒤 뒤에서부터 그린다
    bool hidden = false;                    // 그리지 않는 충돌 상자 (모델의 충돌용)
    const void* owner = nullptr;             // 임시 구조물을 설치한 모듈
    bool moving = false;                    // 방 update 가 매 프레임 옮기는 상자 → 충돌 격자에 넣지 않고 늘 검사
    glm::vec3 bmin() const { return center - size * 0.5f; }
    glm::vec3 bmax() const { return center + size * 0.5f; }
};


struct Enemy {
    float frost = 0.0f, frostTouchedAt = 0.0f, frozenUntil = 0.0f;
    glm::vec3 pos;
    float yaw, shootCd, walkT, strafe, spawnT, aimT, vy;
    float windLiftUntil = 0.0f, windDashUntil = 0.0f;
    bool alive;
    bool rusher;            // 근접형: 총 대신 달려와서 내려친다
    float hp;               // 기본 1. 총알·방패는 1, 방패 없는 맨손은 0.5
    glm::vec3 vel;          // 지난 프레임에 움직인 속도 (욘두 화살이 앞질러 겨눌 때)
    float atkT, atkCd;      // 내려치기 준비 남은 시간(팔을 든 상태), 다음 공격까지
    unsigned patronusHit = 0;
    unsigned genjiWaveTargetId = 0;
    glm::vec3 avoidFrom{};
    float avoidUntil = 0.0f;
    float enlargedUntil = 0.0f;
    unsigned poRushHit = 0;
    bool drone = false;     // 떠다니는 드론형 (중력 없음). rusher 면 파랑 자폭형, 아니면 빨강 원거리형
    uint8_t kind = 0;       // EK_*. 0 이면 rusher/drone 으로 정해지는 기본형 (돌격병·사수·드론)
    uint8_t var = 0;        // 같은 종류 안의 무기 갈래 (돌격병 맨손/칼, 투척병 칼·병·수류탄)
    float kick = 0.0f;      // 쏘기·던지기 직후 반동 (1 → 0)
    float hitT = 0.0f;      // 맞고 살아남았을 때 젖혀지는 반동 (1 → 0)
    glm::vec3 hitDir{ 0.0f };
    float animSp = 0.0f, animAir = 0.0f;   // 그림용으로 천천히 따라가는 걷기 속도·공중 정도 (멈추고 걷는 전환이 튀지 않게)
    bool elite = false, mutant = false;     // 강화형, 돌연변이 (enemyunlock.cpp)
};
// 적 종류 (몸은 모두 같고 무기·행동만 다르다). 색: 근거리(rusher) 파랑, 원거리 빨강
enum EnemyKind : uint8_t { EK_BASIC = 0, EK_THROWER, EK_SNIPER, EK_SHIELD, EK_BOMBER,
                           EK_MIRROR };     // 허브 보스 거울의 대리 적 (rooms/hub_boss.cpp). var = 거울 번호, 255 = 기둥. AI·그리기 없음
const float SNIPE_CHARGE = 2.2f;        // 저격수 레이저 조준선이 켜져 있는 시간 → 한 발
const float BOMBER_FUSE = 0.6f;         // 자폭병이 붙어서 빛나다 터지기까지
const float BOMBER_BLAST_R = 3.4f;
const float MUTANT_HP = 5.0f;           // 돌연변이 (1.5배 크기): 총알 다섯 발
const float DRONE_Y = 1.0f;             // 드론 몸 가운데 높이 (pos 기준. 맞는 원기둥은 사람형과 같다)
const float DRONE_SPEED = 10.5f;        // 자폭형이 날아드는 속도
const float DRONE_BLAST_R = 3.6f;       // 자폭 피해 반경
const float DRONE_FUSE = 0.45f;         // 가까이 붙은 뒤 터지기까지 (그 사이 피하거나 쏘면 산다)
const float VOID_Y = -1.0e6f;           // 아래에 디딜 곳이 없을 때 groundHeightAt 이 돌려주는 값


struct Bullet {
    glm::vec3 pos, vel;
    bool fromPlayer, alive;
    float life;
    int pierce = 0;     // 플레이어 총알이 적을 더 뚫고 지나갈 수 있는 수
    float grav = 0.0f;  // 투척물: 포물선으로 떨어진다
    int look = 0;       // 0 총알, 1 칼, 2 병, 3 수류탄(닿은 곳에서 터진다)
};


struct Shard {
    glm::vec3 pos, vel, axis, color;
    float angle, angVel, size, life;
    bool glow;
};


struct Spark {
    glm::vec3 pos, vel, color;
    float life;
};


struct Player {
    glm::vec3 pos, vel;
    float yaw, pitch;
    bool onGround, dead;
    int hp;
    float fireCd, recoil, bobPhase, hurtT, landDip, deadT, muzzleT;
    float camRoll, camFov;      // 웹스윙 1인칭 연출: 화면 기울기(라디안), 추가 시야각(도)
    int bonusHp = 0;            // 기본 체력보다 먼저 소모되는 임시 체력
};


const Material M_FLOOR{ glm::vec3(0.8f, 0.78f, 0.74f), 0.25f, 24.0f, 0.0f, 1, TEX_TILE, 6.0f };

const Material M_CONCRETE{ glm::vec3(0.88f, 0.86f, 0.82f), 0.15f, 16.0f, 0.0f, 2, TEX_CONCRETE, 4.0f };

const Material M_DARK{ glm::vec3(0.16f, 0.17f, 0.2f), 0.35f, 32.0f, 0.0f, 0 };

const Material M_CRATE{ glm::vec3(0.78f, 0.42f, 0.28f), 0.2f, 16.0f, 0.0f, 2, TEX_CRATE, -1.0f };

const Material M_NEON{ glm::vec3(0.25f, 0.9f, 1.0f), 0.0f, 1.0f, 3.5f, 0 };

const Material M_ENEMY{ glm::vec3(0.85f, 0.07f, 0.05f), 1.2f, 110.0f, 0.0f, PAT_CRYSTAL };      // 원거리형: 빨간 유리

const Material M_ENEMY_DARK{ glm::vec3(0.35f, 0.03f, 0.03f), 0.9f, 64.0f, 0.0f, 0 };

const Material M_RUSHER{ glm::vec3(0.07f, 0.28f, 0.95f), 1.2f, 110.0f, 0.0f, PAT_CRYSTAL };    // 근접형: 파란 유리

const Material M_RUSHER_VISOR{ glm::vec3(0.55f, 0.8f, 1.0f), 0.0f, 1.0f, 5.0f, 0 };     // 근접형 파편의 빛나는 조각

const Material M_VISOR{ glm::vec3(1.0f, 0.45f, 0.35f), 0.0f, 1.0f, 5.0f, 0 };           // 원거리형 파편의 빛나는 조각

         // 현재 방향으로 회전된 실제 월드

// 점광원 (방 좌표계). 그릴 때 방 회전을 적용하고 카메라에서 가까운 것만 셰이더로 보낸다
struct LightSrc { glm::vec3 pos, col; float range; };


// ===================================================================
// 큐브 월드: 27칸이 각각 정육면체 방 하나
// ===================================================================
const float ROOM_SCALE = 3.9f;     // 한 변 약 180m (오버워치 전투 맵 정도)

                      // 데모(한 변 46) 대비 방 크기 배율
const float ROOM_HALF = 23.0f * ROOM_SCALE;

const glm::vec3 ROOM_C(0.0f, ROOM_HALF, 0.0f);
const float ROOM_FILL = 1.3f;      // 방 안 구조물·적이 퍼지는 범위 배율. 방만 키우고 내용물은 예전(한 변 60m) 그대로 가운데에 둔다

      // 방은 이 점을 중심으로 회전 (바닥은 항상 y = 0)
const glm::vec3 FACE_DIRS[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

const glm::vec3 FACE_COLORS[6] = {
    { 0.85f, 0.14f, 0.14f }, { 1.0f, 0.48f, 0.08f }, { 0.95f, 0.95f, 0.95f },
    { 1.0f, 0.85f, 0.12f }, { 0.12f, 0.68f, 0.25f }, { 0.13f, 0.33f, 0.85f },
};

const int HUB_CELL = 13;

        // (0, 0, 0) 정중앙 칸. 어느 면을 돌려도 위치가 변하지 않는 기차역 허브
const int ARENA_CELL = 26;

      // (1, 1, 1) 꼭짓점 칸. 데모 때 만든 경기장 샘플이 이 칸의 바닥에 놓인다
const int ROOM_WAVES = 3;

const int WAVE_NEXT_AT = 4;             // 남은 적이 이 수 이하가 되면 다음 웨이브가 몰려온다 (핵 앤 슬래시식 물량)
const int ENEMY_BULLET_CAP = 6;         // 적이 많아도 동시에 날아다니는 적 총알은 이만큼까지

           // 칸(방) 번호 기준. 방이 회전해 자리를 옮겨도 클리어 기록은 방을 따라간다

struct Theme { glm::vec3 wall, crate, neon; };

const Theme THEMES[6] = {
    { { 0.88f, 0.86f, 0.82f }, { 0.78f, 0.42f, 0.28f }, { 0.25f, 0.9f, 1.0f } },
    { { 0.55f, 0.65f, 0.5f }, { 0.35f, 0.45f, 0.25f }, { 0.5f, 1.0f, 0.4f } },
    { { 0.85f, 0.72f, 0.52f }, { 0.6f, 0.4f, 0.22f }, { 1.0f, 0.7f, 0.25f } },
    { { 0.7f, 0.8f, 0.92f }, { 0.45f, 0.58f, 0.75f }, { 0.6f, 0.85f, 1.0f } },
    { { 0.5f, 0.32f, 0.3f }, { 0.28f, 0.16f, 0.15f }, { 1.0f, 0.35f, 0.2f } },
    { { 0.62f, 0.55f, 0.78f }, { 0.4f, 0.3f, 0.6f }, { 0.85f, 0.5f, 1.0f } },
};


struct Cubie {
    glm::ivec3 pos;     // -1 ~ 1
    glm::mat3 orient;   // 방 → 큐브 공간 회전. 90도 단위라 원소는 항상 0, 1, -1
};


// 회전된 상자(대각선 선로 등). 축 정렬 상자가 아니라 충돌은 없고 그리기만 한다 (방 좌표계)
struct Decor { glm::mat4 model; Material mat; };


// 선로: 방 좌표계의 직선. 기차 머리는 sMin(벽 속)에서 나와 sMax(반대쪽 벽 속)로 들어간다
struct Track {
    glm::vec3 c, dir;       // 선로 위의 한 점(높이 포함), 진행 방향(단위 벡터. 세로 선로는 위나 아래)
    float sMin, sMax, speed, phase;
    int cars;
};

const float CAR_LEN = 7.0f, CAR_GAP = 0.6f, CAR_W = 2.6f, CAR_H = 3.0f;


// ===================================================================
// 웹스윙(그래플)과 기차 매달리기
// ===================================================================
struct Grapple {
    bool active = false, onTrain = false;
    glm::vec3 anchor{ 0.0f };   // 줄이 걸린 점 (월드)
    float len = 0.0f;           // 줄 길이. 당기면서 줄어든다
    int track = -1, car = 0;
    float side = 1.0f;          // 객차의 어느 옆면에 매달렸는지
    glm::vec3 carLocal{ 0.0f }; // 기차에 건 점 (객차 좌표계). 객차와 함께 움직인다
    float lastS = 0.0f;         // 지난 프레임 객차 위치. 한 바퀴 돌아 처음으로 가면 놓친다
    bool portal = false;        // 열린 포털에 건 줄: 그 포털로 끌려간다
};



// 적 몸체 각 부위의 월드 행렬 (그리기/총구/파편 생성 공용)
// 15조각: 골반·가슴·머리, 팔(위·아래·손) 2, 다리(허벅지·정강이·발) 2. prop = 손에 든 무기·방패 자리
enum EnemyPart { EP_PELVIS, EP_CHEST, EP_HEAD, EP_UARM, EP_FARM = EP_UARM + 2, EP_HAND = EP_FARM + 2,
                 EP_THIGH = EP_HAND + 2, EP_SHIN = EP_THIGH + 2, EP_FOOT = EP_SHIN + 2, EP_COUNT = EP_FOOT + 2 };
struct EnemyRig { glm::mat4 root, part[EP_COUNT], prop; };

const int DRAG_NONE = 0, DRAG_CUBE = 1, DRAG_PENDING = 2, DRAG_SLICE = 3, DRAG_SNAP = 4;


struct SceneLocs {
    GLint model, view, proj, lightVP, normalMat, objColor, Ks, shininess, emissive, pattern;
    GLint sunDir, sunColor, skyAmb, groundAmb, viewPos, fogColor, fogDensity, farPlane, shadowMap;
    GLint pointPos, pointColor, pointPower, alpha;
    GLint objScale, texLayer, texScale, albedoTex, numLights, lightPos, lightCol, lightRange, style;
};

struct Targets {
    int w = 0, h = 0;
    GLuint hdrFbo = 0, hdrColor = 0, hdrNormal = 0, hdrDepth = 0;
    GLuint bloomFbo[2] = { 0, 0 }, bloomTex[2] = { 0, 0 };
};


// ===================================================================
// 인스턴싱: 불투명한 상자/파편은 그리는 즉시 GPU 로 보내지 않고 모았다가, 패스 끝에 메쉬마다 한 번에 그린다.
// 상자 수천 개도 그리기 호출 몇 번으로 끝나 CPU 병목(드로우 콜)이 사라진다
// ===================================================================
struct Inst {
    glm::mat4 m;
    glm::vec4 colorEmis;    // rgb, 자체발광
    glm::vec4 mat;          // ks, shininess, 텍스처 층, 텍스처 크기
    float pattern;
};

struct Batch {
    const Mesh* mesh; GLuint vao = 0; std::vector<Inst> items;
    const GLuint* tex = nullptr;     // 모델 텍스처 3장 (모델 배치만)
    glm::vec3 bc{ 0.0f }; float br = -1.0f;      // 메쉬를 감싸는 구 (방 배치만, 화면 밖이면 건너뛴다)
};
// 방이 build 에서 등록하는 인스턴싱 메쉬 (같은 메쉬를 여러 번 그리면 한 번에). 모델이면 tex 에 모델 텍스처. 방을 옮기면 비워진다
void registerInstanced(const Mesh* mesh, const GLuint* tex = nullptr);
void clearRoomBatches();


// 조명 후보(방 조명 + 달리는 객차의 창 불빛)를 월드로 옮기고, 화면에 영향이 큰 가까운 것부터 MAX 개를 보낸다
const int MAX_LIGHTS = 24;


// ===================================================================
// HUD
// ===================================================================
struct Batch2D {
    std::vector<float> tris;
    void rect(float x, float y, float w, float h, const glm::vec4& c) {
        float v[6][2] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y }, { x + w, y + h }, { x, y + h } };
        for (auto& p : v) tris.insert(tris.end(), { p[0], p[1], c.r, c.g, c.b, c.a });
    }
    void tri(glm::vec2 a, glm::vec2 b, glm::vec2 c, const glm::vec4& col) {
        for (glm::vec2 p : { a, b, c }) tris.insert(tris.end(), { p.x, p.y, col.r, col.g, col.b, col.a });
    }
};


struct Glyph { char c; unsigned char rows[7]; };

const Glyph FONT[] = {
    {'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1',{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2',{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}}, {'3',{0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4',{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5',{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6',{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}}, {'7',{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9',{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'A',{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'B',{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'D',{0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
    {'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}}, {'F',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G',{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I',{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'J',{0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}}, {'L',{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M',{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N',{0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
    {'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q',{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S',{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T',{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'V',{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W',{0x11,0x11,0x11,0x15,0x15,0x15,0x0A}}, {'X',{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y',{0x11,0x11,0x11,0x0A,0x04,0x04,0x04}}, {'Z',{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {':',{0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}}, {'/',{0x00,0x01,0x02,0x04,0x08,0x10,0x00}},
    {'-',{0x00,0x00,0x00,0x1F,0x00,0x00,0x00}}, {'.',{0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {'(',{0x02,0x04,0x08,0x08,0x08,0x04,0x02}}, {')',{0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {'[',{0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}}, {']',{0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}},
    {'+',{0x00,0x04,0x04,0x1F,0x04,0x04,0x00}}, {'%',{0x18,0x19,0x02,0x04,0x08,0x13,0x03}},
    {'<',{0x02,0x04,0x08,0x10,0x08,0x04,0x02}}, {'>',{0x08,0x04,0x02,0x01,0x02,0x04,0x08}},
};


// ===================================================================
// --bench: 장면마다 카메라를 한 바퀴 돌리며 프레임 시간 측정 (수직동기 끔, 매 프레임 glFinish 로 GPU 까지 포함)
// ===================================================================
struct BenchScene {
    const char* name;
    int cell;
    glm::vec3 pos;
    float pitch;
    int extraBoxes;     // 방을 꽉 채우는 스트레스용 추가 상자 수
    bool enemies;
    int waves = 2;      // 적이 있으면 몇 웨이브를 한꺼번에 낼지 (물량전 측정은 많이)
};

const BenchScene BENCH[] = {
    { "HUB floor center", HUB_CELL, glm::vec3(0, 0, 0), 0.25f, 0, false },
    { "HUB balcony L2", HUB_CELL, glm::vec3(0, 26.0f, 24.0f), -0.1f, 0, false },
    { "ROOM 14 + enemies", 14, glm::vec3(0, 0, 0), 0.1f, 0, true },
    { "ROOM 26 arena", ARENA_CELL, glm::vec3(0, 0, 4), 0.1f, 0, true },
    { "ROOM 24 rotated", 24, glm::vec3(0, 0, 0), 0.1f, 0, true },
    { "STRESS 14 +2000 box", 14, glm::vec3(0, 0, 0), 0.2f, 2000, true },
    { "STRESS 14 +8000 box", 14, glm::vec3(0, 0, 0), 0.2f, 8000, true },
    { "SWARM 26 x6 waves", ARENA_CELL, glm::vec3(0, 0, 4), 0.1f, 0, true, 6 },
};

const int BENCH_WARM = 120, BENCH_MEAS = 240;


// 방마다 다른 렌더 스타일. 허브는 실사, 다른 방은 각자 다른 그래픽
enum RenderStyle { STYLE_REAL = 0, STYLE_MINIMAL, STYLE_TOON, STYLE_PIXEL, STYLE_NOIR, STYLE_NEON, STYLE_BLUEPRINT, STYLE_FLAT, STYLE_OW, STYLE_COUNT };   // FLAT: 후처리 없음 (원작 화면 그대로), OW: 오버워치 맵 (AO·블룸·톤·색 보정·FXAA)

const float RIDE_ROPE = 5.5f;

// ===================================================================
// 기본 플레이어 스탯
struct Stats {
    float fireInterval = 0.22f, bulletSpeed = 75.0f;
    float moveMul = 1.0f, sprintMul = 1.0f, jump = 6.5f;
    float focusDrain = 0.22f, focusRegen = 0.12f;
    float grappleRange = 70.0f, dash = 20.0f, pump = 10.0f, swingMax = 28.0f, steer = 8.0f, releasePop = 1.0f;
    int maxHp = 3;
};

// ---------------- 전역 변수 ----------------
extern float tunnelT;                    // 포털로 넘어온 직후 방사형 흐림 터널 (1 → 0, 0.4초)
extern glm::vec3 tunnelColor;            // 지나온 포털 테두리 색
extern float fadeT;                     // 방을 넘어갈 때 화면을 덮는 구멍 빛 (1 → 0)
extern glm::vec3 fadeColor;
extern float arrivalHoleT;              // 도착한 방 벽에 열린 구멍이 닫히는 정도 (1 → 0)
extern glm::vec3 arrivalHolePos, arrivalHoleNormal, arrivalHoleColor;
extern Mesh diskMesh;
extern std::mt19937 rng;
extern Mesh cubeMesh, tetraMesh;
extern GLuint albedoArray;
extern Player player;
extern std::vector<Box> localBoxes;
extern std::vector<Box> boxes;
extern std::vector<LightSrc> localLights;
extern std::vector<LightSrc> fxLights;      // 이번 프레임만 켜는 빛 (능력 이펙트, 세계 좌표). uploadLights 가 쓰고 비운다
extern std::vector<Enemy> enemies;
extern std::vector<Bullet> bullets;
extern std::vector<Shard> shards;
extern std::vector<Spark> sparks;
extern int wave, kills;
extern float waveTimer, waveBannerT, helpT;
extern float timeScale, focusEnergy, globalTime;
extern bool focusActive;
extern float fps;
extern GLFWwindow * gWindow;
extern bool roomCleared[27];
extern Cubie cubies[27];
extern int currentCell;
extern glm::mat3 worldOrient;
extern std::vector<Decor> localDecor;
extern std::vector<Track> tracks;
extern float trainTime;
extern Grapple grap;
extern bool grappleWasDown, testGrapple, grappleAimOK;
extern bool portalArmed;
extern float bannerT;
extern std::string bannerText;
extern bool cubeView;
extern bool enemySeams;     // 적 몸 면 사이 금 선 (Ctrl+8 로 켜고 끔)
extern glm::quat cubeViewQ;
extern int dragMode;
extern double dragStartX, dragStartY, dragLastX, dragLastY, lastClickTime;
extern glm::vec3 grabP;
extern int grabNormalAxis, lastClickCell;
extern glm::ivec3 grabCell;
extern int sliceAxis, sliceLayer;
extern float sliceAngle, sliceTarget;
extern glm::vec2 sliceScreenVel;
extern int hoverCell, hoverAxis, hoverLayer;
extern bool rotAnimActive;
extern float rotAnimT;
extern glm::quat rotAnimFrom;
extern glm::vec3 preTopDir;
extern GLuint sceneProg, shadowProg, skyProg, brightProg, blurProg, compositeProg, hudProg;
extern GLuint emptyVao, hudVao, hudVbo;
extern SceneLocs sl;
extern long long statDrawCalls, statTriangles;
extern GLint shadowModelLoc, shadowVPLoc;
extern GLuint shadowFbo, shadowTex;
extern Targets rt;
extern bool shadowPass;
extern std::vector<Batch> batches;
extern GLuint instVbo;
extern bool batching;
extern GLint sceneInstancedLoc, shadowInstancedLoc;
extern int statLights;
extern GLuint cubeProg;
extern glm::mat4 cubeVP;
extern glm::mat4 sceneVP;      // 이번 프레임 장면 카메라 proj * view (레벨 메쉬가 화면 밖 부분을 건너뛸 때)
extern glm::mat4 shadowLightVP;
extern float sceneProjY;        // 이번 프레임 proj[1][1] (= 1 / tan(시야각/2)). 합성의 화면 공간 AO 가 뷰 공간 위치를 되살릴 때 // 이번 프레임 그림자 빛 행렬 (레벨 메쉬가 그림자 캐시를 다시 그릴지 볼 때)
extern double lastMouseX, lastMouseY;
extern bool firstMouse;

// ===================================================================
// 능력(변신): abilities/ability_N.cpp 파일 하나 = 능력 하나 (ABILITIES.md)
// C 휠 8칸에서 장착, Z 로 해제. 능력 번호 N = 아이템 번호 N-1
// ===================================================================
const int ITEM_COUNT = 13;              // 등록 가능한 능력 수
enum ItemId { ITEM_CAPTAIN = 0 };       // 능력 1
enum AbilityKey { AK_LMB = 0, AK_RMB, AK_Q, AK_E, AK_SHIFT, AK_COUNT };

struct AbilityDecoy {
    glm::vec3 pos;
    float radius, height;
    void (*hit)();
};

struct AbilityDef {
    int id = 0;                         // 1~ITEM_COUNT (파일 이름 ability_N 과 같게)
    const char* name = "";              // 대문자 영문 (HUD 글꼴은 대문자만)
    const char* help = "";              // 장착 직후 뜨는 조작 설명. '\n' 으로 두 줄까지
    bool ready = false;                 // true 여야 랜덤 인카운터에 나온다 (등록된 능력은 디버그 키로 지급 가능)

    // 키를 누른 순간. nullptr 인 키는 기본 플레이어 동작 그대로 (좌클 사격, 우클 웹스윙, Shift 불릿타임, Q·E 없음)
    float (*bodyScale)() = nullptr;
    float (*jumpMul)() = nullptr;
    float (*cameraPitchOffset)() = nullptr;
    void (*lmb)() = nullptr;
    void (*rmb)() = nullptr;
    void (*q)() = nullptr;
    glm::vec2 (*groundVelocity)(float dt, glm::vec2 wish, glm::vec2 adjusted) = nullptr;
    void (*flightVelocity)(float dt, glm::vec3 wish, glm::vec3& velocity) = nullptr;
    void (*e)() = nullptr;
    void (*shift)() = nullptr;
    void (*reload)() = nullptr;
    float (*cameraFovOverride)() = nullptr;
    bool (*hidesFromEnemies)() = nullptr;
    bool (*canUnequip)() = nullptr;
    void (*release)(AbilityKey k) = nullptr;     // 키를 뗀 순간 (위에서 가져간 키만 온다)
    bool sprintSlide = false;           // true: Shift 누르는 동안 달리기 + 착지 슬라이드 (Shift 를 가져간다)

    void (*update)(float dt) = nullptr; // 장착 중 매 프레임 (플레이어 시간). 누르고 있는지는 abilityHeld(키)
    float (*enemyTimeAt)(glm::vec3 pos) = nullptr;
    void (*equip)() = nullptr;          // 장착할 때
    void (*unequip)() = nullptr;        // 해제(Z)하거나 다른 능력으로 바꿀 때
    void (*enterRoom)() = nullptr;      // 장착 중 방을 옮길 때
    void (*reset)() = nullptr;          // 새 판 시작 (장착 여부와 상관없이)
    // 플레이어가 맞기 직전. true 를 돌려주면 피해 없음. b = 날아온 총알(되쏘려면 b->fromPlayer 등을 바꾼다), 근접이면 nullptr
    bool (*onHit)(glm::vec3 incoming, Bullet* b) = nullptr;
    bool (*damageImmune)() = nullptr;
    bool (*onEnvironmentTick)() = nullptr;
    float (*enemyBulletBarrier)(glm::vec3 start, glm::vec3 end) = nullptr;
    float (*moveMul)() = nullptr;       // 이동 속도 배율

    void (*drawWorld)() = nullptr;      // 월드에 그리기 (그림자 패스에서도 불린다: shadowPass)
    void (*drawHand)(const glm::mat4& invView, float bobX, float bobY) = nullptr;   // 1인칭 손 (기본 총 대신)
    void (*drawHud)(Batch2D& b, int w, int h) = nullptr;   // HUD (Shift 를 가져가면 불릿타임 게이지 자리를 써도 된다)
    void (*drawEffects)() = nullptr;    // 반투명 패스 (불투명을 다 그린 뒤, 블렌딩 켜짐·깊이 쓰기 꺼짐·법선 버퍼 막힘). 가산 파티클용
    const AbilityDecoy* (*enemyDecoy)() = nullptr; // 적이 플레이어보다 우선 공격하는 대상
    glm::vec3 (*motionVelocity)(float dt, glm::vec3 velocity) = nullptr; // 일반 이동 충돌을 적용하기 전
    void (*test)() = nullptr;           // --shot 에서 모듈의 입력과 효과를 검사
};
bool registerAbility(const AbilityDef& d);
#define REGISTER_ABILITY(...) static const bool abilityRegistered_ = registerAbility(__VA_ARGS__)
const AbilityDef* findAbility(int item);    // item = 0..ITEM_COUNT-1
const AbilityDef* curAbility();             // 지금 장착한 능력 (없거나 죽었으면 nullptr)
const char* abilityName(int item);
bool abilityOwns(AbilityKey k);             // 지금 능력이 이 키를 가져갔는지 (기본 동작을 막을지)
bool abilityHeld(AbilityKey k);             // 이 키를 누르고 있는지 (테스트는 abilityTestHold 로 흉내)
void abilityKey(AbilityKey k, bool down);   // 입력 → 능력 (main.cpp)
void abilityUpdate(float dt);
bool abilityBlocksHit(glm::vec3 incoming, Bullet* b);
extern bool abilityTestHold[AK_COUNT];

extern int invSlots[8], transformItem, encounterCell, encounterItem, wheelSel;
extern bool encounterPlaced, wheelOpen;
extern glm::vec3 encounterPos, slideVel;
extern float encounterBannerT, slideT;
extern glm::vec2 wheelVec;

// 욘두 화살 (R 칸 소모품)
struct Arrow {
    bool active = false;
    float t = 0.0f;                 // 남은 시간
    glm::vec3 pos{ 0.0f }, dir{ 0, 0, -1 };
    int kills = 0, curveKills = 0, dashes = 0, maxLine = 0;   // 휘며 맞힌 수, 직선 관통 횟수, 한 직선에 꿴 최대 수
    int phase = 0;                  // 0 휘어 날기, 1 일직선 관통
    bool idle = false;              // 적이 없어 제자리에서 떠는 중
    float curveT = 0.0f, dashLeft = 0.0f;   // 못 맞히고 휜 시간, 남은 직선 거리
    int rowN = 1;                   // 노리는 줄에 선 적 수와 줄 끝 적의 자리
    glm::vec3 rowPos{ 0.0f };
    std::vector<glm::vec3> trail;   // 꼬리 (최근 위치, 앞이 최신)
};
extern int arrowCount;
extern bool arrowPickupActive;
extern glm::vec3 arrowPickupPos;
extern Arrow arrow;
extern const int ARROW_MAX;
extern const float ARROW_TIME;

inline constexpr Stats stats{};

// ---------------- 함수 ----------------
void resetTransform();
void placeEncounter();
extern int encounterNoticeCell;
bool hasEncounterInRoom(int cell);
void startEncounter(int cell, int item);
void recordAbilityRoomClear();
void giveStartingAbility();
void resetAbilityState();
bool nearEncounter();
void collectEncounter();
void equipItem(int item);
void debugGiveItem(int item);
void revertTransform();
void equipFirstItem();
void cKeyDown();
void cKeyUp();
void updateWheel();
void wheelScroll(int direction);
void editWheelSlot(bool remove);
extern int reserveSelection;
void wheelMouse(double dx, double dy);
void onEnterRoomTransform();
void damageEnemy(Enemy& e, float dmg, glm::vec3 hitDir);
void buildCapShield();
void drawCapShield(const glm::mat4& M);
void resetItems();
void onEnterRoomItems();
void scheduleArrowDrop(int atKill);
void onEnemyKilledItems(glm::vec3 pos);
void debugGiveArrow();
void useArrow();
void updateArrow(float dt);
void tryInteract();
inline void placeAugmentPickup() {}  // 04번 방 회전 코드와의 호환용.
int styleForCell(int cell);
const char* styleName(int style);
glm::vec3 styleTint(int style);
Mesh buildDisk(int segments);
glm::vec3 trackWallNormal(const Track& t, bool exitSide);
glm::vec3 trackWallPoint(const Track& t, bool exitSide);
int trackDestination(const Track& t);
float holeOpen(const Track& t, bool exitSide);
void drawHoles();
void travelTo(int id, glm::vec3 D, bool viaTrain = false);
bool portalAim();
int portalAimCell();     // 조준한 열린 포털 너머 칸 (없으면 -1)
float frand(float a, float b);
std::string filetobuf(const char* file);
GLuint compileShader(GLenum type, const std::string& src, const char* name);
GLuint makeProgram(const char* vsFile, const char* fsFile);
GLint U(GLuint p, const char* name);
void pushVert(std::vector<float>& v, glm::vec3 p, glm::vec3 n);
void pushTri(std::vector<float>& v, glm::vec3 a, glm::vec3 b, glm::vec3 c);
void pushQuad(std::vector<float>& v, glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3);
Mesh uploadMesh(const std::vector<float>& data);
Mesh buildCube();
Mesh buildTetra();
float thash(int x, int y, int seed);
float tnoise(float x, float y, int period, int seed);
float tfbm(float u, float v, int baseFreq, int seed);
float gridDist(float u, int cells);
glm::vec4 texel(int layer, float u, float v);
void createTextures();
void addBox(glm::vec3 c, glm::vec3 s, const Material& m, bool solid = true);
glm::mat3 quarterTurn(int axis, int turns);
void initCube();
std::vector<glm::ivec3> solveMoves();          // 맞춘 상태로 되돌리는 (축, 줄, 회수) 순서
extern int scrambleTurns;                        // 새 판에서 섞는 수 (측정·테스트 모드는 0: 늘 같은 배치)
void scrambleCube(int turns);                   // 새 판: 바깥 줄만 무작위로 돌린다 (허브는 가운데 그대로)
int cubieAt(glm::ivec3 p);
void turnSlice(int axis, int layer, int turns);
void addFaceProps(int face, std::mt19937& r, const Theme& t);
glm::mat4 roomToWorld();
glm::mat4 trackFrame(const Track& t, float s, float yOff);
float carS(const Track& t, int i);
bool carVisible(const Track& t, float s);
void buildHub();
void clearPortalZones();
void buildLocalWorld(int cell);
void rebuildWorld();
bool segAABB(glm::vec3 p0, glm::vec3 p1, glm::vec3 bmin, glm::vec3 bmax, float& tHit);
bool segHitsCylinder(glm::vec3 p0, glm::vec3 p1, glm::vec3 base, float r, float h);
bool segmentBlocked(glm::vec3 p0, glm::vec3 p1, float* tOut = nullptr);
void pushOutCircle(glm::vec3& p, float r, const Box& b);
bool circleOverlapsBoxXZ(glm::vec3 p, float r, const Box& b);
float groundHeightAt(glm::vec3 p, float r);    // 발밑 가장 높은 윗면. 없으면 0 (바닥이 열린 면이면 VOID_Y)
float standHeightAt(glm::vec3 p, float r);     // 물건 놓을 높이: 발밑 → 없으면 플레이어 높이에서 아래로 → 그래도 없으면 p.y
bool spotIsFree(glm::vec3 p, float r);
// 열린 방(가벽 없음, 바닥 한 면만): rooms/blockout.h 의 bo::shell 이 켠다. 2·8번처럼 addRoomShell 을 직접 부르는 방은 닫힌 방
extern bool roomOpen;
// 방 반경 (방 가운데 ROOM_C 에서 세 축 모두 같은 거리). 기본은 ROOM_HALF. 원본 크기 그대로 가져온 맵이 더 넓으면 방 build 에서 키운다
// (킹스 로우). 경계·넘어가기·적 생성·떨어짐·포털 자리가 이 값을 따른다. 세 축이 같아서 큐브가 어떻게 돌아도 맞다
extern float roomExtent;
// 정사각형이 아닌 방: 방 좌표 축마다 반경 (x, y, z). 0 이면 세 축 모두 roomExtent. 쓰는 방은 roomExtent 를 셋 중 가장 큰 값으로 둔다
// (하늘·그림자·격자는 roomExtent). 큐브가 돌면 축이 바뀌므로 경계는 roomHalf() (월드 축) 로 잰다
extern glm::vec3 roomHalfLocal;
glm::vec3 roomHalfL();         // 방 좌표 축마다 반경
glm::vec3 roomHalf();          // 월드 축마다 반경 (worldOrient 로 돌린 것)
extern unsigned worldGen;      // rebuildWorld 마다 하나씩 (상자 목록이 바뀐 것을 알아채는 캐시용)
extern bool faceSolid[6];                       // 월드 면(FACE_DIRS 순서)이 막혀 있는지. 닫힌 방은 전부 true
// 방 경계: 막힌 면은 막고, 열린 면은 반대쪽에서 다시 나온다 (위아래·옆 이어붙이기). 넘어갔으면 true
bool wrapInRoom(glm::vec3& p, glm::vec3& v, float r, float h, int* face = nullptr);   // face: 나간 면 (FACE_DIRS 번호)
// 상자 격자 (world.cpp): lo~hi 상자(월드)와 겹칠 수 있는 boxes 번호. 충돌 상자가 수천 개인 방(16번)에서도 가까운 것만 본다.
// 돌려받은 목록은 다음 호출 몇 번 뒤에 덮어써지므로 바로 돈다: for (int i : nearBoxes(lo, hi)) { const Box& b = boxes[i]; ... }
const std::vector<int>& nearBoxes(glm::vec3 lo, glm::vec3 hi);
glm::vec3 forwardDir();
glm::vec3 eyePosition();
void spawnSparks(glm::vec3 p, glm::vec3 color, int n, float speed);
void spawnWave();
void resetGame();
glm::mat4 carWorld(int k, int i);
bool castGrapple(glm::vec3 o, glm::vec3 d, Grapple& out);
void releaseGrapple();
void ropeDash();
void tryGrapple();
bool portalsOn();
std::string roomTitle(int cell);        // 방 이름 (RoomDef.name, 허브는 HUB). 배너·포털 조준 글자 공용
glm::vec3 portalWorldPos(glm::vec3 D);  // 지금 방에서 월드 방향 D 쪽 포털 가운데 (월드 좌표)
bool portalCustom();                    // 지금 방이 포털 자리를 따로 정했는지
glm::vec3 portalColor(glm::vec3 D);     // 월드 방향 D 포털의 테두리 색 (그 방 면의 FACE_COLORS)
int portalTarget(glm::vec3 D);
void restartRun();
void respawnInRoom();
void updatePortals();
void updateTrainRide(float dt);
EnemyRig enemyRig(const Enemy& e);
float enemyScale(const Enemy& e);
glm::vec3 enemyMuzzle(const Enemy& e);
void killEnemy(Enemy& e, glm::vec3 hitDir);
bool shieldBlocks(const Enemy& e, glm::vec3 hitDir);   // 방패병 정면으로 들어온 공격은 막힌다
// 적 해금 (enemyunlock.cpp): 얻은 능력에 따라 나오는 적이 늘고(강화형 포함), 가끔 돌연변이가 섞인다
std::string refreshEnemyUnlocks();      // 방에 들어갈 때. 새로 풀린 적 이름들 (없으면 빈 문자열)
int enemyUnlockLevel(int k);            // k = debugSpawnEnemy 번호 (9 = 돌연변이). 0 잠김 1 풀림 2 강화형도
std::vector<int> waveEnemyKinds(int wave, int count);
bool enemyEliteRoll(int k);
float mutantChance();
void resetEnemyUnlocks();
bool abilityObtained(int item);         // transform.cpp
float snipeCharge(const Enemy& e);      // 저격수가 쏘기까지 조준하는 시간 (강화형은 짧다)
void debugSpawnEnemy(int k);    // 디버그 (Ctrl+1~7): 1 돌격병 2 사수 3 투척병 4 저격수 5 방패병 6 드론 7 자폭병
void debugClearAllRooms();       // 디버그 (Shift+6): 모든 방 클리어 → 큐브 조립 연출
void debugClearRoom();           // 디버그 (Shift+5): 현재 전투 방 즉시 클리어
// 허브 최종 보스 "거울 관리자" (rooms/hub_boss.cpp, BOSS.md)
void updateBoss(float dt);                      // update() 에서 매 프레임 (적·총알 다음)
void drawBoss();                                // drawWorld 에서 (그림자 패스 포함)
void drawBossHud(Batch2D& b, int w, int h);
void drawBossEnding(Batch2D& b, int w, int h);  // 보스 처치 뒤 엔딩 자막 (HUD 맨 위에)
void resetBoss(bool newRun);                    // 방 이동(false), 새 판(true)
void debugStartBoss();                          // Ctrl+9
void debugBossSkip();                           // Ctrl+0: 지금 고리를 바로 깬다
float bossProxyScale(const Enemy& e);           // 거울 대리 적의 맞는 원기둥 배율
float bossGloom();                              // 0~1: 보스전 동안 허브 해·하늘빛을 줄이는 정도 (render.cpp)
bool bossShotStep(int w, int h, int phase, const std::string& dir);   // --bossshot 페이즈 [폴더]
void hurtPlayer();
void hurtPlayerFromEnvironment();
void firePlayer();
void updatePlayer(float dt);
void updateEnemies(float dt);
void updateBullets(float dt);
void updateDebris(float dt);
glm::mat4 cubeModel();
glm::mat4 cubeViewProj();
glm::vec2 cubeToWindow(glm::vec3 p);
bool pickCube(double mx, double my, glm::vec3& hit, int& normalAxis);
glm::ivec3 cellFromHit(glm::vec3 p);
void updateHover(double mx, double my);
glm::vec2 screenVelocity(glm::vec3 p, int axis);
void cubeMouseDown(double mx, double my);
void cubeMouseMove(double mx, double my);
void cubeMouseUp(double mx, double my);
void updateCubeView(float dt);
void openCubeView();
void applyCubeToWorld();
void leaveCubeInput();
void closeCubeView();
// 방 26개를 다 깨면 큐브 화면에서 섞은 순서를 거꾸로 돌려 맞추고, 허브를 빛낸다. hubBeacon 은 보스를 깰 때까지 켜져 있다
void startAssembly();
extern bool assembling, hubBeacon;
void enterCell(int id);
void update(float realDt);
GLuint makeTex(int w, int h, GLenum internalFmt, GLenum fmt, GLenum type);
void createShadowMap();
void createTargets(int w, int h);
void createInstancing();
void flushBatches();
void drawMesh(const Mesh& mesh, const glm::mat4& m, const Material& mat);
glm::mat4 TRS(glm::vec3 t, glm::vec3 s);
glm::mat4 orientTo(glm::vec3 dir);
void drawEnemy(const Enemy& e);
void drawPart(const glm::mat4& m, const Material& mat);
void drawTrains();
// 열차 모델 (trainmodel.cpp)
extern bool useTrainModel;
extern bool godMode;                    // 디버그 무적 (Shift + 4)
void createTrainModel();
bool trainModelOn();
void drawTrainCar(const glm::mat4& C, bool first, bool last);

// ===================================================================
// 외부 모델 (model.cpp): tools/bake_model.py 가 만든 파일을 읽는다
// ===================================================================
struct Model {
    Mesh mesh;
    GLuint tex[3] = { 0, 0, 0 };    // 색, ORM(G 거칠기, B 금속), 노멀
    glm::vec3 bmin{ 0.0f }, bmax{ 0.0f };
    bool ok = false, pinned = false;
    int gen = 0;
};
struct ModelInst { Model* model; glm::mat4 local; Material mat; };
extern std::vector<ModelInst> localModels;
Model* loadModel(const std::string& dir, const std::string& name, bool pinned = false);   // 실패하면 nullptr
void preloadModels(const std::string& dir, const std::vector<std::string>& names);       // 방 build 맨 앞: 텍스처를 한꺼번에 병렬 디코딩
GLuint loadTexture2D(const std::string& path, bool clamp, bool nearest = false);   // PNG/JPEG 한 장 → GL 텍스처 (실패하면 0)
// 통째로 가져온 레벨 메쉬 (levelmesh.cpp, tools/bake_level_room.py 결과). 방 셰이더는 "rooms/level_mesh.frag"
struct LevelMesh;
LevelMesh* loadLevelMesh(const std::string& dir, const std::string& name);   // 처음 한 번 읽고 계속 둔다. 실패하면 nullptr
void addLevelCollision(const LevelMesh* m);                                    // localBoxes 에 보이지 않는 충돌 상자 (build 에서)
bool decodeImageRGBA(const std::string& path, std::vector<uint8_t>& px, unsigned& w, unsigned& h);   // GL 없이 픽셀만 (작업 스레드용)
GLuint uploadTexture2D(const std::vector<uint8_t>& px, unsigned w, unsigned h, bool clamp, bool nearest);   // 푼 픽셀 → loadTexture2D 와 같은 텍스처
void addLevelLights(const std::string& dir, const std::string& name);   // <이름>_lights.bin 점광원을 localLights 에 (방 좌표)
void drawLevelMesh(const LevelMesh* m, const glm::mat4& W, float sunWeight, int light = 0);  // sunWeight: 우리 해·그림자 비중 (실내 0, 바깥 1), light: 0 원작 정점 음영, 1 오버워치 밤, 2 오버워치 저녁
void drawSkyDome(int pattern);   // 방 draw 맨 처음에: 카메라를 감싸는 하늘 (level_mesh.frag 무늬 13 칼바람, 14 지옥)
Material modelMaterial(glm::vec3 tint = glm::vec3(1.0f));
void addModel(Model* m, const glm::mat4& local, const Material& mat, bool collide = true);
void drawModel(const Model* m, const glm::mat4& M, const Material& mat);
void drawRoomModels();
void beginModelBuild();
void endModelBuild();
void setModelSamplers(GLuint prog);

// ===================================================================
// 방 모듈 (rooms.cpp, rooms/room_NN.cpp). 만드는 법은 ROOMS.md
// ===================================================================
struct RoomDef {
    int cell = -1;
    const char* name = "";
    const char* frag = nullptr;         // 방 전용 장면 셰이더 ("rooms/room_NN.frag"). nullptr 이면 scene_fragment.glsl
    void (*build)() = nullptr;          // localBoxes / localDecor / localLights / 모델을 채운다 (방 좌표계, 바닥 y = 0)
    void (*update)(float dt) = nullptr; // 매 프레임 (선택)
    void (*draw)() = nullptr;           // 장면을 그릴 때 추가로 (선택. shadowPass 면 그림자 패스)
    int style = -1;                     // 후처리 스타일 (RenderStyle). -1 이면 칸 번호로 정해진 기본
    const glm::vec3* portals = nullptr; // 포털 6개 자리 (방 좌표, FACE_DIRS 순서 +x -x +y -y +z -z). nullptr 이면 벽 가운데.
                                        // 방 안쪽 빈 공중에 두면 떠 있는 고리로 그려지고, 다른 방에서 넘어오면 그 고리 앞에 선다
    const char* post = nullptr;         // 방 전용 후처리(합성) 셰이더 ("rooms/room_NN_post.glsl"). nullptr 이면 composite_fragment.glsl
};
bool registerRoom(const RoomDef& d);
const RoomDef* findRoom(int cell);
#define REGISTER_ROOM(...) static const bool roomRegistered_ = registerRoom(__VA_ARGS__)
void addRoomShell(glm::vec3 wall, glm::vec3 floor, bool open = false);   // open: 바닥 한 면만 만들고 roomOpen 을 켠다
extern GLuint defaultSceneProg;
void loadSceneLocs();
void useRoomProgram(int cell);
GLuint postProgramFor(int cell);

// 적 몸 메쉬 (enemymesh.cpp)
extern Mesh enemyPartMesh[EP_COUNT], droneBodyMesh, bladeMesh, shieldMesh, grenadeMesh, bottleMesh;
// 조각마다 파편을 뿌릴 상자 (관절 좌표계): 가운데, 반 크기
extern const glm::vec3 ENEMY_PART_C[EP_COUNT], ENEMY_PART_H[EP_COUNT];
void buildEnemyMeshes();
void drawPortals(int fw, int fh);   // 합성 뒤 화면 위에 (render.cpp)
void drawWorld(bool withEffects);
void uploadLights(glm::vec3 eye);
void drawTransparent(glm::vec3 eye);
void drawViewModel(const glm::mat4& view);
void drawFullscreen();
void drawCubePart(const glm::mat4& m, glm::vec3 color, float emissive);
void drawBoxEdges(const glm::mat4& m, glm::vec3 c, glm::vec3 half, float thick, glm::vec3 color);
void renderCubeView(int w, int h);
void renderFrame(int w, int h);
const unsigned char* glyphFor(char ch);
float textWidth(const std::string& s, float scale);
void drawText(Batch2D& b, float x, float y, float s, const std::string& str, const glm::vec4& col);
void drawTextCentered(Batch2D& b, float cx, float y, float s, const std::string& str, const glm::vec4& col);

// 설정 창 (ESC): 그래픽·조작 설정. settings.cpp, settings.ini 에 저장
struct GfxSettings {
    int preset = 2;                 // 0 낮음 1 중간 2 높음 3 최고 4 사용자
    float renderScale = 1.0f;       // 3D 장면을 그리는 해상도 비율 (HUD 는 그대로)
    float lodDist = 90.0f;          // 이 거리 밖의 방 모델은 단순한 상자로 (방이 lodDist 를 읽는다)
    bool shadows = true, bloom = true, vsync = true;
    float fov = 75.0f, sens = 1.0f;
    float volume = 0.8f;            // 소리 전체 볼륨 0~1
};
extern GfxSettings gfx;
extern bool settingsOpen;
void loadSettings();                // 시작할 때 settings.ini 를 읽어 적용
void settingsKey(int key);          // 설정 창이 열려 있을 때의 키
void drawSettings(Batch2D& b, int w, int h);
void renderHUD(int w, int h);
void renderCubeHUD(int w, int h);
void flushHUD(Batch2D& b, int w, int h);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void cursor_callback(GLFWwindow* window, double x, double y);
void aimAt(glm::vec3 p);
void shotScript(int frame, int w, int h);
void benchSetup(const BenchScene& s);
bool benchStep(float frameMs);
bool loadTimeStep(const std::vector<int>& cells);
extern double lastUpdateMs, lastRenderMs, lastHudMs;
extern bool loadTimeFinish;     // --loadtime: 들어가는 시간을 잴 때만 프레임마다 glFinish (플레이 구간은 실제 게임처럼 CPU·GPU 가 겹쳐 돈다)   // 이번 프레임 CPU 시간: update, renderFrame, renderHUD
extern double gpuMs[4];
extern bool gpuTiming;                             // GPU 시간: 그림자, 장면, 블룸, 합성 (render.cpp)                         // 이번 프레임 update() 시간 (--loadtime 측정)   // --loadtime: 방 들어가는 시간·첫 프레임 시간 (tests.cpp)
extern double loadStat[6];                          // 레벨 읽기 단계별 ms: 파일+압축 해제, 텍스처 디코딩, GPU 업로드, 충돌, 전체, (예비)
bool tourStep(int frame, int w, int h, const std::vector<int>& only, bool thumbs = false);
extern bool thumbShot;     // --thumbs: HUD·손·포털 없이 방 그림만 (포털 막 썸네일용)
void saveScreenshot(int w, int h, const std::string& path);
bool viewshotStep(int w, int h, int ability, const std::string& action, const std::string& dir);   // --viewshot N 동작 [폴더]
int main(int argc, char** argv);

// 소리 (audio.cpp, XAudio2). name "tracer/fire" = assets/sounds/tracer/fire.wav, 없으면 fire1.wav, fire2.wav ... 중 무작위. 사용법 ABILITIES.md "소리"
void initAudio();
void shutdownAudio();
void updateAudio(float dt);                                                    // 매 프레임: 볼륨 설정, 3D 소리 좌우·거리 갱신
void preloadSound(const std::string& name);                                    // 미리 읽기 (안 해도 처음 재생할 때 읽는다)
void playSound(const std::string& name, float volume = 1.0f, float pitch = 1.0f);                                  // 2D (내 무기·UI)
void playSoundAt(const std::string& name, glm::vec3 pos, float volume = 1.0f, float pitch = 1.0f, float maxDist = 140.0f);  // 3D: 거리 감쇠 + 카메라 기준 좌우
int loopSound(const std::string& name, float volume = 1.0f, float pitch = 1.0f);                                   // 반복. 돌려준 번호로 멈춘다 (0 = 실패)
int loopSoundAt(const std::string& name, glm::vec3 pos, float volume = 1.0f, float pitch = 1.0f, float maxDist = 140.0f);
void moveSound(int id, glm::vec3 pos);                                         // 3D 반복 소리 위치 옮기기
void setSoundVolume(int id, float volume, float pitch = 1.0f);
void stopSound(int id);
void stopAllSounds();
int soundTest(int argc, char** argv);                                          // Cube.exe --soundtest [이름 ...]

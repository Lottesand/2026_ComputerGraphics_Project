// 입력 콜백과 메인 루프
#include "cube.h"

// ===================================================================
// 입력 / main
// ===================================================================
double lastMouseX = 0.0, lastMouseY = 0.0;

bool firstMouse = true;

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    // 디버그: Alt 를 누른 채 숫자패드로 방 번호(0~26)를 치고 Alt 를 떼면 그 방으로 (큐브 화면 더블클릭과 같은 자리)
    static int altCell = -1;
    if (action == GLFW_PRESS && (mods & GLFW_MOD_ALT) && key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9) {
        altCell = (std::max(altCell, 0) * 10 + (key - GLFW_KEY_KP_0)) % 100;
        return;
    }
    if (action == GLFW_RELEASE && (key == GLFW_KEY_LEFT_ALT || key == GLFW_KEY_RIGHT_ALT)) {
        if (altCell >= 0 && altCell < 27 && !settingsOpen && !assembling) {
            if (cubeView) enterCell(altCell);
            else travelTo(altCell, glm::vec3(0.0f));
            firstMouse = true;
        }
        altCell = -1;
        return;
    }
    if (key == GLFW_KEY_C && action == GLFW_RELEASE) { cKeyUp(); return; }   // C 를 뗄 때 장착 (짧게 / 휠)
    if (!cubeView && !settingsOpen && !titleOpen && (action == GLFW_PRESS || action == GLFW_RELEASE)) {
        // 능력 키 (Q, E, 왼쪽 Shift) → 지금 능력에 전달
        AbilityKey ak = key == GLFW_KEY_Q ? AK_Q : key == GLFW_KEY_E ? AK_E : key == GLFW_KEY_LEFT_SHIFT ? AK_SHIFT : AK_COUNT;
        if (ak != AK_COUNT) { abilityKey(ak, action == GLFW_PRESS); return; }
    }
    if (action != GLFW_PRESS) return;
    if (settingsOpen) { settingsKey(key); firstMouse = true; return; }
    if (titleOpen) { titleKey(key); firstMouse = true; return; }
    if (cubeView) {
        if (assembling) return;         // 조립 연출은 끝까지 본다
        bool idle = dragMode == DRAG_NONE;
        if ((key == GLFW_KEY_TAB || key == GLFW_KEY_ESCAPE) && idle) { closeCubeView(); firstMouse = true; }
        else if (key == GLFW_KEY_ENTER && idle && hoverCell >= 0) { enterCell(hoverCell); firstMouse = true; }
        else if (key == GLFW_KEY_R && idle) initCube();
        return;
    }
    if (key == GLFW_KEY_ESCAPE) settingsOpen = true;      // 설정 창 (게임 멈춤, 종료도 여기서)
    else if (key == GLFW_KEY_R) {
        // R = 소모품(욘두 화살). 죽었을 때는 다시 하기, Shift + R 은 언제든 처음부터
        if (mods & GLFW_MOD_SHIFT) restartRun();
        else if (player.dead) respawnInRoom();
        else if (const AbilityDef* ability = curAbility(); ability && ability->reload) ability->reload();
        else useArrow();
    }
    else if (key >= GLFW_KEY_1 && key <= GLFW_KEY_7 && (mods & GLFW_MOD_CONTROL)) debugSpawnEnemy(key - GLFW_KEY_0);   // 디버그: 적 7종을 앞에 하나씩
    else if (key == GLFW_KEY_8 && (mods & GLFW_MOD_CONTROL)) enemySeams = !enemySeams;     // 적 몸 금 선 켜기·끄기
    else if (key == GLFW_KEY_9 && (mods & GLFW_MOD_CONTROL)) debugStartBoss();     // 디버그: 허브 보스 바로 시작
    else if (key == GLFW_KEY_0 && (mods & GLFW_MOD_CONTROL)) debugBossSkip();      // 디버그: 지금 거울 고리(레이드면 기둥) 바로 깨기
    else if (key == GLFW_KEY_2 && (mods & GLFW_MOD_SHIFT)) debugGiveArrow();     // 디버그: 욘두 화살 +1
    else if (key == GLFW_KEY_3 && (mods & GLFW_MOD_SHIFT)) useTrainModel = !useTrainModel;     // 디버그: 열차 모델 ↔ 상자 열차
    else if (key == GLFW_KEY_4 && (mods & GLFW_MOD_SHIFT)) godMode = !godMode;               // 디버그: 무적 켜기/끄기
    else if (key == GLFW_KEY_5 && (mods & GLFW_MOD_SHIFT)) debugClearRoom();
    else if (key == GLFW_KEY_6 && (mods & GLFW_MOD_SHIFT)) debugClearAllRooms();   // 디버그: 모든 방 클리어 → 큐브 조립 연출
    else if (key == GLFW_KEY_F) tryInteract();
    else if (key == GLFW_KEY_1 && (mods & GLFW_MOD_SHIFT)) debugGiveItem(ITEM_CAPTAIN);   // 디버그: 캡틴 방패 지급
    else if (key == GLFW_KEY_F12 && (mods & GLFW_MOD_SHIFT)) debugGiveItem(12);
    else if (key >= GLFW_KEY_F1 && key < GLFW_KEY_F1 + ITEM_COUNT) debugGiveItem(key - GLFW_KEY_F1);
    else if (key == GLFW_KEY_C) cKeyDown();
    else if (key == GLFW_KEY_Z) revertTransform();
    else if (key == GLFW_KEY_TAB && !rotAnimActive) openCubeView();
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (settingsOpen) return;
    if (titleOpen) {
        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) { titleMouse(mx, my, true); firstMouse = true; }
        return;
    }
    if (!cubeView) {
        if (wheelOpen && action == GLFW_PRESS) {
            if (button == GLFW_MOUSE_BUTTON_LEFT || button == GLFW_MOUSE_BUTTON_RIGHT)
                editWheelSlot(button == GLFW_MOUSE_BUTTON_RIGHT);
            return;
        }
        // 좌클·우클 → 지금 능력 (가져가지 않은 버튼은 game.cpp 가 기본 동작으로 처리)
        if (button == GLFW_MOUSE_BUTTON_LEFT || button == GLFW_MOUSE_BUTTON_RIGHT)
            abilityKey(button == GLFW_MOUSE_BUTTON_LEFT ? AK_LMB : AK_RMB, action == GLFW_PRESS);
        return;
    }
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    double mx, my;
    glfwGetCursorPos(window, &mx, &my);
    if (action == GLFW_PRESS) {
        cubeMouseDown(mx, my);
    } else if (action == GLFW_RELEASE) {
        cubeMouseUp(mx, my);
        if (!cubeView) firstMouse = true;   // 더블클릭으로 칸에 들어간 경우
    }
}

// 마우스 한 칸(raw count) 당 회전(rad). 감도 1.0 = 800 DPI 에서 한 바퀴 약 20cm (보통 FPS 기본값 정도)
static const float MOUSE_RAD = 0.001f;

void cursor_callback(GLFWwindow* window, double x, double y) {
    if (settingsOpen) return;
    if (titleOpen) { titleMouse(x, y, false); return; }
    if (cubeView) {
        cubeMouseMove(x, y);
        return;
    }
    if (firstMouse) { lastMouseX = x; lastMouseY = y; firstMouse = false; }
    double dx = x - lastMouseX, dy = y - lastMouseY;
    lastMouseX = x;
    lastMouseY = y;
    if (player.dead || fabs(dx) > 300.0 || fabs(dy) > 300.0) return;   // 커서 캡처 직후 튐 무시
    if (wheelOpen) { wheelMouse(dx, dy); return; }      // 휠이 열려 있으면 시점 대신 칸 고르기
    player.yaw += (float)dx * MOUSE_RAD * gfx.sens;
    player.pitch = glm::clamp(player.pitch - (float)dy * MOUSE_RAD * gfx.sens, -1.45f, 1.45f);
}

int main(int argc, char** argv) {
    bool shotMode = argc > 1 && std::string(argv[1]) == "--shot";
    bool benchMode = argc > 1 && std::string(argv[1]) == "--bench";
    bool thumbMode = argc > 1 && std::string(argv[1]) == "--thumbs";   // 포털 막 썸네일 원본 (thumb_NN_k.ppm → tools/portal_thumbs.py)
    thumbShot = thumbMode;
    bool tourMode = thumbMode || (argc > 1 && std::string(argv[1]) == "--tour");     // 방마다 네 장면 찍기 (--tour 2 8 = 그 칸만)
    bool loadMode = argc > 1 && std::string(argv[1]) == "--loadtime"; // 방 들어가는 시간 재기 (--loadtime 12 19)
    bool viewMode = argc > 2 && std::string(argv[1]) == "--viewshot";   // --viewshot 6 lmb [폴더]: 1인칭 화면 몇 장
    bool bossMode = argc > 1 && std::string(argv[1]) == "--bossshot";   // --bossshot 3 [폴더]: 허브 보스 그 페이즈(0~5) 화면 3장 + 자체 검사
    std::vector<int> loadCells;
    for (int i = 2; loadMode && i < argc; ++i) loadCells.push_back(atoi(argv[i]));
    gpuTiming = loadMode || tourMode;     // tour 도 GPU 패스별 시간을 찍는다
    std::vector<int> tourCells;
    for (int i = 2; tourMode && i < argc; ++i) tourCells.push_back(atoi(argv[i]));
    int benchW = argc > 3 ? atoi(argv[2]) : 1280, benchH = argc > 3 ? atoi(argv[3]) : 720;
    int frameCount = 0;
    if (argc > 1 && std::string(argv[1]) == "--soundtest") return soundTest(argc, argv);   // 창 없이 소리만
    if (!glfwInit()) return -1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(benchMode ? benchW : 1280, benchMode ? benchH : 720, "Cube", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    gWindow = window;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(benchMode || tourMode || loadMode ? 0 : 1);     // 측정 모드는 수직동기 끔 (실제 fps)
    if (!benchMode && !tourMode && !shotMode && !loadMode && !viewMode) loadSettings();
    if (benchMode || tourMode || shotMode || loadMode || viewMode) scrambleTurns = 0;     // 테스트는 맞춘 큐브에서 (방 방향에 따라 결과가 흔들리지 않게)     // 측정·테스트는 기본 설정 그대로

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glfwSetKeyCallback(window, key_callback);
    glfwSetCursorPosCallback(window, cursor_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        if (wheelOpen && !settingsOpen && !titleOpen && !cubeView && y != 0.0) wheelScroll(y > 0.0 ? 1 : -1);
    });
    titleOpen = !benchMode && !tourMode && !shotMode && !loadMode && !viewMode;     // 측정·테스트는 타이틀 없이 바로
    glfwSetInputMode(window, GLFW_CURSOR, titleOpen ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    sceneProg = makeProgram("scene_vertex.glsl", "scene_fragment.glsl");
    shadowProg = makeProgram("shadow_vertex.glsl", "shadow_fragment.glsl");
    skyProg = makeProgram("post_vertex.glsl", "sky_fragment.glsl");
    brightProg = makeProgram("post_vertex.glsl", "bright_fragment.glsl");
    blurProg = makeProgram("post_vertex.glsl", "blur_fragment.glsl");
    compositeProg = makeProgram("post_vertex.glsl", "composite_fragment.glsl");
    hudProg = makeProgram("hud_vertex.glsl", "hud_fragment.glsl");
    cubeProg = makeProgram("cube_vertex.glsl", "cube_fragment.glsl");
    if (!sceneProg || !shadowProg || !skyProg || !brightProg || !blurProg || !compositeProg || !hudProg || !cubeProg) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    defaultSceneProg = sceneProg;
    loadSceneLocs();
    shadowModelLoc = U(shadowProg, "model");
    shadowVPLoc = U(shadowProg, "lightVP");
    shadowInstancedLoc = U(shadowProg, "instanced");

    cubeMesh = buildCube();
    tetraMesh = buildTetra();
    buildEnemyMeshes();
    createInstancing();
    diskMesh = buildDisk(48);
    buildCapShield();
    glGenVertexArrays(1, &emptyVao);
    glGenVertexArrays(1, &hudVao);
    glGenBuffers(1, &hudVbo);
    glBindVertexArray(hudVao);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    createShadowMap();
    double texT0 = glfwGetTime();
    createTextures();
    createTrainModel();
    std::cout << "[info] textures " << TEX_COUNT << " x " << TEX_SIZE << "^2 generated in " << (int)((glfwGetTime() - texT0) * 1000) << " ms\n"
              << "[info] GPU " << (const char*)glGetString(GL_RENDERER) << " / GL " << (const char*)glGetString(GL_VERSION) << "\n";
    cubeViewQ = glm::angleAxis(0.5f, glm::vec3(1, 0, 0)) * glm::angleAxis(-0.6f, glm::vec3(0, 1, 0));
    if (!benchMode && !tourMode && !shotMode && !loadMode && !viewMode) initAudio();     // 측정·테스트는 소리 없이
    restartRun();

    std::cout << "=== Cube ===\n"
              << "WASD 이동, Space 점프, Ctrl 달리기, 마우스 시점\n"
              << "우클릭 누르고 있기 = 줄 걸기(웹스윙). 달리는 기차에 걸면 매달려 다음 방으로\n"
              << "좌클릭 발사, Shift 누르고 있기 = 불릿타임(시간 감속)\n"
              << "방을 깨면 벽 중앙의 포털이 열린다. 큐브를 돌리면 포털 너머의 방이 바뀐다\n"
              << "F 상호작용(이상 현상), C 짧게 = 첫 변신 아이템 / 꾹 = 휠, Z 변신 해제\n"
              << "캡틴: 좌클릭 근접, 우클릭 가드(반사), E 방패 던지기/회수, Q 튕기기, Shift 달리기 + 착지 슬라이드\n"
              << "R 소모품(욘두 화살) 사용, 죽었을 때 R 같은 방에서 재시작, Shift+R 처음부터, ESC 설정(그래픽·감도·종료)\n"
              << "Shift+5 디버그: 현재 전투 방 즉시 클리어\n"
              << "Tab 큐브 화면: 바깥 드래그 = 큐브 전체 회전, 칸 위 드래그 = 한 면 회전\n"
              << "               더블클릭/Enter = 그 칸으로 이동, R = 큐브 초기화, Tab = 돌아가며 회전 적용\n";

    double lastTime = glfwGetTime();
    float fpsAcc = 0.0f;
    int fpsFrames = 0;
    while (!glfwWindowShouldClose(window)) {
        double curTime = glfwGetTime();
        float dt = (float)(curTime - lastTime);
        lastTime = curTime;
        if (benchMode && !benchStep(dt * 1000.0f)) break;
        statDrawCalls = statTriangles = 0;
        fpsAcc += dt;
        ++fpsFrames;
        if (fpsAcc >= 0.5f) { fps = fpsFrames / fpsAcc; fpsAcc = 0.0f; fpsFrames = 0; }
        if (dt > 0.05f) dt = 0.05f;

        double tu0 = glfwGetTime();
        if (titleOpen) player.yaw += dt * 0.06f;     // 타이틀 뒤로 허브가 천천히 돈다
        else if (!settingsOpen) update(dt);      // 설정 창이 열려 있으면 멈춘다
        updateAudio(dt);
        lastUpdateMs = (glfwGetTime() - tu0) * 1000.0;

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w > 0 && h > 0) {
            if (cubeView) {
                renderCubeView(w, h);
                renderCubeHUD(w, h);
            } else {
                double tr0 = glfwGetTime();
                renderFrame(w, h);
                double tr1 = glfwGetTime();
                if (!thumbShot) renderHUD(w, h);
                lastRenderMs = (tr1 - tr0) * 1000.0;
                lastHudMs = (glfwGetTime() - tr1) * 1000.0;
            }
            if (shotMode) shotScript(++frameCount, w, h);
            if (tourMode && !tourStep(++frameCount, w, h, tourCells, thumbMode)) break;
            if (viewMode && !viewshotStep(w, h, atoi(argv[2]), argc > 3 ? argv[3] : "idle", argc > 4 ? argv[4] : ".")) break;
            if (bossMode && !bossShotStep(w, h, argc > 2 ? atoi(argv[2]) : 0, argc > 3 ? argv[3] : ".")) break;
            if (benchMode) glFinish();     // GPU 가 끝날 때까지 기다려 실제 프레임 시간을 잰다
            if (loadMode) { if (loadTimeFinish) glFinish(); if (!loadTimeStep(loadCells)) break; }
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    shutdownAudio();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

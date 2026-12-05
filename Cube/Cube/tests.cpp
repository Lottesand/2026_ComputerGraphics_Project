// 확인용 모드: --shot 스크립트 테스트, --bench 성능 측정
#include "cube.h"
#include "abilities/ability_1.h"
#include "special_augments.h"
#include "abilities/ability_8.h"

   // 시작 직후 드라이버 준비(셰이더·텍스처 업로드) 시간이 섞이지 않도록 예열을 넉넉히

void benchSetup(const BenchScene& s) {
    if (s.cell == 24) turnSlice(1, 1, 1);   // 윗층을 돌려 24번 방의 방향을 바꿔 둔다
    travelTo(s.cell, glm::vec3(0.0f));
    roomCleared[s.cell] = !s.enemies;
    if (s.enemies) { for (int k = 0; k < s.waves; ++k) spawnWave(); waveTimer = 1e9f; }
    std::mt19937 r(1234);
    std::uniform_real_distribution<float> u(-ROOM_HALF + 1.0f, ROOM_HALF - 1.0f), sz(0.5f, 2.0f);
    for (int i = 0; i < s.extraBoxes; ++i) {
        glm::vec3 c(u(r), u(r) + ROOM_HALF, u(r));
        if (glm::length(glm::vec2(c.x, c.z)) < 4.0f && c.y < 4.0f) continue;   // 카메라 자리는 비움
        boxes.push_back({ c, glm::vec3(sz(r), sz(r), sz(r)), M_CRATE, false });
    }
    player.hp = 1000000;
    player.pos = s.pos;
}

// --loadtime 12 19: 칸마다 (처음 들어가기 → 프레임 3장 → 허브 → 다시 들어가기 → 프레임 3장) 시간을 잰다.
// 프레임 하나가 끝날 때(glFinish 뒤)마다 부른다. 끝나면 false
double lastUpdateMs = 0.0, lastRenderMs = 0.0, lastHudMs = 0.0;
bool loadTimeFinish = true;

bool loadTimeStep(const std::vector<int>& cells) {
    static size_t ci = 0;
    static std::vector<double> fr, up;
    static double gsum[4] = {}, rsum = 0.0, hsum = 0.0;
    static long long dsum = 0, tsum = 0;
    static int step = 0;
    static double t0 = 0.0;
    static std::vector<std::string> lines;
    if (ci >= cells.size()) {
        std::ofstream out("loadtime_result.txt");
        for (auto& l : lines) out << l << "\n";
        return false;
    }
    int cell = cells[ci];
    double now = glfwGetTime() * 1000.0;
    char buf[256];
    if (step == 0) loadTimeFinish = true;
    if (step == 0 || step == 5) {          // 들어가기 (첫 번째 / 다시)
        for (double& v : loadStat) v = 0.0;
        double a = glfwGetTime() * 1000.0;
        travelTo(cell, glm::vec3(0.0f));
        double b = glfwGetTime() * 1000.0;
        snprintf(buf, sizeof(buf), "[load] room %2d %s travelTo %7.1f ms  (level: read+unzip %6.1f  tex decode %6.1f  upload %6.1f (tex %6.1f)  collision %6.1f  total %6.1f)",
                 cell, step == 0 ? "first " : "again ", b - a, loadStat[0], loadStat[1], loadStat[2], loadStat[5], loadStat[3], loadStat[4]);
        std::cout << buf << "\n";
        lines.push_back(buf);
        t0 = b;
    } else if (step == 1 || step == 2 || step == 3 || step == 6 || step == 7 || step == 8) {
        snprintf(buf, sizeof(buf), "[load] room %2d frame %d %7.1f ms", cell, (step % 5), now - t0);
        std::cout << buf << "\n";
        lines.push_back(buf);
        t0 = now;
    } else if (step == 4) {
        travelTo(HUB_CELL, glm::vec3(0.0f));
    } else if (step == 9) {             // 적 두 웨이브를 띄우고 300 프레임: 평균·1% 최악 프레임, 그중 update(CPU) 시간
        loadTimeFinish = false;         // 플레이 구간은 실제 게임처럼 CPU·GPU 가 겹쳐 돈다 (프레임마다 기다리지 않음)
        gpuTiming = false;              // GPU 타이머는 결과를 기다려 겹침을 깨므로 플레이 구간은 끔 (단계별 GPU 시간은 이 전 버전 측정값)
        travelTo(cell, glm::vec3(0.0f));
        roomCleared[cell] = false;
        spawnWave(); spawnWave();
        waveTimer = 1e9f;
        player.hp = 1000000;
        fr.clear(); up.clear();
        for (double& g : gsum) g = 0.0;
        dsum = tsum = 0;
        rsum = hsum = 0.0;
        t0 = now;
    } else if (step > 9 && step < 320) {
        if (step > 20) {
            fr.push_back(now - t0); up.push_back(lastUpdateMs);
            for (int k = 0; k < 4; ++k) gsum[k] += gpuMs[k];
            dsum += statDrawCalls; tsum += statTriangles;
            rsum += lastRenderMs; hsum += lastHudMs;
        }
        t0 = now;
        player.yaw += 0.02f;            // 천천히 돌며 여러 방향을 본다
    } else if (step == 320) {
        std::vector<double> s = fr;
        std::sort(s.begin(), s.end());
        double avg = std::accumulate(fr.begin(), fr.end(), 0.0) / fr.size();
        double ua = std::accumulate(up.begin(), up.end(), 0.0) / up.size();
        double umax = *std::max_element(up.begin(), up.end());
        snprintf(buf, sizeof(buf), "[load] room %2d play  frame avg %6.1f ms  1%%worst %6.1f ms  max %6.1f ms | update avg %5.1f ms max %5.1f ms | enemies %d boxes %d",
                 cell, avg, s[(size_t)(s.size() * 0.99)], s.back(), ua, umax, (int)enemies.size(), (int)boxes.size());
        std::cout << buf << "\n";
        lines.push_back(buf);
        double nn = (double)fr.size();
        snprintf(buf, sizeof(buf), "[load] room %2d gpu   shadow %5.1f  scene %5.1f  bloom %5.1f  composite %5.1f ms | cpu renderFrame %5.1f hud %5.1f ms | draws %lld tris %lld",
                 cell, gsum[0] / nn, gsum[1] / nn, gsum[2] / nn, gsum[3] / nn, rsum / nn, hsum / nn, (long long)(dsum / nn), (long long)(tsum / nn));
        std::cout << buf << "\n";
        lines.push_back(buf);
    }
    if (step == 8) { ++step; return true; }
    if (++step > 320) { step = 0; ++ci; }
    return true;
}

// 매 프레임 루프 맨 앞에서 호출. 끝나면 false
bool benchStep(float frameMs) {
    static int scene = -1, f = 0;
    static std::vector<float> ms;
    static long long dcSum = 0, triSum = 0, lightSum = 0;
    static std::vector<std::string> report;
    const int nScenes = (int)(sizeof(BENCH) / sizeof(BENCH[0]));
    if (scene < 0) { scene = 0; f = 0; benchSetup(BENCH[0]); }
    const BenchScene& s = BENCH[scene];
    ++f;
    if (f > BENCH_WARM) {
        ms.push_back(frameMs);
        dcSum += statDrawCalls;
        triSum += statTriangles;
        lightSum += statLights;
    }
    if (f >= BENCH_WARM + BENCH_MEAS) {
        std::vector<float> sorted = ms;
        std::sort(sorted.begin(), sorted.end());
        float avg = std::accumulate(ms.begin(), ms.end(), 0.0f) / ms.size();
        float p99 = sorted[(size_t)(sorted.size() * 0.99f)];
        int n = (int)ms.size();
        int w, h;
        glfwGetFramebufferSize(gWindow, &w, &h);
        char line[256];
        snprintf(line, sizeof(line), "%-22s %4dx%-4d avg %6.2f ms (%5.0f fps)  1%%low %6.2f ms (%5.0f fps)  draws %6lld  tris %8lld  lights %2lld  boxes %5d  enemies %3d",
                 s.name, w, h, avg, 1000.0f / avg, p99, 1000.0f / p99, dcSum / n, triSum / n, lightSum / n, (int)boxes.size(), (int)enemies.size());
        std::cout << "[bench] " << line << "\n";
        report.push_back(line);
        ms.clear();
        dcSum = triSum = lightSum = 0;
        ++scene;
        f = 0;
        if (scene >= nScenes) {
            std::ofstream out("bench_result.txt");
            out << "GPU " << (const char*)glGetString(GL_RENDERER) << "\n";
            for (auto& l : report) out << l << "\n";
            return false;
        }
        initCube();
        benchSetup(BENCH[scene]);
    }
    // 카메라 고정 위치에서 한 바퀴 회전
    player.pos = s.pos;
    player.vel = glm::vec3(0.0f);
    player.onGround = true;
    player.yaw = (float)f / (BENCH_WARM + BENCH_MEAS) * 2.0f * PI;
    player.pitch = s.pitch;
    return true;
}

// --tour [칸...]: 방을 차례로 들어가 여섯 장면씩 찍는다 (tour_NN_k.ppm. 4·5 는 옆 벽 포털 정면, 잠김·열림). 칸을 안 주면 허브 빼고 26칸 전부. 끝나면 false
// --thumbs [칸...]: 허브 포함 27칸을 view 0~3 + 4(-x 포털로 들어와 선 자리) 한 장씩 (thumb_NN_k.ppm). tools/portal_thumbs.py 가 칸마다 고른 시점을 assets/portal_thumbs/NN.jpg 로 줄인다
bool thumbShot = false;
bool tourStep(int frame, int w, int h, const std::vector<int>& only, bool thumbs) {
    static std::vector<int> cells;
    static int idx = -1, f = 0;
    if (idx < 0) {
        for (int c = 0; c < 27; ++c)
            if (only.empty() ? (thumbs || c != HUB_CELL) : std::find(only.begin(), only.end(), c) != only.end()) cells.push_back(c);   // 허브는 칸을 줄 때만
        idx = 0;
        f = 0;
    }
    if (idx >= (int)cells.size()) return false;
    const int c = cells[idx];
    const float H = ROOM_HALF;
    struct View { glm::vec3 pos; float pitch; };
    // 바닥 전투 구역, 바닥 구석에서 가운데, 중간 높이 구석, 천장 가까이서 내려다보기. 모두 방 가운데를 바라본다
    const View views[4] = { { { 0, 0, 30 }, 0.12f }, { { -0.7f * H, 0, -0.7f * H }, 0.3f },
                            { { 0.7f * H, 0.6f * H, 0.7f * H }, -0.35f }, { { 0.05f, 1.8f * H, 0.6f * H }, -1.05f } };
    if (f == 0) {
        travelTo(c, glm::vec3(0.0f));
        roomCleared[c] = true;      // 웨이브 없이 방만
    }
    int k = std::min(5, f / 25);
    glm::vec3 p = views[std::min(k, 3)].pos;
    // 카메라가 구조물 안에 묻히면 빈 곳이 나올 때까지 방 가운데 쪽으로 당긴다
    auto buried = [](glm::vec3 q) {
        glm::vec3 e = q + glm::vec3(0, EYE_H, 0);
        for (const auto& b : boxes)
            if (b.solid && glm::all(glm::greaterThan(e, b.bmin() - 0.4f)) && glm::all(glm::lessThan(e, b.bmax() + 0.4f))) return true;
        return false;
    };
    for (int i = 0; k < 4 && i < 40 && buried(p); ++i) p += (glm::vec3(0, p.y, 0) - p) * 0.08f + glm::vec3(0, 0.0f, 0);
    glm::vec3 portalD(0.0f);
    static glm::vec3 arrivePos;
    static float arriveYaw;
    if (thumbs && k == 4) {
        if (f == 100) {     // 포털로 넘어왔을 때 처음 보이는 장면
            travelTo(c, glm::vec3(1, 0, 0));
            roomCleared[c] = true;
            arrivePos = player.pos;
            arriveYaw = player.yaw;
        }
        p = arrivePos;
    } else if (k >= 4) {
        // 옆 벽(수평) 포털 하나를 20m 앞에서 정면으로. 4 잠김, 5 열림 (조준하면 목적지 이름이 뜬다)
        for (int i : { 0, 1, 4, 5 })
            if (portalD == glm::vec3(0.0f) && portalTarget(FACE_DIRS[i]) >= 0) portalD = FACE_DIRS[i];
        if (currentCell != c) travelTo(c, glm::vec3(0.0f));     // 앞 장면에서 열린 포털에 서 있다 넘어갔으면 되돌린다
        roomCleared[c] = k == 5;
        if (portalD != glm::vec3(0.0f)) p = portalWorldPos(portalD) - portalD * 20.0f - glm::vec3(0, EYE_H, 0);
    }
    player.pos = p;
    player.vel = glm::vec3(0.0f);
    player.onGround = p.y < 0.1f;
    player.hp = 1000000;
    player.yaw = atan2f(-p.x, p.z);         // forward = (sin yaw, 0, -cos yaw) 가 가운데를 향하게
    if (glm::length(glm::vec2(p.x, p.z)) < 1.0f) player.yaw = 0.0f;
    player.pitch = views[std::min(k, 3)].pitch;
    if (portalD != glm::vec3(0.0f)) { player.yaw = atan2f(portalD.x, -portalD.z); player.pitch = 0.0f; }
    if (thumbs && k == 4) { player.yaw = arriveYaw; player.pitch = 0.05f; }
    helpT = bannerT = waveBannerT = 0.0f;
    portalArmed = false;        // 열린 포털 자리에 카메라를 둬도 다른 방으로 넘어가지 않게
    if (f % 25 == 24) {
        char name[64];
        snprintf(name, sizeof(name), thumbs ? "thumb_%02d_%d.ppm" : "tour_%02d_%d.ppm", c, k);
        saveScreenshot(w, h, name);
        std::cout << "[tour] cell " << c << " view " << k << " boxes " << boxes.size() << " fps " << (int)fps << " draws " << statDrawCalls << " tris " << statTriangles << (k == 5 ? " aim " + std::to_string(portalAimCell()) : std::string()) << "\n";
    }
    if (++f >= (thumbs ? 125 : 150)) { ++idx; f = 0; }
    return true;
}

void saveScreenshot(int w, int h, const std::string& path) {
    std::vector<unsigned char> px((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << w << " " << h << "\n255\n";
    for (int y = h - 1; y >= 0; --y) out.write((const char*)&px[(size_t)y * w * 3], (std::streamsize)w * 3);
}

// --shot 실행 시 실제 게임 함수를 스크립트로 불러 허브 → 기차 → 방 → 클리어 → 포털 → 회전 → 재시작을 확인
void aimAt(glm::vec3 p) {
    glm::vec3 d = glm::normalize(p - eyePosition());
    player.yaw = atan2f(d.x, -d.z);
    player.pitch = asinf(glm::clamp(d.y, -1.0f, 1.0f));
}

void shotScript(int frame, int w, int h) {
    if (frame == 1) std::cout << std::unitbuf;
    if (frame == 1) {
        boxes.clear();
        enemies.clear();
        bullets.clear();
        equipItem(4);
        player.pos = glm::vec3(0);
        player.vel = glm::vec3(0);
        player.yaw = player.pitch = 0.0f;
        const auto check = [](bool ok, const char* label) {
            std::cout << "[test] doraemon " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        Enemy target{}; target.pos = {0, 0, -4}; target.alive = true;
        target.hp = target.spawnT = 1.0f;
        enemies.push_back(target);
        abilityKey(AK_LMB, true);
        abilityUpdate(0.10f);
        const bool selectsFirst = enemies.front().hp == 1.0f;
        abilityKey(AK_LMB, true);
        abilityUpdate(0.10f);
        check(selectsFirst && enemies.front().hp == 0.25f && enemies.front().pos.z < -5.5f,
            "air cannon equips then hits and pushes");

        abilityKey(AK_RMB, true);
        const bool lightSelected = enemyScale(enemies.front()) == 1.0f;
        abilityTestHold[AK_LMB] = true;
        abilityKey(AK_RMB, true);
        abilityTestHold[AK_LMB] = false;
        const bool conflictingClickIgnored = enemyScale(enemies.front()) == 1.0f;
        abilityKey(AK_RMB, true);
        check(lightSelected && conflictingClickIgnored && enemyScale(enemies.front()) == 1.5f &&
            enemies.front().hp == 0.25f, "big light expands hit size and mouse lock");

        player.pitch = -PI * 0.40f;
        abilityKey(AK_E, true);
        abilityKey(AK_E, true);
        enemies.front().pos = {0, 0, -2};
        const glm::vec3 boundPosition = enemies.front().pos;
        updateEnemies(0.5f);
        check(enemies.front().pos == boundPosition, "time cloth holds enemies in place");
        bullets.push_back({{0, 1, -2}, {4, 0, 0}, false, true, 4.0f});
        updateBullets(0.5f);
        const bool paused = bullets.size() == 1 && bullets.front().pos.x == 0.0f;
        abilityUpdate(3.01f);
        updateBullets(0.5f);
        check(paused && bullets.size() == 1 && fabsf(bullets.front().pos.x - 2.0f) < 0.01f, "time cloth immobilizes enemy shots for three seconds");
        bullets.clear();
        enemies.clear();

        const auto tapQ = [] {
            abilityKey(AK_Q, true);
            abilityKey(AK_Q, false);
        };
        player.pitch = -PI * 0.49f;
        tapQ(); // 도구 꺼내기
        tapQ(); // 바닥
        boxes.push_back({{10, 4, 0}, {1, 8, 8}, M_DARK, true});
        player.pos = {4, 0, 0};
        player.yaw = PI * 0.5f;
        player.pitch = 0.0f;
        tapQ(); // 벽
        player.pos = {0, 0, 0};
        abilityUpdate(0.05f);
        const bool floorToWall = player.pos.x > 8.0f;
        abilityUpdate(0.50f);
        player.pos = {9.06f, 0.35f, 0};
        abilityUpdate(0.05f);
        check(floorToWall && fabsf(player.pos.x) < 0.2f && player.pos.z > 0.4f &&
            player.pos.z < 0.8f && fabsf(player.vel.y) < 0.01f, "standing floor door and wall round trip");

        player.pos = {4, 0, 0};
        player.yaw = PI * 0.5f;
        abilityKey(AK_Q, true);
        abilityTestHold[AK_Q] = true;
        abilityUpdate(0.61f);
        abilityTestHold[AK_Q] = false;
        abilityKey(AK_Q, false);
        boxes.push_back({{7, 6, 0}, {4, 1, 4}, M_DARK, true});
        player.pos = {7, 0, 0};
        player.pitch = PI * 0.49f;
        tapQ(); // 지운 벽 문 대신 천장에 설치
        player.pos = {0, 0, 0};
        abilityUpdate(0.05f);
        check(player.pos.x > 6.5f && player.pos.x < 8.0f && player.pos.y > 2.5f,
            "selective door deletion and ceiling exit");

        player.pos = {-8, 0, 4}; // 문 진입 판정과 비행을 분리한다.
        player.vel = glm::vec3(0);
        player.onGround = true;
        abilityKey(AK_SHIFT, true);
        const bool rotorSelected = player.vel.y == 0.0f;
        abilityKey(AK_SHIFT, true);
        abilityKey(AK_SHIFT, false);
        abilityUpdate(0.50f);
        const bool fliesAfterRelease = player.vel.y > 0.0f;
        abilityUpdate(3.51f);
        check(rotorSelected && fliesAfterRelease && player.vel.y <= 0.0f, "rotor flies without holding for four seconds");
        restartRun();
    }
    auto shot = [&](int n) { saveScreenshot(w, h, "shot_" + std::to_string(n) + ".ppm"); };
    auto pv = [](glm::vec3 p) { return std::to_string((int)p.x) + "," + std::to_string((int)p.y) + "," + std::to_string((int)p.z); };
    static int phase = 0, t0 = 0, rideCell = -1, pickupShotFrame = -1;
    static glm::vec3 portalDir(0.0f);
    // 방 클리어 → 증강 후보 3개(서로 다르고, 가질 수 있는 단계만)를 확인하고 첫 번째를 고른다. 바로 Tab 화면도 한 장
    static int tabShotFrame = -1;
    // 방 클리어 → 바닥에 증강 물체. 멀리서 F 는 안 되고, 가까이 가서 F 로 카드가 열린다
    static bool interacted = false;
    if (augPickupActive && !augPicking && !interacted && currentCell != HUB_CELL) {
        interacted = true;
        glm::vec3 p = augPickupPos;
        player.pos = p + glm::vec3(10.0f, 0, 0);
        tryInteract();
        bool farBlocked = !augPicking;
        player.pos = p + glm::vec3(2.0f, 0, 0);
        player.vel = glm::vec3(0.0f);
        aimAt(p + glm::vec3(0, 1.6f, 0));
        bool nearOk = nearAugmentPickup() && glm::length(glm::vec2(p.x, p.z)) > 6.0f;   // 바닥 포털 자리는 피해야 한다
        std::cout << "[test] augment pickup at " << pv(p) << " free " << spotIsFree(p, 1.0f) << " far F blocked " << farBlocked
                  << " near " << nearOk << ((farBlocked && nearOk && spotIsFree(p, 1.0f)) ? "" : " FAIL") << "\n";
        pickupShotFrame = frame + 2;
    }
    if (frame == pickupShotFrame) { shot(32); tryInteract(); }
    if (frame == 5) {
        boxes.clear();
        enemies.clear();
        bullets.clear();
        equipItem(6);
        const float time = globalTime;
        const auto check = [](bool ok, const char* label) {
            std::cout << "[test] mario " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        const auto spawn = [](glm::vec3 pos) {
            Enemy target{};
            target.pos = pos;
            target.alive = true;
            target.spawnT = target.hp = 1.0f;
            enemies.push_back(target);
        };
        const AbilityDef* mario = curAbility();
        player.pos = player.vel = glm::vec3(0);
        player.yaw = player.pitch = 0.0f;
        player.onGround = true;
        check(mario && mario->id == 7 && mario->jumpMul() > 1.35f, "higher jump");
        spawn({0, 0, -4});
        abilityKey(AK_LMB, true);
        abilityUpdate(0.23f);
        check(fabsf(enemies.front().hp - 0.22f) < 0.001f, "faster fireball hits for boosted damage");

        enemies.clear();
        spawn({0, 0, 0});
        player.pos.y = ENEMY_H + 0.25f;     // 머리 위에서 떨어져 정수리를 밟는다
        player.onGround = false;
        abilityUpdate(0.01f);
        player.pos.y = ENEMY_H - 0.1f;
        abilityUpdate(0.02f);
        check(!enemies.front().alive && player.vel.y > 8.0f, "head stomp rebounds");

        enemies.clear();
        spawn({5.8f, 0, 0});
        spawn({11.8f, 0, 0});
        player.pos = {0, 2.2f, 0};
        abilityKey(AK_RMB, true);
        abilityUpdate(0.15f);
        const bool gentleTilt = fabsf(mario->cameraPitchOffset() + 0.20f) < 0.02f;
        abilityUpdate(0.16f);
        const bool dives = player.vel.y < -20.0f && mario->cameraPitchOffset() == 0.0f;
        player.pos.y = 0.0f;
        player.onGround = true;
        abilityUpdate(0.01f);
        check(gentleTilt && dives && enemies[0].hp == 0.5f && enemies[1].hp == 1.0f,
            "gentle tilt and six meter ground pound");

        boxes.push_back({{0, 2.2f, 0}, {2, 0.25f, 2}, M_DARK, true});
        abilityKey(AK_Q, true);
        const bool rejected = mario->bodyScale() == 1.0f;
        boxes.clear();
        abilityKey(AK_Q, true);
        const float beforeGrowth = eyePosition().y;
        abilityUpdate(0.74f);                                    // 버섯 먹기 0.42초 + 커지기 절반
        const float midGrowth = eyePosition().y;
        abilityUpdate(0.40f);
        check(midGrowth > beforeGrowth + 0.25f && eyePosition().y > midGrowth + 0.25f,
            "mushroom raises camera gradually");
        const bool enlarged = mario->bodyScale() > 2.2f && eyePosition().y > 3.5f;
        check(!abilityBlocksHit({0, 0, 1}, nullptr), "mega is vulnerable");
        spawn({12.1f, 0, 0});
        player.pos.y = 2.2f;
        player.onGround = false;
        abilityKey(AK_RMB, true);
        abilityUpdate(0.31f);
        player.pos.y = 0.0f;
        player.onGround = true;
        abilityUpdate(0.01f);
        check(rejected && enlarged && !enemies[1].alive && enemies[2].alive, "mega clearance and twelve meter pound");

        player.onGround = true;
        abilityKey(AK_SHIFT, true);
        check(!player.onGround && player.vel.z < -12.0f && player.vel.y > 0.0f, "long jump");
        abilityUpdate(4.01f);
        const float fullSize = mario->bodyScale();
        abilityUpdate(2.5f);
        const float shrinking = mario->bodyScale();
        abilityUpdate(0.4f);
        check(shrinking > 1.0f && shrinking < fullSize && mario->bodyScale() == 1.0f,
            "mega shrinks gradually before expiration");
        abilityKey(AK_E, true);
        const bool invulnerable = abilityBlocksHit({0, 0, 1}, nullptr);
        abilityUpdate(4.01f);
        const bool extended = abilityBlocksHit({0, 0, 1}, nullptr);
        abilityUpdate(4.01f);
        check(invulnerable && extended && !abilityBlocksHit({0, 0, 1}, nullptr), "star expires after eight seconds");
        globalTime = time;
        restartRun();
    }
    if (frame == tabShotFrame) openCubeView();
    if (frame == tabShotFrame + 1) { shot(31); closeCubeView(); }
    if (augPicking) {
        static bool picShot = false;
        if (!picShot) { shot(30); picShot = true; }
        bool ok = augOfferCount == 3 && augOffer[0] != augOffer[1] && augOffer[1] != augOffer[2] && augOffer[0] != augOffer[2];
        std::cout << "[test] augment offer:";
        for (int k = 0; k < augOfferCount; ++k) {
            const Augment& a = augments[augOffer[k]];
            std::cout << " [" << a.name << "]";
            ok = ok && augLineTier(a.line) == a.tier - 1;
        }
        int stat = 0;
        for (const auto& a : augments) stat += !a.skill;
        std::cout << " pool " << augments.size() << " stat " << stat << (ok ? "" : " FAIL") << "\n";
        float before = stats.fireInterval + stats.bulletSpeed + stats.maxHp + stats.grappleRange + stats.dash + stats.jump + stats.moveMul;
        chooseAugment(0);
        tabShotFrame = frame + 1;
        float after = stats.fireInterval + stats.bulletSpeed + stats.maxHp + stats.grappleRange + stats.dash + stats.jump + stats.moveMul;
        std::cout << "[test] augment picked " << augments[ownedAugments.back()].name << " owned " << ownedAugments.size()
                  << " paused-then-resumed " << !augPicking << " stats changed " << (before != after || stats.pierce || stats.pellets > 1 || stats.clearHeal || stats.killsPerHeal || stats.focusDrain != 0.22f || stats.focusRegen != 0.12f || stats.pump != 10.0f || stats.steer != 8.0f || stats.releasePop != 1.0f || stats.sprintMul != 1.0f) << "\n";
    }
    if (frame == 3) {
        boxes.clear();
        enemies.clear();
        bullets.clear();
        equipItem(5);
        const float time = globalTime;
        const auto check = [](bool ok, const char* label) {
            std::cout << "[test] yasuo " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        const auto spawn = [](glm::vec3 pos, float hp) {
            Enemy target{};
            target.pos = pos;
            target.alive = true;
            target.spawnT = 1.0f;
            target.hp = hp;
            target.shootCd = 1e9f;
            enemies.push_back(target);
        };
        player.pos = player.vel = glm::vec3(0);
        player.yaw = player.pitch = 0.0f;
        spawn({0, 0, -2}, 1.0f);
        abilityKey(AK_LMB, true);
        check(fabsf(enemies.front().hp - 0.2f) < 0.001f, "sword melee");

        enemies.clear();
        abilityKey(AK_RMB, true);
        bullets.push_back({{0, 1, -4}, {0, 0, 15}, false, true, 2.0f});
        bullets.push_back({{0, 1,  0}, {0, 0, -15}, true, true, 2.0f});
        const int hp = player.hp;
        updateBullets(0.3f);
        check(bullets.size() == 1 && bullets.front().fromPlayer && player.hp == hp, "wind wall blocks enemy shots only");
        bullets.clear();

        spawn({0, 0, -4}, 3.0f);
        abilityKey(AK_SHIFT, true);
        const bool through = player.pos.z < -4.8f && enemies.front().hp < 3.0f;
        player.pos = glm::vec3(0);
        globalTime += 0.30f;
        abilityKey(AK_SHIFT, true);
        check(through && player.pos.z == 0.0f, "target dash and same enemy lock");

        enemies.front().hp = 3.0f;
        abilityKey(AK_Q, true);
        const bool groundedRejected = player.pos.z == 0.0f;
        abilityKey(AK_E, true);
        globalTime += 0.70f;
        abilityKey(AK_E, true);
        const bool thrustsHit = fabsf(enemies.front().hp - 1.70f) < 0.001f;
        globalTime += 0.70f;
        abilityKey(AK_E, true);
        abilityUpdate(0.15f);
        const bool lifted = enemies.front().vy > 5.0f && enemies.front().alive;
        updateEnemies(0.06f);
        abilityKey(AK_Q, true);
        const bool movedToTarget = player.pos.z < -2.0f;
        abilityUpdate(0.37f);
        check(groundedRejected && thrustsHit && lifted && movedToTarget && !enemies.front().alive,
            "two thrusts into whirlwind and Q finisher");
        globalTime = time;
        restartRun();
    }
    if (frame == 30) { player.pitch = 0.3f; player.yaw = 0.6f; }
    if (frame == 59) {
        // 첫 장면은 가장 가까운 객차를 바라보게 한다
        float best = 1e9f;
        glm::vec3 look(0.0f);
        for (int k = 0; k < (int)tracks.size(); ++k)
            for (int i = 0; i < tracks[k].cars; ++i) {
                float s = carS(tracks[k], i);
                if (s < tracks[k].sMin + 3.0f || s > tracks[k].sMax - 3.0f) continue;
                glm::vec3 c = glm::vec3(carWorld(k, i)[3]);
                float d = glm::length(c - eyePosition());
                if (d < best && d > 12.0f) { best = d; look = c; }
            }
        if (best < 1e9f) aimAt(look);
    }
    if (frame == 7) {
        boxes.clear();
        enemies.clear();
        bullets.clear();
        equipItem(7);
        const float time = globalTime;
        const auto check = [](bool ok, const char* label) {
            std::cout << "[test] frozone " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        const auto spawn = [](glm::vec3 pos) {
            Enemy target{};
            target.pos = pos;
            target.alive = true;
            target.spawnT = target.hp = 1.0f;
            enemies.push_back(target);
        };
        player.pos = player.vel = glm::vec3(0);
        player.yaw = player.pitch = 0.0f;
        player.onGround = true;
        spawn({0, 0, -4});
        for (int i = 0; i < 2; ++i) {
            abilityKey(AK_RMB, true);
            abilityUpdate(0.12f);
            globalTime += 0.45f;
        }
        const auto frozenAt = enemies.front().pos;
        updateEnemies(0.1f);
        check(enemies.front().alive && enemies.front().frozenUntil > globalTime && enemies.front().pos == frozenAt,
            "two shards freeze enemy movement");
        abilityKey(AK_RMB, true);
        abilityUpdate(0.12f);
        check(!enemies.front().alive, "shard shatters frozen enemy");

        enemies.clear();
        spawn({0, 0, -9});
        spawn({0, 0, 5});
        bullets.push_back({{0, 1.3f, -5}, {0, 0, 12}, false, true, 2.0f});
        bullets.push_back({{0, 1.3f, -5}, {0, 0, 12}, true, true, 2.0f});
        abilityKey(AK_Q, true);
        check(enemies[0].frozenUntil > globalTime && enemies[1].frozenUntil == 0.0f &&
            !bullets[0].alive && bullets[1].alive, "cone freezes enemies and hostile shots");

        // 좌클 꾹: 시선을 아래에서 위로 쓸면 앞에 세로로 선 얼음 길(벽)이 그려지고 물이 준다
        enemies.clear();
        player.pitch = -0.3f;
        abilityTestHold[AK_LMB] = true;
        abilityKey(AK_LMB, true);
        for (int i = 0; i < 60; ++i) {
            player.pitch = -0.3f + 0.9f * std::min(1.0f, i / 39.0f);
            abilityUpdate(1.0f / 60.0f);
        }
        abilityTestHold[AK_LMB] = false;
        abilityKey(AK_LMB, false);
        const int iceNodes = frozoneIceNodes();
        check(iceNodes >= 8 && frozoneWater() < 99.0f, "held lmb draws ice path and spends water");

        const AbilityDef* frozone = curAbility();
        glm::vec3 iceN, iceT;
        const glm::vec3 icePoint = frozoneIcePoint(2, &iceN, &iceT);
        check(frozone->enemyBulletBarrier(icePoint + iceN * 3.0f, icePoint - iceN * 3.0f) >= 0.0f, "ice wall blocks enemy shots");

        // 적이 얼음 벽을 지나가지 못한다: 벽 한가운데 세우면 밖으로 밀려난다
        glm::vec3 wallN(0.0f), wallT(0.0f), wallPoint(0.0f);
        for (int k = 0; k < iceNodes && wallN == glm::vec3(0.0f); ++k) {
            const glm::vec3 p = frozoneIcePoint(k, &wallN, &wallT);
            if (fabsf(wallN.y) < 0.5f) wallPoint = p;
            else wallN = glm::vec3(0.0f);
        }
        spawn(wallPoint - wallN * 0.3f - glm::vec3(0, 0.95f, 0));
        abilityUpdate(1.0f / 60.0f);
        const float pushed = glm::dot(enemies.back().pos + glm::vec3(0, 0.95f, 0) - wallPoint, wallN);
        check(wallN != glm::vec3(0.0f) && (pushed > ENEMY_R - 0.01f || pushed < -ENEMY_R - 0.1f), "ice wall pushes enemies out");
        enemies.clear();

        // 얼음 벽에 붙어 Shift + W: 벽을 타고 위로 빨라진다
        player.pos = icePoint + iceN * (PLAYER_R * (1.0f - fabsf(iceN.y))) + glm::vec3(0, PLAYER_H * std::min(iceN.y, 0.0f), 0);
        player.vel = glm::vec3(0);
        player.onGround = false;
        abilityTestHold[AK_SHIFT] = true;
        float climb = 0.0f;
        for (int i = 0; i < 30; ++i) {
            player.vel.y -= 18.0f / 60.0f;
            frozone->flightVelocity(1.0f / 60.0f, glm::vec3(0, 0, -5.5f), player.vel);
            player.pos += player.vel / 60.0f;
            climb = player.vel.y;
        }
        abilityTestHold[AK_SHIFT] = false;
        check(frozoneRiding() && climb > 8.0f, "shift skates up the ice wall");

        // 좌클 냉기 줄기 가까이 있는 적은 언다
        player.pos = glm::vec3(0);
        player.pitch = -0.2f;
        spawn({0, 0, -4});
        abilityTestHold[AK_LMB] = true;
        abilityKey(AK_LMB, true);
        for (int i = 0; i < 45; ++i) abilityUpdate(1.0f / 60.0f);
        abilityTestHold[AK_LMB] = false;
        abilityKey(AK_LMB, false);
        check(enemies.back().frozenUntil > globalTime, "frost beam freezes nearby enemy");
        enemies.clear();

        abilityKey(AK_E, true);
        for (int i = 0; i < 80; ++i) abilityUpdate(1.0f / 60.0f);
        check(frozoneWater() >= 99.9f, "drinking refills water");
        globalTime += 20.0f;
        abilityUpdate(0.01f);
        check(frozoneIceNodes() == 0, "ice path melts away");
        globalTime = time;
        restartRun();
    }
    if (frame == 60) {
        shot(0);
        std::cout << "[test] start cell " << currentCell << " hub " << (currentCell == HUB_CELL) << " tracks " << tracks.size()
                  << " decor " << localDecor.size() << " boxes " << boxes.size() << "\n";
    }
    if (phase == 0 && frame >= 61 && frame % 10 == 1 && !grap.active) {
        // 시야가 트인 객차 중 벽까지 충분히 남은 것을 골라 조준하고 Shift
        for (int k = 0; k < (int)tracks.size() && !grap.active; ++k)
            for (int i = 0; i < tracks[k].cars; ++i) {
                float s = carS(tracks[k], i);
                if (s < tracks[k].sMin + 4.0f || s > tracks[k].sMax - 25.0f) continue;
                glm::vec3 c = glm::vec3(carWorld(k, i)[3]);
                Grapple g;
                if (!castGrapple(eyePosition(), glm::normalize(c - eyePosition()), g) || !g.onTrain) continue;
                aimAt(c);
                testGrapple = false;
                grappleWasDown = false;
                tryGrapple();
                testGrapple = true;
                std::cout << "[test] grapple at frame " << frame << " active " << grap.active << " onTrain " << grap.onTrain
                          << " track " << grap.track << " car " << grap.car << "\n";
                break;
            }
    }
    if (phase == 0 && grap.onTrain && rideCell < 0) { rideCell = 1; t0 = frame; }
    static bool holeShot = false;
    if (phase == 0 && rideCell == 1 && frame == t0 + 40) {
        aimAt(grap.anchor);
        shot(1);
        std::cout << "[test] riding, player " << pv(player.pos) << " anchor " << pv(grap.anchor)
                  << " rope " << glm::length(player.pos + glm::vec3(0, 1.5f, 0) - grap.anchor) << " speed " << glm::length(player.vel) << "\n";
    }
    if (phase == 0 && grap.onTrain && !holeShot) {
        // 출구 구멍에 가까워지면 그 구멍을 바라보고 한 장
        const Track& t = tracks[grap.track];
        glm::vec3 n = trackWallNormal(t, true);
        glm::vec3 local = glm::transpose(worldOrient) * (player.pos - ROOM_C);
        if (glm::dot(local, n) > ROOM_HALF - 14.0f) {
            glm::vec3 hole = glm::vec3(roomToWorld() * glm::vec4(trackWallPoint(t, true) + glm::vec3(0, CAR_H * 0.5f - 1.2f, 0), 1.0f));
            aimAt(hole);
            shot(7);
            holeShot = true;
            std::cout << "[test] approaching exit hole, open " << holeOpen(t, true) << " dest " << trackDestination(t) << "\n";
        }
    }
    if (phase == 0 && currentCell != HUB_CELL) {
        phase = 1; t0 = frame; testGrapple = false;
        std::cout << "[test] arrival hole " << arrivalHoleT << " fade " << fadeT << " style " << styleName(styleForCell(currentCell)) << "\n";
        std::cout << "[test] train carried player to cell " << currentCell << " pos " << pv(player.pos) << " cleared " << roomCleared[currentCell] << "\n";
    }
    if (phase == 0 && frame > 2500) { std::cout << "[test] FAIL train ride timeout\n"; glfwSetWindowShouldClose(gWindow, true); }

    if (phase == 1 && frame == t0 + 12) {
        aimAt(arrivalHolePos);     // 도착한 방: 뒤쪽 벽에 열렸다 닫히는 구멍
        shot(8);
        std::cout << "[test] arrival hole open " << arrivalHoleT << "\n";
    }
    if (phase == 1 && frame == t0 + 150) {
        std::cout << "[test] room after 2.5s: wave " << wave << " enemies " << enemies.size() << " onGround " << player.onGround << " y " << player.pos.y << "\n";
        aimAt(ROOM_C);
        shot(2);
        // 물량: 웨이브 하나에 12 + 18 마리가 실제로 빈 자리를 찾아 나오는지
        enemies.clear();
        wave = 0;           // 이미 첫 웨이브가 저절로 나왔을 수 있으므로 처음부터
        int before = 0;
        while (wave < 2) spawnWave();
        int spawned = (int)enemies.size() - before;
        std::cout << "[test] waves 1-2 spawned " << spawned << " (expect up to 30)" << (spawned >= 24 ? "" : " FAIL") << "\n";
        // 근접형: 옆에 붙은 하나가 팔을 들었다 내려쳐 정확히 1 칸 깎는다 (직후 무적이라 두 번 안 맞음)
        int rushers = 0;
        for (const auto& e : enemies) rushers += e.rusher;
        Enemy r{};
        r.pos = player.pos + glm::vec3(1.2f, 0, 0);
        r.alive = r.rusher = true;
        r.spawnT = 1.0f;
        enemies.push_back(r);
        int hp0 = player.hp;
        player.hurtT = 0.0f;
        bool raised = false;
        for (int k = 0; k < 14; ++k) { updateEnemies(0.05f); raised = raised || enemies.back().atkT > 0.0f; }
        std::cout << "[test] rushers " << rushers << " melee raised " << raised << " hp " << hp0 << " -> " << player.hp
                  << ((rushers > 0 && raised && player.hp == hp0 - 1) ? "" : " FAIL") << "\n";
        player.hp = hp0;
        // 방 강제 클리어: 마지막 웨이브까지 진행된 것으로 하고 적을 모두 처치
        wave = ROOM_WAVES;
        for (auto& e : enemies) killEnemy(e, glm::vec3(0, 0, 1));
        enemies.clear();
    }
    // 적 7종을 앞에 나란히 세우고 동작 하나씩(치켜들기·겨누기·던지기 직전·레이저·방패·드론·불붙은 자폭병) 찍는다
    static glm::vec3 lineupC(0.0f);
    if (phase == 1 && frame == t0 + 151) {
        bullets.clear();
        player.hurtT = 0.0f;
        glm::vec3 f = player.pos - ROOM_C;      // 방 가운데(증강 물체)를 등지고
        f.y = 0.0f;
        f = glm::length(f) > 0.1f ? glm::normalize(f) : glm::vec3(0, 0, 1);
        aimAt(player.pos + f * 5.0f + glm::vec3(0, 1.4f, 0));
        glm::vec3 rt = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
        for (int k = 1; k <= 7; ++k) {
            debugSpawnEnemy(k);
            Enemy& e = enemies.back();
            e.pos = player.pos + f * 5.0f + rt * ((k - 4) * 1.05f);
            if (float g = groundHeightAt(e.pos + glm::vec3(0, 3.0f, 0), 0.7f); g > VOID_Y * 0.5f) e.pos.y = g;
            if (e.drone) e.pos.y += 1.2f;
            e.spawnT = 1.0f;
            e.aimT = 1.0f;
            e.shootCd = 1e9f;
            if (k == 1) e.atkT = 0.12f;
            if (k == 3) e.shootCd = 0.2f;
            if (k == 4) e.atkT = 1.9f;
            if (k == 7) e.atkT = 0.3f;
        }
    }
    if (phase == 1 && frame == t0 + 154) {
        saveScreenshot(w, h, "shot_enemies.ppm");
        int n = 0;
        for (const auto& e : enemies) n += e.alive;
        std::cout << "[test] enemy lineup " << n << (n == 7 ? "" : " FAIL") << "\n";
        // 옆(비스듬히 60도)에서 한 장 더: 몸을 숙이고 젖힌 자세가 보이게
        for (auto& e : enemies) e.frozenUntil = globalTime + 1.0f;     // 옆으로 돌아가도 카메라 쪽으로 돌아서지 않게
        {   // 사수 권총 팔이 플레이어 쪽을 향하는지 (어깨 → 손 방향)
            EnemyRig r = enemyRig(enemies[1]);
            glm::vec3 arm = glm::normalize(glm::vec3(r.part[EP_HAND + 1][3] - r.part[EP_UARM + 1][3]));
            glm::vec3 to = player.pos - enemies[1].pos;
            to.y = 0.0f;
            float d = glm::dot(arm, glm::normalize(to));
            std::cout << "[test] gunner arm toward player " << d << (d > 0.8f ? "" : " FAIL") << "\n";
        }
        lineupC = enemies[3].pos;
        glm::vec3 off = glm::vec3(glm::rotate(glm::mat4(1.0f), 1.05f, glm::vec3(0, 1, 0)) * glm::vec4(player.pos - lineupC, 0.0f));
        player.pos = lineupC + off;
        player.vel = glm::vec3(0.0f);
        aimAt(lineupC + glm::vec3(0, 1.0f, 0));
    }
    if (phase == 1 && frame == t0 + 157) saveScreenshot(w, h, "shot_enemies_side.ppm");
    if (phase == 1 && frame == t0 + 158) { enemies.clear(); bullets.clear(); }
    if (phase == 1 && frame == t0 + 160) {
        std::cout << "[test] cleared " << roomCleared[currentCell] << " portals:";
        for (const auto& D : FACE_DIRS) std::cout << " (" << pv(D) << ")->" << portalTarget(D);
        std::cout << "\n";
        // 열린 수평 포털 하나를 골라 그 앞 공중에서 포털에 줄을 건다
        for (const auto& D : FACE_DIRS)
            if (fabsf(D.y) < 0.5f && portalTarget(D) >= 0 && portalTarget(D) != HUB_CELL) { portalDir = D; break; }
        player.pos = ROOM_C + portalDir * (ROOM_HALF - 10.0f) - glm::vec3(0, 1.5f, 0);
        player.vel = glm::vec3(0.0f);
        aimAt(ROOM_C + portalDir * ROOM_HALF);
        grappleWasDown = false;
        testGrapple = true;
    }
    if (phase == 1 && frame == t0 + 163) {
        std::cout << "[test] portal grapple active " << grap.active << " onTrain " << grap.onTrain << " anchor " << pv(grap.anchor)
                  << " target " << portalTarget(portalDir) << "\n";
        shot(3);
    }
    // 줄 길이가 고정이라 포털까지 당겨지지 않는다 → 줄에 매달린 채 포털 쪽으로 대쉬
    if (phase == 1 && frame == t0 + 170 && grap.active) { aimAt(ROOM_C + portalDir * ROOM_HALF); ropeDash(); }
    static int roomBefore = -1;
    if (phase == 1 && frame == t0 + 159) roomBefore = currentCell;
    if (phase == 1 && frame > t0 + 163 && currentCell != roomBefore) {
        phase = 2; t0 = frame; testGrapple = false;
        std::cout << "[test] portal carried player " << roomBefore << " -> " << currentCell << "\n";
    }
    if (phase == 1 && frame > t0 + 600) { std::cout << "[test] FAIL portal timeout, player " << pv(player.pos) << "\n"; glfwSetWindowShouldClose(gWindow, true); }

    if (phase == 2 && frame == t0 + 40) {
        shot(4);
        // 큐브 회전으로 포털 너머의 방이 바뀌는지: 지금 방은 그대로 두고 옆 칸이 있는 면을 돌린다
        glm::ivec3 cur = cubies[currentCell].pos;
        for (int ax = 0; ax < 3; ++ax) {
            // 옆 칸이 회전축 위에 있으면 돌아도 제자리라 의미가 없다
            if (cur[(ax + 1) % 3] == 0 && cur[(ax + 2) % 3] == 0) continue;
            glm::vec3 D(0.0f);
            D[ax] = cur[ax] < 1 ? 1.0f : -1.0f;
            int before = portalTarget(D);
            int layer = cur[ax] + (int)D[ax];   // 옆 칸이 속한 층. 지금 칸은 이 층에 없으므로 지금 방은 돌지 않는다
            turnSlice(ax, layer, 1);
            int after = portalTarget(D);
            std::cout << "[test] turn axis " << ax << " layer " << layer << ": portal (" << pv(D) << ") " << before << " -> " << after
                      << " current cell moved " << (cubies[currentCell].pos != cur) << "\n";
            break;
        }
    }
    // 스타일별 방 한 장씩: 툰, 픽셀, 누아르, 네온, 청사진, 미니멀(26), 실사(허브)
    static const int styleCells[7] = { 5, 6, 7, 8, 9, ARENA_CELL, HUB_CELL };
    for (int k = 0; k < 7; ++k) {
        if (phase == 2 && frame == t0 + 50 + k * 30) {
            roomCleared[styleCells[k]] = true;
            travelTo(styleCells[k], glm::vec3(0.0f));
            fadeT = 0.0f;
            player.pos = glm::vec3(-ROOM_HALF * 0.6f, 0.0f, ROOM_HALF * 0.6f);
            aimAt(glm::vec3(ROOM_HALF * 0.3f, 6.0f, -ROOM_HALF * 0.3f));
        }
        if (phase == 2 && frame == t0 + 50 + k * 30 + 25) {
            bannerT = 0.0f;
            shot(10 + k);
            std::cout << "[test] style shot cell " << styleCells[k] << " " << styleName(styleForCell(styleCells[k])) << "\n";
        }
    }
    // 변신 아이템: 인카운터 → Tab 강조 → F 획득 → C 장착 → 근접 → 던지기/회수 → 가드 반사 → 튕기기 → 휠 → Z 해제
    static int step = 0, sf = 0, killsAt = 0;
    static bool capFail = false;
    auto ck = [&](bool ok, const char* what) { if (!ok) { capFail = true; std::cout << "[test] FAIL cap: " << what << "\n"; } };
    auto addEnemy = [&](glm::vec3 p) { Enemy e{}; e.pos = p; e.alive = true; e.spawnT = 1.0f; e.hp = 1.0f; e.shootCd = 1e9f; enemies.push_back(e); };
    auto timedOut = [&](int n, const char* what) { if (frame - sf > n) { ck(false, what); return true; } return false; };
    if (phase == 2 && frame == t0 + 300) {
        phase = 3; step = 0; sf = frame;
        // 증강을 먹을수록 적이 늘어난다: 증강 10개면 첫 웨이브 12 → 약 19
        enemies.clear(); wave = 0;
        ownedAugments.assign(10, 0);
        spawnWave();
        int n = (int)enemies.size();
        std::cout << "[test] wave 1 with 10 augments: " << n << " enemies (base 12)\n";
        ck(n >= 17, "enemy count scales with augments");
        ownedAugments.clear(); enemies.clear(); wave = 0;
        int cell = 10;      // 툰 스타일 방 (색이 보인다)
        roomCleared[cell] = true;
        startEncounter(cell, ITEM_CAPTAIN);
        std::cout << "[test] encounter in room " << encounterCell << " placed-here " << encounterPlaced << "\n";
        ck(encounterCell == cell && !encounterPlaced, "encounter start");
        openCubeView();
    }
    if (phase == 3 && step == 0 && frame == sf + 1) {
        shot(40);     // Tab 화면: 이상 현상 칸 테두리 강조
        closeCubeView();
        travelTo(10, glm::vec3(0.0f));
        fadeT = 0.0f; bannerT = 0.0f;
        player.hp = 1000;
        glm::vec3 p = encounterPos;
        std::cout << "[test] encounter item at " << pv(p) << " placed " << encounterPlaced << "\n";
        ck(encounterPlaced && spotIsFree(p, 1.2f) && glm::length(glm::vec2(p.x, p.z)) > 8.0f, "encounter placement");
        player.pos = p + glm::vec3(2.2f, 0, 0);
        player.vel = glm::vec3(0.0f);
        aimAt(p + glm::vec3(0, 1.5f, 0));
        step = 1; sf = frame;
    }
    if (phase == 3 && step == 1 && frame == sf + 3) {
        shot(41);
        ck(nearEncounter(), "near encounter");
        tryInteract();
        ck(invSlots[0] == ITEM_CAPTAIN && encounterCell < 0, "item collected into slot 0");
        cKeyDown(); cKeyUp();       // C 짧게 = 첫 아이템
        ck(curAbility() && transformItem == ITEM_CAPTAIN && abilityOwns(AK_LMB) && abilityOwns(AK_SHIFT), "short C equips");
        // 빈 방(외벽만)에서 전투 확인
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const Box& b) { return b.shellDir == glm::vec3(0.0f); }), boxes.end());
        roomOpen = false;
        std::fill(std::begin(faceSolid), std::end(faceSolid), true);
        roomCleared[currentCell] = true;
        enemies.clear(); bullets.clear();
        player.pos = glm::vec3(-15.0f, 0, 0); player.vel = glm::vec3(0.0f);
        player.yaw = PI * 0.5f; player.pitch = 0.0f;     // +x 방향
        addEnemy(glm::vec3(-13.0f, 0, 0));      // 정면 2
        addEnemy(glm::vec3(-13.0f, 0, 6.0f));   // 옆 (맞으면 안 됨)
        cap.meleeCd = 0.0f;
        capMelee();
        std::cout << "[test] melee front dead " << !enemies[0].alive << " side alive " << enemies[1].alive << "\n";
        ck(!enemies[0].alive && enemies[1].alive, "melee cone");
        step = 2; sf = frame;
    }
    if (phase == 3 && step == 2 && frame == sf + 5) {
        shot(42);
        enemies.clear();
        for (float x : { -9.0f, -5.0f, -1.0f }) addEnemy(glm::vec3(x, 0, 0));
        killsAt = kills;
        abilityKey(AK_E, true);
        ck(cap.shield == SH_OUT, "E throws");
        step = 3; sf = frame;
    }
    if (phase == 3 && step == 3 && (cap.shield == SH_WAIT || timedOut(900, "throw reaches end"))) {
        std::cout << "[test] throw pierced " << kills - killsAt << " (3 in line), shield at " << pv(cap.sPos) << "\n";
        ck(kills - killsAt >= 3, "throw pierces");
        enemies.clear();
        addEnemy(glm::vec3(-13.0f, 0, 0));
        cap.meleeCd = 0.0f;
        capMelee();     // 방패 없으면 약한 맨손: 한 대로 안 죽는다
        std::cout << "[test] bare fist hp " << enemies[0].hp << " alive " << enemies[0].alive << " guard while out " << cap.guarding << "\n";
        ck(enemies[0].alive && enemies[0].hp == 0.5f, "weak fist without shield");
        aimAt(cap.sPos);
        shot(43);
        player.yaw = PI * 0.5f; player.pitch = 0.0f;
        abilityKey(AK_E, true);
        ck(cap.shield == SH_BACK, "E recalls");
        step = 4; sf = frame;
    }
    if (phase == 3 && step == 4 && (cap.shield == SH_HELD || timedOut(1200, "shield returns"))) {
        std::cout << "[test] shield caught, E cooldown " << cap.eCd << "\n";
        ck(cap.eCd > 0.0f, "E cooldown after catch");
        enemies.clear(); bullets.clear();
        abilityTestHold[AK_RMB] = true;
        step = 5; sf = frame;
    }
    if (phase == 3 && step == 5 && frame == sf + 3) {
        ck(cap.guarding, "RMB guard");
        glm::vec3 fwd = forwardDir();
        bullets.push_back({ eyePosition() + fwd * 4.0f - glm::vec3(0, 0.3f, 0), -fwd * 15.0f, false, true, 6.0f });
        shot(44);
        step = 6; sf = frame;
    }
    if (phase == 3 && step == 6) {
        bool reflected = false;
        for (const auto& b : bullets) reflected = reflected || (b.alive && b.fromPlayer);
        if (reflected || timedOut(200, "bullet reflected")) {
            std::cout << "[test] guard reflected " << reflected << " guard hits " << cap.guardHits << " hp " << player.hp << "\n";
            ck(reflected && cap.guardHits == 1 && player.hp == 1000, "reflect without damage");
            abilityUpdate(3.1f);
            ck(cap.guarding, "guard remains up past former three-second limit");
            abilityTestHold[AK_RMB] = false;
            bullets.clear(); enemies.clear();
            addEnemy(player.pos + glm::vec3(0, 0, 35.0f));
            cap.qCd = 0.0f;
            abilityKey(AK_Q, true);
            ck(cap.shield == SH_HOME, "Q returns without a target in range");
            abilityUpdate(0.02f);
            ck(cap.shield == SH_HELD && cap.qCd > 0.0f, "targetless Q returns to hand and starts cooldown");
            enemies.clear();
            for (glm::vec3 p : { glm::vec3(0, 0, 12), glm::vec3(10, 0, -10), glm::vec3(-4, 0, -16), glm::vec3(14, 0, 10), glm::vec3(6, 0, 16) }) addEnemy(p);
            killsAt = kills;
            cap.qCd = 0.0f;
            abilityKey(AK_Q, true);
            ck(cap.shield == SH_RICO, "Q ricochet");
            step = 7; sf = frame;
        }
    }
    if (phase == 3 && step == 7 && (cap.shield == SH_HELD || timedOut(1500, "ricochet comes back"))) {
        std::cout << "[test] ricochet killed " << kills - killsAt << "/5 bounces " << cap.bounces << " Q cooldown " << cap.qCd << "\n";
        ck(kills - killsAt >= 3 && cap.qCd > 0.0f, "ricochet kills and cooldown");
        revertTransform();
        ck(transformItem == -1, "Z reverts");
        ck(!curAbility() && !abilityOwns(AK_LMB) && !abilityOwns(AK_RMB) && !abilityOwns(AK_SHIFT),
            "reverting restores base keys");
        cKeyDown();     // 꾹 → 휠
        step = 8; sf = frame;
    }
    if (phase == 3 && step == 8 && (wheelOpen || timedOut(400, "wheel opens on hold"))) {
        wheelMouse(0.0, -100.0);    // 위로 밀기 → 0 번 칸
        std::cout << "[test] wheel open " << wheelOpen << " selected " << wheelSel << "\n";
        ck(wheelSel == 0, "wheel selects top");
        step = 9; sf = frame;
    }
    if (phase == 3 && step == 9 && frame == sf + 1) {
        shot(45);
        cKeyUp();
        ck(transformItem == ITEM_CAPTAIN, "wheel equips");
        std::cout << "[test] cap: " << (capFail ? "FAIL" : "ok") << "\n";
        // 욘두 화살: 2번째 처치 때 떨어지게 해 두고 두 마리 처치 → 바닥에 화살
        enemies.clear(); bullets.clear();
        arrowCount = 0;
        scheduleArrowDrop(2);
        addEnemy(glm::vec3(-10.0f, 0, 3.0f));
        addEnemy(glm::vec3(-8.0f, 0, -3.0f));
        damageEnemy(enemies[0], 1.0f, glm::vec3(1, 0, 0));
        bool early = arrowPickupActive;
        damageEnemy(enemies[1], 1.0f, glm::vec3(1, 0, 0));
        std::cout << "[test] arrow drop after 1 kill " << early << " after 2 " << arrowPickupActive << " at " << pv(arrowPickupPos) << "\n";
        ck(!early && arrowPickupActive, "arrow drops on scheduled kill");
        player.pos = arrowPickupPos + glm::vec3(0.5f, 0, 0);     // 위로 걸어가면 자동으로 줍는다
        player.vel = glm::vec3(0.0f);
        step = 20; sf = frame;
    }
    static int arrowFrames = 0, spreadKills = 0, rowKills = 0, curveK = 0, dashN = 0, lineN = 0;
    static double arrowStart = 0.0, spreadT = -1.0;
    static bool rowPlaced = false;
    if (phase == 3 && step == 20 && frame == sf + 3) {
        std::cout << "[test] arrow picked up count " << arrowCount << " pickup gone " << !arrowPickupActive << "\n";
        ck(arrowCount == 1 && !arrowPickupActive, "arrow pickup into R slot");
        enemies.clear();
        for (glm::vec3 p : { glm::vec3(5, 0, 14), glm::vec3(14, 0, -6), glm::vec3(-6, 0, -18), glm::vec3(20, 0, 15), glm::vec3(0, 0, -5), glm::vec3(-18, 0, 16) }) addEnemy(p);
        for (int k = 0; k < 6; k += 2) enemies[k].rusher = true;     // 절반은 플레이어에게 달려드는(움직이는) 적
        player.pos = glm::vec3(-15.0f, 0, 0);
        player.yaw = PI * 0.5f; player.pitch = 0.0f;
        killsAt = kills;
        useArrow();
        ck(arrow.active && arrowCount == 0, "R uses arrow");
        arrowStart = glfwGetTime();
        step = 21; sf = frame;
    }
    if (phase == 3 && step == 21) {
        if (arrow.active) {
            if (++arrowFrames == 12) { aimAt(arrow.pos); shot(46); }
            curveK = arrow.curveKills; dashN = arrow.dashes; lineN = arrow.maxLine;
            spreadKills = std::max(spreadKills, rowPlaced ? 0 : kills - killsAt);
            if (!rowPlaced && kills - killsAt >= 6) {
                // 흩어진 적을 다 잡았으면 비슷하게 일렬로 선 적 5명 → 직선으로 한 번에
                spreadT = glfwGetTime() - arrowStart;
                rowPlaced = true;
                arrow.maxLine = 0;
                rowKills = kills;
                for (int k = 0; k < 5; ++k) addEnemy(glm::vec3(-12.0f + 6.0f * k, 0, 10.0f + (k % 2 ? 0.4f : -0.4f)));
            }
        }
        if (!arrow.active || timedOut(3000, "arrow ends")) {
            double dur = glfwGetTime() - arrowStart;
            std::cout << "[test] arrow flew " << dur << "s spread " << spreadKills << "/6 in " << spreadT << "s, row kills " << kills - rowKills
                      << " curve kills " << curveK << " dashes " << dashN << " max in one line " << lineN << "\n";
            ck(dur > 4.0 && dur < 6.5, "arrow lasts 5s");
            ck(spreadT > 0.0 && spreadT < 2.0, "arrow clears spread enemies fast");
            ck(rowPlaced && kills - rowKills >= 5 && lineN >= 3 && dashN > 0, "arrow pierces a row in a straight dash");
            ck(curveK > 0, "arrow curves through spread enemies");
            std::cout << "[test] arrow: " << (capFail ? "FAIL" : "ok") << "\n";
            step = 22; sf = frame;
        }
    }
    if (phase == 3 && step == 22) {
        // 다음 판을 시작하기 전에 장애물 없는 장면에서 트레이서 능력을 확인한다.
        enemies.clear();
        boxes.clear();
        debugGiveItem(1);
        equipItem(1);
        const auto tracerCheck = [](bool ok, const char* label) {
            std::cout << "[test] tracer " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        tracerCheck(curAbility() && curAbility()->id == 2 && abilityOwns(AK_LMB) &&
            abilityOwns(AK_RMB) && abilityOwns(AK_Q) && abilityOwns(AK_E) && abilityOwns(AK_SHIFT), "controls");
        const float testTime = globalTime;
        player.pos = glm::vec3(-20, 0, 0);
        player.vel = glm::vec3(0);
        player.onGround = true;
        player.yaw = PI * 0.5f;
        player.pitch = 0.85f;
        player.hp = stats.maxHp;
        const glm::vec3 oldPos = player.pos;
        const int oldHp = player.hp;
        abilityUpdate(0.0f);
        abilityKey(AK_RMB, true);
        const glm::vec3 afterRightClick = player.pos;
        abilityKey(AK_SHIFT, true);
        tracerCheck(afterRightClick.x > oldPos.x + 1.0f && afterRightClick.y == oldPos.y &&
            glm::distance(player.pos, afterRightClick) < 0.001f, "horizontal shared blink");
        globalTime += 1.1f;
        abilityKey(AK_SHIFT, true);
        tracerCheck(player.pos.x > afterRightClick.x + 1.0f && player.pos.y == oldPos.y, "shift blink");
        player.hp = 1;
        globalTime += 2.0f;
        abilityUpdate(0.0f);                                     // 지금 자리도 기록해야 되짚을 경로가 생긴다
        abilityKey(AK_E, true);
        for (int i = 0; i < 30; ++i) abilityUpdate(0.05f);     // 역행은 1.25초 동안 지난 경로를 되짚는다
        tracerCheck(glm::distance(player.pos, oldPos) < 0.001f && player.hp == oldHp, "recall position and hp");

        player.pitch = 0.0f;
        addEnemy(player.pos + glm::vec3(4, 0, 0));
        const float beforeShot = enemies.front().hp;
        abilityKey(AK_LMB, true);
        tracerCheck(fabsf(enemies.front().hp - (beforeShot - 0.5f)) < 0.001f && enemies.front().alive,
            "both pistols hit in one volley");
        abilityKey(AK_Q, true);
        for (int i = 0; i < 6; ++i) abilityUpdate(0.06f);
        enemies.front().pos.z += 2.5f;
        addEnemy(enemies.front().pos + glm::vec3(0, 0, 7.25f));
        enemies.back().spawnT = 1.01f;
        addEnemy(enemies.front().pos + glm::vec3(0, 0, 10.0f));
        enemies.back().spawnT = 1.02f;
        for (int i = 0; i < 18; ++i) abilityUpdate(0.06f);
        tracerCheck(!enemies[0].alive && !enemies[1].alive && enemies[2].alive,
            "sticky bomb follows enemy and blasts within nine meters");
        enemies.clear();
        addEnemy(player.pos + glm::vec3(4, 0, 0));
        enemies.front().hp = 20.0f;
        for (int i = 0; i < 19; ++i) {
            abilityKey(AK_LMB, true);
            abilityUpdate(0.14f);
        }
        abilityKey(AK_LMB, true);
        tracerCheck(fabsf(enemies.front().hp - 10.5f) < 0.001f, "forty rounds in twenty volleys");
        abilityUpdate(0.90f);
        abilityKey(AK_LMB, true);
        tracerCheck(fabsf(enemies.front().hp - 10.0f) < 0.001f, "automatic reload");
        globalTime = testTime;
        restartRun();
        std::cout << "[test] restart -> cell " << currentCell << " cleared rooms " << std::count(std::begin(roomCleared), std::end(roomCleared), true)
                  << " transform " << transformItem << " items " << (invSlots[0] >= 0) << "\n";
        debugGiveItem(ITEM_CAPTAIN); debugGiveItem(ITEM_CAPTAIN);   // 디버그 키(Shift+1): 두 번 눌러도 한 칸만
        int nCap = 0;
        for (int s : invSlots) nCap += s == ITEM_CAPTAIN;
        std::cout << "[test] debug give captain slots " << nCap << (nCap == 1 && invSlots[0] == ITEM_CAPTAIN ? "" : " FAIL") << "\n";
        step = 10; sf = frame;
    }
    if (phase == 3 && step == 10 && frame == sf + 15) {
        boxes.clear();
        enemies.clear();
        bullets.clear();
        debugGiveItem(3);
        equipItem(3);
        const auto steveCheck = [](bool ok, const char* label) {
            std::cout << "[test] steve " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        player.yaw = 0.0f;
        player.pitch = -PI * 0.49f;
        const auto tapPlace = [] {
            abilityKey(AK_RMB, true);
            abilityKey(AK_RMB, false);
        };
        for (float y : {1.1f, 2.1f, 3.1f, 4.1f}) {
            player.pos = glm::vec3(0, y, 0);
            tapPlace();
        }
        const bool stacked = boxes.size() == 4 && fabsf(boxes.back().bmax().y - 3.80f) < 0.02f;
        steveCheck(stacked && groundHeightAt(player.pos, PLAYER_R) > 3.7f, "underfoot stack exceeds old limit");
        abilityUpdate(3.1f);
        steveCheck(boxes.size() == 4, "placement stays unlit");
        abilityKey(AK_RMB, true);
        abilityTestHold[AK_RMB] = true;
        abilityUpdate(0.51f);
        abilityTestHold[AK_RMB] = false;
        abilityKey(AK_RMB, false);
        abilityUpdate(1.0f);
        abilityKey(AK_RMB, true);
        abilityTestHold[AK_RMB] = true;
        abilityUpdate(0.51f);
        abilityTestHold[AK_RMB] = false;
        abilityKey(AK_RMB, false);
        addEnemy(glm::vec3(5, 0, 0));
        addEnemy(glm::vec3(7, 0, 0));
        const bool stillCounting = boxes.size() == 4;
        abilityUpdate(1.51f);
        steveCheck(stillCounting && boxes.empty(), "four blocks chain after irreversible ignition");
        steveCheck(!enemies[0].alive && enemies[1].alive, "tnt blasts within six meters");
        enemies.clear();

        player.pos = glm::vec3(-10, 0, 0);
        player.pitch = 0.0f;
        player.hp = 1;
        player.hurtT = 0.0f;
        abilityKey(AK_E, true);
        abilityTestHold[AK_E] = true;
        abilityUpdate(1.0f);
        const bool stillEating = player.hp == 1;
        abilityUpdate(0.51f);
        abilityKey(AK_E, false);
        abilityKey(AK_E, true);
        abilityUpdate(1.51f);
        abilityTestHold[AK_E] = false;
        abilityKey(AK_E, false);
        steveCheck(stillEating && player.hp == 2, "golden apple hold and cooldown");
        const float appleTestTime = globalTime;
        globalTime += 12.1f;
        player.hp = stats.maxHp;
        abilityKey(AK_E, true);
        abilityTestHold[AK_E] = true;
        abilityUpdate(1.51f);
        abilityTestHold[AK_E] = false;
        abilityKey(AK_E, false);
        const bool gainedBonus = player.hp == stats.maxHp && player.bonusHp == 1;
        player.hurtT = 0.0f;
        hurtPlayer();
        steveCheck(gainedBonus && player.hp == stats.maxHp && player.bonusHp == 0,
            "golden bonus hp absorbs the first hit");
        player.hp = 2;
        player.hurtT = 0.0f;
        globalTime = appleTestTime;

        addEnemy(player.pos + glm::vec3(0, 0, -2.0f));
        abilityKey(AK_LMB, true);
        steveCheck(!enemies.back().alive, "diamond sword melee");
        addEnemy(player.pos + glm::vec3(0, 0, -5.0f));
        enemies.back().hp = 2.0f;
        abilityKey(AK_SHIFT, true);
        abilityTestHold[AK_SHIFT] = true;
        abilityUpdate(1.0f);
        const bool waitedForRelease = enemies.back().hp == 2.0f;
        abilityTestHold[AK_SHIFT] = false;
        abilityKey(AK_SHIFT, false);
        abilityUpdate(0.10f);
        steveCheck(waitedForRelease && enemies.back().hp < 1.0f, "charged bow releases and hits");
        enemies.clear();

        abilityKey(AK_Q, true);
        const AbilityDef* steve = curAbility();
        const AbilityDecoy* golem = steve && steve->enemyDecoy ? steve->enemyDecoy() : nullptr;
        bool intercepted = false;
        if (golem) {
            const glm::vec3 center = golem->pos + glm::vec3(0, 1.2f, 0);
            bullets.push_back({center + glm::vec3(1, 0, 0), glm::vec3(-15, 0, 0), false, true, 1.0f});
            updateBullets(0.1f);
            intercepted = bullets.empty() && player.hp == 2;
        }
        steveCheck(intercepted, "golem intercepts enemy shot");
        const auto poCheck = [](bool ok, const char* label) {
            std::cout << "[test] po " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        enemies.clear();
        bullets.clear();
        player.pos = glm::vec3(0.0f);
        player.yaw = player.pitch = 0.0f;
        player.onGround = true;
        player.hp = 3;
        player.bonusHp = 0;
        player.hurtT = 0.0f;
        const float poTestTime = globalTime;
        debugGiveItem(8);
        equipItem(8);
        const AbilityDef* po = curAbility();
        poCheck(po && po->id == 9 && std::size(invSlots) == 8 && invSlots[2] == 8,
            "slot 9 equips with an eight-slot wheel");
        if (po && po->id == 9) {
            addEnemy({0.0f, 0.0f, -1.8f});
            enemies.back().hp = 10.0f;
            for (int i = 0; i < 3; ++i) {
                abilityKey(AK_LMB, true);
                globalTime += 0.26f;
                abilityUpdate(0.26f);
            }
            poCheck(std::abs(enemies.front().hp - 8.0f) < 0.01f, "left-right-finisher combo");
            player.pos.y = 14.0f;
            enemies.front().pos = {0.0f, 14.0f, -9.0f};
            addEnemy({11.0f, 14.0f, -9.0f});
            addEnemy({0.0f, 25.0f, -9.0f});
            addEnemy({0.0f, 3.0f, -9.0f});
            addEnemy({9.0f, 23.0f, -9.0f});
            abilityKey(AK_Q, true);
            poCheck(std::abs(enemies.front().hp - 4.0f) < 0.01f &&
                !enemies[1].alive && !enemies[2].alive && !enemies[3].alive && enemies[4].alive,
                "Skadoosh acquires at nine meters and blasts a twelve-meter sphere");
            player.pos.y = 0.0f;
            enemies.resize(1);
            enemies.front().pos = {0.0f, 0.0f, -1.8f};
            abilityKey(AK_RMB, true);
            player.pos.z = -0.9f;
            abilityUpdate(0.1f);
            poCheck(enemies.front().hp < 4.0f && fabsf(enemies.front().pos.z + 4.52f) < 0.01f,
                "belly bump damages and knocks back 2.72 meters");
            const float remainingBumpTravel = glm::length(po->groundVelocity(0.8f, {}, {})) * 0.8f;
            poCheck(fabsf(0.9f + remainingBumpTravel - 7.722f) < 0.01f, "belly bump travels triple its former distance");
            abilityUpdate(0.8f);

            abilityKey(AK_E, true);
            abilityUpdate(1.75f);
            abilityKey(AK_SHIFT, true);
            const glm::vec2 rollVelocity = po->groundVelocity(0.1f, {}, {});
            poCheck(rollVelocity.y < -10.0f, "roll moves forward with no movement input");
            hurtPlayerFromEnvironment();
            hurtPlayer();
            hurtPlayerFromEnvironment();
            hurtPlayer();
            poCheck(player.hp == 3 && player.hurtT == 0.0f, "inner peace blocks repeated combat and environment damage");
            abilityUpdate(0.26f);
            hurtPlayerFromEnvironment();
            poCheck(player.hp == 3, "peace leaves the roll guard available after it expires");
            hurtPlayer();
            poCheck(player.hp == 2, "ordinary damage resumes when peace expires");
            player.hurtT = 0.0f;
            hurtPlayerFromEnvironment();
            poCheck(player.hp == 1, "roll absorbs only one environment tick");
        }
        globalTime = poTestTime;
        const auto harryCheck = [](bool ok, const char* label) {
            std::cout << "[test] harry " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        enemies.clear();
        bullets.clear();
        player.pos = glm::vec3(0.0f);
        player.yaw = player.pitch = 0.0f;
        player.onGround = true;
        debugGiveItem(9);
        equipItem(9);
        const AbilityDef* harry = curAbility();
        harryCheck(harry && harry->id == 10 && std::size(invSlots) == 8, "slot ten equips on eight-slot wheel");
        if (harry && harry->id == 10) {
            addEnemy({3.0f, 0.0f, -40.0f});
            enemies.front().hp = 10.0f;
            enemies.front().shootCd = 0.0f;
            abilityKey(AK_RMB, true);
            abilityUpdate(0.16f);
            abilityKey(AK_RMB, false);
            harryCheck(enemies.front().hp == 10.0f, "early release does not fire");
            abilityKey(AK_RMB, true);
            abilityUpdate(0.34f);
            const bool heldUntilRelease = enemies.front().hp == 10.0f;
            abilityKey(AK_RMB, false);
            abilityUpdate(0.15f);
            const bool hasFlightTime = enemies.front().hp == 10.0f;
            abilityUpdate(0.85f);
            harryCheck(heldUntilRelease && hasFlightTime && enemies.front().hp < 9.0f && enemies.front().shootCd >= 1.4f,
                "charge homes toward an off-axis target and delays enemy fire");
            enemies.clear();
            addEnemy({0.0f, 0.0f, -5.0f});
            abilityKey(AK_LMB, true);
            abilityUpdate(0.12f);
            harryCheck(enemies.front().hp < 1.0f, "Stupefy bolt hits");
            addEnemy({0.7f, 0.0f, -11.0f});
            addEnemy({0.0f, 0.0f, -75.0f});
            addEnemy({3.3f, 0.0f, -5.0f});
            abilityKey(AK_Q, true);
            const bool waitingForStag = enemies.front().alive && enemies[1].alive;
            abilityUpdate(0.16f);
            const bool hitNearFirst = !enemies.front().alive && enemies[1].alive && !enemies[3].alive;
            abilityUpdate(0.17f);
            harryCheck(waitingForStag && hitNearFirst && !enemies[1].alive && enemies[2].alive, "Patronus hits in travel order and splashes off-path enemies");
            abilityUpdate(2.1f);
            harryCheck(!enemies[2].alive, "Patronus continues beyond the former 65 meter limit");
            const float beforeWallTest = globalTime;
            globalTime += 12.1f;
            enemies.clear();
            addEnemy({0.0f, 0.0f, -12.0f});
            addEnemy({0.0f, 0.0f, -29.0f});
            boxes.push_back({{0, 2, -20}, {8, 4, 1}, M_DARK, true});
            abilityKey(AK_Q, true);
            abilityUpdate(0.65f);
            boxes.pop_back();
            abilityUpdate(0.4f);
            harryCheck(!enemies[0].alive && enemies[1].alive, "Patronus stops when it reaches an obstacle");
            globalTime += 12.1f;
            enemies.clear();
            addEnemy({4.5f, 0.0f, -14.0f});
            abilityKey(AK_Q, true);
            addEnemy({-9.0f, 0.0f, -22.0f});
            addEnemy({30.0f, 0.0f, -15.0f});
            for (int i = 0; i < 55; ++i) abilityUpdate(0.02f);
            harryCheck(!enemies[0].alive && !enemies[1].alive && enemies[2].alive,
                "Patronus seeks successive targets from either side within its search radius");
            globalTime = beforeWallTest;
            abilityKey(AK_E, true);
            abilityUpdate(6.9f);
            const glm::vec3 from(0, 0.9f, 16.5f);
            const glm::vec3 incomingVelocity(0, 0, -20.0f);
            bullets.push_back({{0, 0.9f, 19.0f}, incomingVelocity, false, true, 2.0f});
            updateBullets(0.1f);
            harryCheck(bullets.size() == 1 && bullets.front().alive, "Protego leaves shots outside its 15 meter radius");
            bullets.clear();
            bullets.push_back({from, incomingVelocity, false, true, 2.0f});
            updateBullets(0.2f);
            const bool blockedAtDistance = bullets.empty();
            bullets.push_back({from, incomingVelocity, false, true, 2.0f});
            updateBullets(0.2f);
            harryCheck(blockedAtDistance && bullets.empty(),
                "Protego still intercepts multiple rear projectiles at 15 meters after 6.9 seconds");
            bullets.clear();
            abilityUpdate(0.11f);
            bullets.push_back({from, incomingVelocity, false, true, 2.0f});
            updateBullets(0.2f);
            harryCheck(bullets.size() == 1 && bullets.front().alive, "Protego expires after seven seconds");
            bullets.clear();
            abilityKey(AK_SHIFT, true);
            glm::vec3 velocity(0);
            harry->flightVelocity(0.2f, {1, 0, 0}, velocity);
            harryCheck(!player.onGround && velocity.x > 10.0f, "broom enables independent movement");
            abilityKey(AK_SHIFT, true);
            velocity.y = -12.0f;
            harry->flightVelocity(0.2f, {}, velocity);
            harryCheck(velocity.y == -4.0f, "broom dismount softens descent");
        }
        const auto pubgCheck = [](bool ok, const char* label) {
            std::cout << "[test] pubg " << label << (ok ? " ok" : " FAIL") << "\n";
        };
        boxes.clear();
        bullets.clear();
        enemies.clear();
        player.pos = glm::vec3(0);
        player.pitch = player.yaw = 0.0f;
        player.hp = 2;
        player.hurtT = 0.0f;
        debugGiveItem(10);
        equipItem(10);
        const AbilityDef* survivor = curAbility();
        pubgCheck(survivor && survivor->id == 11 && std::size(invSlots) == 8, "slot eleven fits the eight-slot wheel");
        if (survivor && survivor->id == 11) {
            addEnemy({0, 0, -20});
            enemies.front().aimT = 1;
            enemies.front().atkT = 0.2f;
            abilityKey(AK_Q, true);
            const bool resetAggro = enemies.front().aimT == 0 && enemies.front().atkT == 0;
            const auto capture = [&](int index) {
                renderFrame(w, h);
                renderHUD(w, h);
                shot(index);
            };
            capture(47);
            abilityKey(AK_RMB, true);
            const bool startsAtHip = survivor->cameraFovOverride() == 0.0f;
            abilityUpdate(0.15f);
            const float halfway = survivor->cameraFovOverride();
            abilityUpdate(0.16f);
            pubgCheck(startsAtHip && halfway > 28.0f && halfway < gfx.fov &&
                std::abs(survivor->cameraFovOverride() - 28.0f) < 0.01f, "scope zooms in gradually");
            abilityKey(AK_LMB, true);
            capture(48);
            pubgCheck(resetAggro && survivor->hidesFromEnemies() && !enemies.front().alive &&
                survivor->cameraFovOverride() > 0, "rifle hits and stealth persists through firing");
            abilityKey(AK_RMB, false);
            abilityUpdate(0.9f);
            bool keepsFiring = !survivor->reload;
            for (int i = 0; i < 6; ++i) {
                enemies.clear();
                addEnemy({0, 0, -4});
                abilityKey(AK_LMB, true);
                keepsFiring = keepsFiring && !enemies.front().alive;
                abilityUpdate(0.87f);
            }
            pubgCheck(keepsFiring, "fires beyond former magazine capacity without reload");
            enemies.clear();
            abilityKey(AK_E, true);
            abilityUpdate(0.65f);
            const bool firstPressSafe = survivor->canUnequip();
            capture(49);
            abilityKey(AK_E, false);
            abilityKey(AK_E, true);
            abilityUpdate(0.49f);
            const bool notYetArmed = survivor->canUnequip();
            abilityUpdate(0.02f);
            abilityKey(AK_E, false);
            pubgCheck(firstPressSafe && notYetArmed && !survivor->canUnequip(), "separate hold arms the grenade");
            abilityUpdate(2.9f);
            const bool delayed = player.hp == 2;
            abilityUpdate(0.11f);
            pubgCheck(delayed && player.hp == 1 && survivor->canUnequip(), "armed grenade detonates after the in-game fuse");
            abilityKey(AK_SHIFT, true);
            abilityTestHold[AK_SHIFT] = true;
            abilityUpdate(2.01f);
            abilityTestHold[AK_SHIFT] = false;
            abilityKey(AK_SHIFT, false);
            pubgCheck(player.hp == 2, "first aid restores one health");
        }
        if (const AbilityDef* genji = findAbility(2); genji && genji->test) genji->test();
        for (int item = 8; item < ITEM_COUNT; ++item) {
            if (const AbilityDef* ability = findAbility(item); ability && ability->test) ability->test();
        }
        bool allRegistered = ITEM_COUNT == 13;
        for (int item = 0; item < ITEM_COUNT; ++item) {
            const AbilityDef* ability = findAbility(item);
            allRegistered = allRegistered && ability && ability->id == item + 1;
        }
        std::cout << "[test] ability roster registers all thirteen" << (allRegistered ? " ok\n" : " FAIL\n");

        resetTransform();
        for (int item = 0; item < (int)std::size(invSlots); ++item) debugGiveItem(item);
        debugGiveItem(8);
        maybeStartEncounter();
        bool wheelIntact = std::size(invSlots) == 8 && encounterItem < 0 && bannerText == "ABILITY WHEEL FULL";
        for (int item = 0; item < (int)std::size(invSlots); ++item) wheelIntact = wheelIntact && invSlots[item] == item;
        std::cout << "[test] ability roster preserves full eight-slot wheel" << (wheelIntact ? " ok\n" : " FAIL\n");
        resetAugments();
        const int priorCell = currentCell;
        bool correctSchedule = true, differentSpecials = true, grantedSpecials = true;
        std::vector<int> offeredSpecials;
        int clears = 0;
        for (int cell = 0; cell < 13; ++cell) {
            if (cell == HUB_CELL) continue;
            currentCell = cell;
            recordAugmentClear(cell);
            recordAugmentClear(cell);  // revisiting a cleared room must not advance the schedule.
            ++clears;
            startAugmentPick();
            int specialCards = 0;
            for (int i = 0; i < augOfferCount; ++i) specialCards += augments[augOffer[i]].skill;
            const bool milestone = clears == 3 || clears == 6 || clears == 9;
            correctSchedule = correctSchedule && augOfferCount == 3 && specialCards == int(milestone);
            if (milestone && specialCards == 1) {
                const int choice = augOfferCount - 1, id = augOffer[choice];
                differentSpecials = differentSpecials &&
                    std::find(offeredSpecials.begin(), offeredSpecials.end(), id) == offeredSpecials.end();
                offeredSpecials.push_back(id);
                const unsigned before = stats.specialAugments;
                chooseAugment(choice);
                grantedSpecials = grantedSpecials && stats.specialAugments != before && ownedAugments.back() == id;
            } else {
                chooseAugment(0);
            }
        }
        std::cout << "[test] special augments only offered on clears 3, 6, 9"
                  << (correctSchedule && offeredSpecials.size() == 3 ? " ok\n" : " FAIL\n");
        std::cout << "[test] special augments award unique persistent effects"
                  << (differentSpecials && grantedSpecials ? " ok\n" : " FAIL\n");
        stats.specialAugments = (1u << 6) - 1u;
        const auto closeEnough = [](float a, float b) { return fabsf(a - b) < 0.001f; };
        const bool configuredEffects = hasSpecialAugment(SpecialAugment::TwinShot) &&
            closeEnough(specialCooldown(1.5f), 1.5f) && closeEnough(specialCooldown(5.0f), 4.0f) &&
            closeEnough(specialCooldown(15.0f), 13.0f) && closeEnough(specialDuration(10.0f), 13.0f) &&
            closeEnough(specialPush(10.0f), 13.5f) && closeEnough(specialRadius(10.0f), 12.0f) &&
            closeEnough(specialTravel(10.0f), 12.5f) && closeEnough(specialPrep(4.0f), 3.0f);
        boxes.clear();
        enemies.clear();
        player = Player{};
        equipItem(9);
        addEnemy({0, 0, -5.0f});
        enemies.front().hp = 10.0f;
        abilityKey(AK_LMB, true);
        abilityUpdate(0.16f);
        std::cout << "[test] special twin shot adds a half-damage hero projectile"
                  << (closeEnough(enemies.front().hp, 9.1f) ? " ok\n" : " FAIL\n");
        resetAugments();
        currentCell = priorCell;
        std::cout << "[test] special augment modifiers and run reset"
                  << (configuredEffects && stats.specialAugments == 0 ? " ok\n" : " FAIL\n");
        step = 30; sf = frame;
    }
    // 방 전투 유형 (roomtypes.cpp): 표, 유형별 적 구성, 파쿠르 링 통과 → 클리어, 틱뎀 안전지대
    const auto rt = [](bool ok, const std::string& label) { std::cout << "[test] room type " << label << (ok ? " ok" : " FAIL") << "\n"; };
    static glm::vec3 ringC(0.0f), ringN(0.0f, 0.0f, 1.0f);
    if (phase == 3 && step == 30 && frame == sf + 1) {
        int n[6] = {};
        for (int c = 0; c < 27; ++c) ++n[roomType(c)];
        rt(n[RT_AIR] == 6 && n[RT_SWARM] == 6 && n[RT_SNIPER] == 5 && n[RT_PARKOUR] == 5 && n[RT_TICK] == 4 && roomType(HUB_CELL) == RT_NONE,
           "table air 6 swarm 6 sniper 5 parkour 5 tick 4");
        auto cnt = [](const std::vector<int>& v, int k) { return (int)std::count(v.begin(), v.end(), k); };
        auto sw = roomWaveKinds(3, 1, 12), sn = roomWaveKinds(4, 1, 12), air = roomWaveKinds(9, 1, 12), pk = roomWaveKinds(2, 1, 12);
        rt(sw.size() >= 30 && cnt(sw, 5) == 1 && cnt(sw, 1) * 2 >= (int)sw.size() - 2 && cnt(sw, 2) + cnt(sw, 3) + cnt(sw, 4) == 0,
           "swarm mix " + std::to_string(sw.size()));
        rt(cnt(sn, 4) == 3 && sn.size() <= 6, "sniper mix");
        rt(cnt(air, 6) + cnt(air, 8) + cnt(air, 4) == (int)air.size() && cnt(air, 6) > cnt(air, 8), "air mix");
        rt(pk.size() == 3, "parkour mix");
        roomCleared[2] = false;
        travelTo(2, glm::vec3(0.0f));       // 파쿠르 (시계태엽)
        player.hp = 1000; fadeT = 0.0f; bannerT = 0.0f; waveBannerT = 0.0f;
        int rings = 0;
        for (glm::vec3 c, nn; roomRing(rings, c, nn);) ++rings;
        rt(roomUsesRings() && rings >= 4 && roomWaveCount() == 1, "parkour rings placed " + std::to_string(rings));
        if (roomRing(0, ringC, ringN)) {
            player.pos = ringC - ringN * 14.0f - glm::vec3(0, 1.6f, 0);
            player.vel = glm::vec3(0.0f);
            aimAt(ringC);
        }
    }
    if (phase == 3 && step == 30 && frame == sf + 3) {
        saveScreenshot(w, h, "shot_room_rings.ppm");
        // 테 바깥으로 지나가면 안 세고, 링 안으로 지나가면 센다. 다 지나면 다음 프레임에 방이 깨진다
        auto cross = [](glm::vec3 c, glm::vec3 nn, glm::vec3 off) {
            player.pos = c + off - nn * 2.0f - glm::vec3(0, 0.9f, 0); roomTypeUpdate(0.016f);
            player.pos = c + off + nn * 2.0f - glm::vec3(0, 0.9f, 0); roomTypeUpdate(0.016f);
        };
        glm::vec3 side = glm::normalize(glm::cross(ringN, glm::vec3(0, 1, 0)) + glm::vec3(0.0001f));
        cross(ringC, ringN, side * 5.5f);
        const std::string hud = roomTypeHud();
        rt(hud.find("RINGS 0/") != std::string::npos, "ring missed outside rim (" + hud + ")");
        glm::vec3 c, nn;
        for (int i = 0; roomRing(i, c, nn); ++i) cross(c, nn, glm::vec3(0.0f));
        rt(roomRingsDone(), "all rings passed");
        player.vel = glm::vec3(0.0f);
    }
    if (phase == 3 && step == 30 && frame == sf + 5) {
        rt(roomCleared[2], "parkour room cleared by rings");
        roomCleared[0] = false;
        travelTo(0, glm::vec3(0.0f));       // 틱뎀 (마크 지옥)
        player.hp = 3; player.hurtT = 0.0f; fadeT = 0.0f; bannerT = 0.0f;
        const glm::vec3 z = roomZoneCenter();
        player.pos = z + glm::vec3(0, 0.05f, 0);
        roomTypeUpdate(7.0f);               // 들어온 뒤 6초 유예가 지나도 안에 있으면 안 깎인다
        const int inHp = player.hp;
        player.pos = z + glm::vec3(30.0f, 0.05f, 0);
        roomTypeUpdate(3.0f);
        rt(inHp == 3 && player.hp == 2 && roomTypeWarn(), "tick damage only outside the safe zone");
        player.hp = 1000;
        player.pos = z + glm::vec3(0, 0.05f, 0);      // 안전지대를 내려다볼 빈 자리 (지형 속이면 다른 쪽)
        for (int k = 0; k < 16; ++k) {
            glm::vec3 p = z + glm::vec3(cosf(k * 0.785f) * (12.0f + k), 7.0f, sinf(k * 0.785f) * (12.0f + k));
            if (spotIsFree(p, 0.6f) && !segmentBlocked(p + glm::vec3(0, 1.6f, 0), z)) { player.pos = p; break; }
        }
        player.vel = glm::vec3(0.0f);
        aimAt(z);
    }
    if (phase == 3 && step == 30 && frame == sf + 7) {
        saveScreenshot(w, h, "shot_room_zone.ppm");
        std::cout << "[test] done\n";
        glfwSetWindowShouldClose(gWindow, true);
    }
}


// --viewshot <능력 번호> <동작> [출력 폴더]: 능력을 장착하고 앞에 적을 세운 뒤 동작을 눌러 1인칭 화면을 몇 장 남긴다 (손·효과 확인용)
// 동작: idle, lmb, lmbhold (누른 채 시선을 쓸기), rmb, rmbhold (누른 채), q, e, e3 (E 세 번 = 3타), shift. 누른 뒤 0.1 / 0.2 / 0.35 초에 viewshot_<N>_<동작>_<k>.ppm
bool viewshotStep(int w, int h, int ability, const std::string& action, const std::string& dir) {
    static double pressAt = -1.0, start = -1.0;
    static int saved = 0, presses = 0;
    static std::vector<glm::vec2> spots;   // 적 가로 위치를 고정 (걸어가 사거리 밖으로 나가지 않게)
    const double now = glfwGetTime();
    if (start < 0.0) {
        start = now;
        bullets.clear();
        enemies.clear();
        equipItem(ability - 1);
        player.vel = glm::vec3(0);
        player.hp = 1000000;
        const glm::vec3 forward(sinf(player.yaw), 0.0f, -cosf(player.yaw));
        for (int i = 0; i < 3; ++i) {
            Enemy e{};
            e.pos = player.pos + forward * (2.2f + 1.0f * i) + glm::vec3(0.5f * (i - 1), 0, 0);
            e.alive = true;
            e.hp = 50.0f;
            e.spawnT = 1.0f;
            e.shootCd = e.atkCd = 1000.0f;
            enemies.push_back(e);
            spots.push_back({e.pos.x, e.pos.z});
        }
    }
    helpT = bannerT = waveBannerT = 0.0f;
    const bool sweep = action == "lmbhold";     // 좌클을 누른 채 시선을 아래 → 위·옆으로 쓴다 (프로존 얼음 길 그리기)
    if (!enemies.empty() && !(sweep && pressAt >= 0.0)) aimAt(enemies.front().pos + glm::vec3(0, ENEMY_H * 0.5f, 0));
    if (sweep && pressAt >= 0.0) {
        const float k = (float)std::min(1.0, (now - pressAt) / 1.2);
        static float yaw0 = player.yaw;
        player.pitch = -0.35f + 0.75f * k;
        player.yaw = yaw0 + 0.8f + 0.5f * k;
    }
    for (size_t i = 0; i < enemies.size() && i < spots.size(); ++i) { enemies[i].pos.x = spots[i].x; enemies[i].pos.z = spots[i].y; }
    for (auto& e : enemies) { e.shootCd = e.atkCd = 1000.0f; if (action == "q") e.windLiftUntil = (float)globalTime + 5.0f; }
    const int needed = action == "e3" ? 3 : 1;
    const AbilityKey key = action == "rmb" || action == "rmbhold" ? AK_RMB : action == "q" ? AK_Q : action == "shift" ? AK_SHIFT :
        action == "e" || action == "e3" ? AK_E : AK_LMB;
    if (action != "idle" && presses < needed && now - start > 1.0 + 0.8 * presses) {
        abilityKey(key, true);
        if (action == "lmbhold") abilityTestHold[AK_LMB] = true;
        else if (action != "rmbhold") abilityKey(key, false);   // rmbhold: 우클릭을 누른 채로 (충전 화면)
        if (++presses == needed) pressAt = now;
    }
    if (action == "idle" && pressAt < 0.0 && now - start > 1.0) pressAt = now;
    const double times[3] = {sweep ? 0.5 : 0.1, sweep ? 1.0 : 0.2, sweep ? 1.6 : 0.35};
    if (pressAt >= 0.0 && saved < 3 && now - pressAt >= times[saved]) {
        const std::string path = dir + "/viewshot_" + std::to_string(ability) + "_" + action + "_" + std::to_string(saved) + ".ppm";
        saveScreenshot(w, h, path);
        std::cout << "[viewshot] " << path << "\n";
        ++saved;
    }
    return saved < 3 && now - start < 15.0;
}

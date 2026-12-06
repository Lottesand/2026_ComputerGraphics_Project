// 설정 창: ESC 로 열고 닫는다 (열려 있는 동안 게임은 멈춘다). 위·아래 고르기, 좌·우 바꾸기, Enter 실행.
// 값은 실행 폴더의 settings.ini 에 저장 (측정·테스트 모드는 읽지 않는다)
#include "cube.h"
#include <fstream>

GfxSettings gfx;
bool settingsOpen = false;
static int sel = 0;

static const char* PRESET_NAMES[] = { "LOW", "MEDIUM", "HIGH", "ULTRA", "CUSTOM" };
static const float SCALES[] = { 0.5f, 0.67f, 0.75f, 0.85f, 1.0f };
static const float LODS[] = { 40.0f, 60.0f, 90.0f, 130.0f, 200.0f };

static void applyPreset(int p) {
    gfx.preset = p;
    if (p == 0) { gfx.renderScale = 0.67f; gfx.lodDist = 40.0f; gfx.shadows = false; gfx.bloom = false; }
    if (p == 1) { gfx.renderScale = 0.85f; gfx.lodDist = 60.0f; gfx.shadows = true; gfx.bloom = true; }
    if (p == 2) { gfx.renderScale = 1.0f; gfx.lodDist = 90.0f; gfx.shadows = true; gfx.bloom = true; }
    if (p == 3) { gfx.renderScale = 1.0f; gfx.lodDist = 200.0f; gfx.shadows = true; gfx.bloom = true; }
}

static void apply() { glfwSwapInterval(gfx.vsync ? 1 : 0); }

static void save() {
    std::ofstream f("settings.ini");
    f << "preset " << gfx.preset << "\nscale " << gfx.renderScale << "\nlod " << gfx.lodDist << "\nshadows " << gfx.shadows
      << "\nbloom " << gfx.bloom << "\nvsync " << gfx.vsync << "\nfov " << gfx.fov << "\nsens " << gfx.sens << "\nvolume " << gfx.volume << "\n";
}

void loadSettings() {
    std::ifstream f("settings.ini");
    std::string k;
    float v;
    while (f >> k >> v) {
        if (k == "preset") gfx.preset = glm::clamp((int)v, 0, 4);
        else if (k == "scale") gfx.renderScale = glm::clamp(v, 0.5f, 1.0f);
        else if (k == "lod") gfx.lodDist = glm::clamp(v, 20.0f, 400.0f);
        else if (k == "shadows") gfx.shadows = v != 0.0f;
        else if (k == "bloom") gfx.bloom = v != 0.0f;
        else if (k == "vsync") gfx.vsync = v != 0.0f;
        else if (k == "fov") gfx.fov = glm::clamp(v, 60.0f, 110.0f);
        else if (k == "sens") gfx.sens = glm::clamp(v, 0.1f, 3.0f);
        else if (k == "volume") gfx.volume = glm::clamp(v, 0.0f, 1.0f);
    }
    apply();
}

// 목록에서 지금 값의 다음/이전 값
template <size_t N> static float stepIn(const float (&a)[N], float cur, int dir) {
    int i = 0;
    for (int k = 0; k < (int)N; ++k) if (fabsf(a[k] - cur) < fabsf(a[i] - cur)) i = k;
    return a[glm::clamp(i + dir, 0, (int)N - 1)];
}

enum { S_PRESET, S_SCALE, S_LOD, S_SHADOW, S_BLOOM, S_VSYNC, S_FOV, S_SENS, S_VOLUME, S_RESUME, S_QUIT, S_COUNT };

static void change(int dir) {
    switch (sel) {
    case S_PRESET: applyPreset(glm::clamp(gfx.preset + dir, 0, 3)); break;
    case S_SCALE: gfx.renderScale = stepIn(SCALES, gfx.renderScale, dir); gfx.preset = 4; break;
    case S_LOD: gfx.lodDist = stepIn(LODS, gfx.lodDist, dir); gfx.preset = 4; break;
    case S_SHADOW: gfx.shadows = !gfx.shadows; gfx.preset = 4; break;
    case S_BLOOM: gfx.bloom = !gfx.bloom; gfx.preset = 4; break;
    case S_VSYNC: gfx.vsync = !gfx.vsync; break;
    case S_FOV: gfx.fov = glm::clamp(gfx.fov + 5.0f * dir, 60.0f, 110.0f); break;
    case S_SENS: gfx.sens = glm::clamp(roundf((gfx.sens + 0.1f * dir) * 10.0f) * 0.1f, 0.1f, 3.0f); break;
    case S_VOLUME: gfx.volume = glm::clamp(roundf((gfx.volume + 0.1f * dir) * 10.0f) * 0.1f, 0.0f, 1.0f); break;
    default: return;
    }
    apply();
    save();
}

void settingsKey(int key) {
    if (key == GLFW_KEY_ESCAPE) settingsOpen = false;
    else if (key == GLFW_KEY_UP || key == GLFW_KEY_W) sel = (sel + S_COUNT - 1) % S_COUNT;
    else if (key == GLFW_KEY_DOWN || key == GLFW_KEY_S) sel = (sel + 1) % S_COUNT;
    else if (key == GLFW_KEY_LEFT || key == GLFW_KEY_A) change(-1);
    else if (key == GLFW_KEY_RIGHT || key == GLFW_KEY_D) change(1);
    else if (key == GLFW_KEY_ENTER || key == GLFW_KEY_SPACE) {
        if (sel == S_RESUME) settingsOpen = false;
        else if (sel == S_QUIT) glfwSetWindowShouldClose(gWindow, true);
        else change(1);
    }
}

static std::string pct(float v) { return std::to_string((int)std::lround(v * 100.0f)) + "%"; }

void drawSettings(Batch2D& b, int w, int h) {
    float ui = h / 720.0f, cx = w * 0.5f;
    b.rect(0, 0, (float)w, (float)h, glm::vec4(0, 0, 0, 0.7f));
    float pw = 560 * ui, ph = 504 * ui, px = cx - pw * 0.5f, py = h * 0.5f - ph * 0.5f;
    b.rect(px - 2 * ui, py - 2 * ui, pw + 4 * ui, ph + 4 * ui, glm::vec4(0.3f, 0.9f, 1.0f, 0.8f));
    b.rect(px, py, pw, ph, glm::vec4(0.05f, 0.07f, 0.1f, 0.96f));
    drawTextCentered(b, cx, py + ph - 44 * ui, 3.2f * ui, "SETTINGS", glm::vec4(0.6f, 1.0f, 1.0f, 1.0f));

    auto onoff = [](bool v) { return std::string(v ? "ON" : "OFF"); };
    char sens[16];
    snprintf(sens, sizeof(sens), "%.2f", gfx.sens);
    const std::pair<std::string, std::string> rows[S_COUNT] = {
        { "GRAPHICS QUALITY", PRESET_NAMES[gfx.preset] },
        { "RENDER SCALE", pct(gfx.renderScale) },
        { "DISTANT DETAIL", std::to_string((int)gfx.lodDist) + " M" },
        { "SHADOWS", onoff(gfx.shadows) },
        { "BLOOM", onoff(gfx.bloom) },
        { "VSYNC", onoff(gfx.vsync) },
        { "FIELD OF VIEW", std::to_string((int)gfx.fov) },
        { "MOUSE SENSITIVITY", sens },
        { "SOUND VOLUME", pct(gfx.volume) },
        { titleOpen ? "BACK" : "RESUME", "" },
        { "QUIT GAME", "" },
    };
    float y = py + ph - 100 * ui;
    for (int i = 0; i < S_COUNT; ++i) {
        bool on = i == sel;
        if (i == S_RESUME) y -= 14 * ui;
        if (on) b.rect(px + 16 * ui, y - 8 * ui, pw - 32 * ui, 30 * ui, glm::vec4(0.3f, 0.9f, 1.0f, 0.18f));
        glm::vec4 c = on ? glm::vec4(1.0f, 0.85f, 0.3f, 1.0f) : glm::vec4(1, 1, 1, 0.85f);
        drawText(b, px + 32 * ui, y, 1.9f * ui, rows[i].first, c);
        if (!rows[i].second.empty()) {
            std::string v = "< " + rows[i].second + " >";
            drawText(b, px + pw - 32 * ui - textWidth(v, 1.9f * ui), y, 1.9f * ui, v, c);
        }
        y -= 34 * ui;
    }
    drawTextCentered(b, cx, py + 18 * ui, 1.4f * ui, "UP/DOWN SELECT   LEFT/RIGHT CHANGE   ENTER   ESC CLOSE", glm::vec4(1, 1, 1, 0.6f));
}

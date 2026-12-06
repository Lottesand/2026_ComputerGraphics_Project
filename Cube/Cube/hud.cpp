// HUD: 2D 동차좌표 변환, 도트 글꼴, 아이콘 아틀라스
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "cube.h"
#undef APIENTRY     // GLEW 가 정의한 것과 겹친다
#include <windows.h>
#include <map>

// ===================================================================
// 아틀라스: 스킬 아이콘(assets/hud/icons, 흰색 + 알파) 을 한 장에 붙인다. HUD 는 여전히 한 번에 그린다 (hud_fragment.glsl 에서 색을 곱한다)
// 글자는 예전부터 쓰던 5x7 비트맵 글꼴
// ===================================================================
namespace {
const int ATLAS = 2048, ICON = 128;     // 아이콘 256칸 (능력별 무기 아이콘까지 64개를 넘는다)
const char INF_CH = '';             // ∞ 자리 (탄약 무한)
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
    {'!',{0x04,0x04,0x04,0x04,0x04,0x00,0x04}}, {'',{0x00,0x00,0x0A,0x15,0x0A,0x00,0x00}},
};

std::map<std::string, std::pair<glm::vec2, glm::vec2>> icons;
GLuint atlasTex = 0;
bool atlasTried = false;

const unsigned char* glyphFor(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    for (const auto& g : FONT)
        if (g.c == ch) return g.rows;
    return nullptr;
}

// assets/hud/icons/<이름>.png (128x128, 흰색 + 알파) 를 아틀라스에 붙인다
void loadIcons(std::vector<uint8_t>& px) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("assets/hud/icons/*.png", &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    int x = 0, y = 0;
    do {
        std::vector<uint8_t> img; unsigned w = 0, hh = 0;
        std::string name = fd.cFileName;
        if (!decodeImageRGBA("assets/hud/icons/" + name, img, w, hh) || w != ICON || hh != ICON) continue;
        if (x + ICON > ATLAS) { x = 0; y += ICON; }
        if (y + ICON > ATLAS) break;
        for (int r = 0; r < ICON; ++r)
            memcpy(&px[((size_t)(y + r) * ATLAS + x) * 4], &img[(size_t)r * ICON * 4], ICON * 4);
        icons[name.substr(0, name.size() - 4)] = { glm::vec2((x + 1.0f) / ATLAS, (y + 1.0f) / ATLAS),
                                                   glm::vec2((x + ICON - 1.0f) / ATLAS, (y + ICON - 1.0f) / ATLAS) };
        x += ICON;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

void ensureAtlas() {
    if (atlasTried) return;
    atlasTried = true;
    std::vector<uint8_t> px((size_t)ATLAS * ATLAS * 4, 0);
    for (size_t i = 0; i < px.size(); i += 4) px[i] = px[i + 1] = px[i + 2] = 255;
    loadIcons(px);
    glGenTextures(1, &atlasTex);
    glBindTexture(GL_TEXTURE_2D, atlasTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ATLAS, ATLAS, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// 글자 폭은 예전과 같다 (한 글자 6s). f 는 남겨 둔 굵기 자리: 1 = 큰 숫자·제목 (점 사이 틈 없이 꽉)
float textWidthF(int, const std::string& str, float s) { return str.empty() ? 0.0f : (str.size() * 6.0f - 1.0f) * s; }

void drawTextF(Batch2D& b, int, float x, float y, float s, const std::string& str, const glm::vec4& col, bool shadow = true) {
    // 예전부터 써 온 5x7 비트맵 글꼴 그대로: 점 하나 = s 크기 사각형, 반 칸 어긋난 그림자
    for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
        glm::vec4 c = pass == 0 ? glm::vec4(0, 0, 0, col.a * 0.5f) : col;
        float off = pass == 0 ? s * 0.5f : 0.0f;
        float cx = x;
        for (char ch : str) {
            if (const unsigned char* g = glyphFor(ch))
                for (int r = 0; r < 7; ++r)
                    for (int k = 0; k < 5; ++k)
                        if (g[r] & (0x10 >> k)) b.rect(cx + k * s + off, y + (6 - r) * s - off, s, s, c);
            cx += 6.0f * s;
        }
    }
}
}  // namespace

float textWidth(const std::string& s, float scale) { return textWidthF(0, s, scale); }

// 능력 HUD 가 그리는 "[Q] 이름 3S" 같은 쿨다운 줄을 가로챈다 (능력 파일은 그대로 두고 아이콘 묶음으로 보여 준다)
static std::vector<std::string>* hudCapture = nullptr;
static bool hudHolo = false;     // renderHUD 만 홀로그램 효과 (큐브 화면은 그대로)

void drawText(Batch2D& b, float x, float y, float s, const std::string& str, const glm::vec4& col) {
    if (hudCapture && !str.empty() && (str[0] == '[' || str.rfind("AMMO ", 0) == 0 || str == "RELOADING")) {
        hudCapture->push_back(str);
        return;
    }
    drawTextF(b, 0, x, y, s, str, col);
}

void drawTextCentered(Batch2D& b, float cx, float y, float s, const std::string& str, const glm::vec4& col) {
    drawText(b, cx - textWidth(str, s) * 0.5f, y, s, str, col);
}

// 두께 t 인 선분 하나 (사각형 두 삼각형)
static void hudLine(Batch2D& b, glm::vec2 p, glm::vec2 q, float t, const glm::vec4& col) {
    glm::vec2 d = q - p;
    float L = glm::length(d);
    if (L < 1e-4f) { d = glm::vec2(1, 0); L = 1.0f; }
    glm::vec2 n = glm::vec2(-d.y, d.x) / L * (t * 0.5f), e = d / L * (t * 0.5f);   // 끝을 반 두께 늘려 꺾인 곳이 비지 않게
    p -= e; q += e;
    b.tri(p - n, q - n, q + n, col);
    b.tri(p - n, q + n, p + n, col);
}

// 빛 번짐 선: 넓고 옅은 선 위에 가는 밝은 선
static void glowLine(Batch2D& b, glm::vec2 p, glm::vec2 q, float t, const glm::vec4& col) {
    hudLine(b, p, q, t * 4.0f, glm::vec4(col.r, col.g, col.b, col.a * 0.12f));
    hudLine(b, p, q, t, col);
}

// 헬멧 바이저 느낌: from 이후에 그린 점들을 화면 가장자리 세로줄 edgeX 를 축으로 안쪽으로 눕힌 판에 투영한다.
// 가운데로 갈수록 멀어져서 작아지고 화면 가운데 높이(midY) 쪽으로 모인다
static void visorTilt(Batch2D& b, size_t from, float edgeX, float midY, float k) {
    for (size_t i = from; i + 1 < b.tris.size(); i += Batch2D::STRIDE) {
        float& x = b.tris[i]; float& y = b.tris[i + 1];
        float f = 1.0f / (1.0f + k * fabsf(x - edgeX));
        x = edgeX + (x - edgeX) * f;
        y = midY + (y - midY) * f;
    }
}

// 둥근 사각형: 채움(fill.a > 0)과 가는 테두리
static void roundBox(Batch2D& b, float x, float y, float w, float h, float r, float t, const glm::vec4& fill, const glm::vec4& line) {
    std::vector<glm::vec2> pts;
    glm::vec2 c[4] = { { x + w - r, y + h - r }, { x + r, y + h - r }, { x + r, y + r }, { x + w - r, y + r } };
    for (int k = 0; k < 4; ++k)
        for (int j = 0; j <= 4; ++j) {
            float a = (k + j / 4.0f) * PI * 0.5f;
            pts.push_back(c[k] + glm::vec2(cosf(a), sinf(a)) * r);
        }
    glm::vec2 m(x + w * 0.5f, y + h * 0.5f);
    for (size_t i = 0; i < pts.size(); ++i) {
        glm::vec2 p = pts[i], q = pts[(i + 1) % pts.size()];
        if (fill.a > 0.0f) b.tri(m, p, q, fill);
        hudLine(b, p, q, t, line);
    }
}

static void ring(Batch2D& b, glm::vec2 c, float r, float t, const glm::vec4& col, int n = 48) {
    for (int k = 0; k < n; ++k)
        hudLine(b, c + r * glm::vec2(cosf(2 * PI * k / n), sinf(2 * PI * k / n)),
                   c + r * glm::vec2(cosf(2 * PI * (k + 1) / n), sinf(2 * PI * (k + 1) / n)), t, col);
}

static void disk(Batch2D& b, glm::vec2 c, float r, const glm::vec4& col, int n = 48) {
    for (int k = 0; k < n; ++k)
        b.tri(c, c + r * glm::vec2(cosf(2 * PI * k / n), sinf(2 * PI * k / n)),
                 c + r * glm::vec2(cosf(2 * PI * (k + 1) / n), sinf(2 * PI * (k + 1) / n)), col);
}

// 폭에 맞게 단어 단위로 줄바꿈
static std::vector<std::string> wrapText(const std::string& s, float maxW, float scale) {
    std::vector<std::string> lines;
    std::string cur, word;
    auto flush = [&]() {
        if (word.empty()) return;
        std::string t = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && textWidth(t, scale) > maxW) { lines.push_back(cur); cur = word; }
        else cur = t;
        word.clear();
    };
    for (char c : s) { if (c == ' ') flush(); else word += c; }
    flush();
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

// 계열 단계를 작은 칸으로: 가진 단계는 채우고 남은 단계는 빈 칸
// 인벤토리 휠 (C 꾹): 8칸, 맨 위가 0 번이고 시계방향. 마우스를 민 방향의 칸이 밝아진다
static void drawWheel(Batch2D& b, int w, int h) {
    float ui = h / 720.0f, cx = w * 0.5f, cy = h * 0.5f, R0 = 70.0f * ui, R1 = 230.0f * ui;
    auto P = [&](float a, float r) { return glm::vec2(cx + sinf(a) * r, cy + cosf(a) * r); };
    for (int i = 0; i < 8; ++i) {
        float a0 = (i - 0.5f) * PI / 4.0f, a1 = (i + 0.5f) * PI / 4.0f;
        glm::vec4 fill = i == wheelSel ? glm::vec4(1, 1, 1, 0.28f) : glm::vec4(0, 0, 0, 0.42f);
        for (int k = 0; k < 6; ++k) {
            float u0 = a0 + (a1 - a0) * k / 6.0f, u1 = a0 + (a1 - a0) * (k + 1) / 6.0f;
            b.tri(P(u0, R0), P(u0, R1), P(u1, R1), fill);
            b.tri(P(u0, R0), P(u1, R1), P(u1, R0), fill);
        }
        // 칸 사이 경계선
        glm::vec2 e0 = P(a0, R0), e1 = P(a0, R1), n = glm::normalize(glm::vec2(e1.y - e0.y, e0.x - e1.x)) * (1.2f * ui);
        b.tri(e0 - n, e1 - n, e1 + n, glm::vec4(1, 1, 1, 0.6f));
        b.tri(e0 - n, e1 + n, e0 + n, glm::vec4(1, 1, 1, 0.6f));
        glm::vec2 lp = P(i * PI / 4.0f, (R0 + R1) * 0.5f);
        bool has = invSlots[i] >= 0;
        std::string label = has ? abilityName(invSlots[i]) : "EMPTY";
        glm::vec4 col = has ? (i == wheelSel ? glm::vec4(1.0f, 0.85f, 0.3f, 1.0f) : glm::vec4(1, 1, 1, 0.95f)) : glm::vec4(1, 1, 1, 0.3f);
        float s = 1.3f * ui;
        if (label.size() > 10) {
            size_t sp = label.find(' ');
            if (sp != std::string::npos) {
                drawTextCentered(b, lp.x, lp.y + 2 * ui, s, label.substr(0, sp), col);
                drawTextCentered(b, lp.x, lp.y - 12 * ui, s, label.substr(sp + 1), col);
                continue;
            }
        }
        drawTextCentered(b, lp.x, lp.y - 4 * ui, s, label, col);
    }
    // 가운데 고리
    for (int k = 0; k < 48; ++k) {
        float u0 = 2.0f * PI * k / 48.0f, u1 = 2.0f * PI * (k + 1) / 48.0f;
        b.tri(P(u0, R0 - 6 * ui), P(u0, R0), P(u1, R0), glm::vec4(1, 1, 1, 0.85f));
        b.tri(P(u0, R0 - 6 * ui), P(u1, R0), P(u1, R0 - 6 * ui), glm::vec4(1, 1, 1, 0.85f));
    }
    const glm::vec4 hint(1, 1, 1, 0.9f);
    drawTextCentered(b, cx, cy - 5 * ui, 1.4f * ui, "ITEMS", hint);
    drawTextCentered(b, cx, cy - 253 * ui, 1.5f * ui, "[RMB] STOW SELECTED ABILITY", hint);
    if (reserveSelection >= 0) {
        drawTextCentered(b, cx, cy - 274 * ui, 1.5f * ui,
            std::string("RESERVE: ") + abilityName(reserveSelection) + "  [SCROLL] CYCLE", hint);
        drawTextCentered(b, cx, cy - 295 * ui, 1.5f * ui, "[LMB] MOVE RESERVE TO SELECTED EMPTY SLOT", hint);
    }
}

void renderHUD(int w, int h) {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float ui = h / 720.0f;
    float cx = w * 0.5f, cy = h * 0.5f;
    Batch2D b;
    glm::vec4 white(1, 1, 1, 0.9f), cyan(0.45f, 0.92f, 1.0f, 1.0f);
    if (titleOpen) {        // 타이틀 화면이면 게임 HUD 대신
        drawTitle(b, w, h);
        if (settingsOpen) drawSettings(b, w, h);
        hudHolo = true;
        flushHUD(b, w, h);
        return;
    }

    if (!player.dead) {
        float g = (focusActive ? 9.0f : 6.0f) * ui, l = 6.0f * ui, t = 2.0f * ui;
        // 줄을 걸 수 있는 곳을 보고 있으면 조준점이 초록, 기차에 매달려 있으면 노랑
        glm::vec4 cc = grap.onTrain ? glm::vec4(1.0f, 0.85f, 0.2f, 1.0f)
                     : (grappleAimOK ? glm::vec4(0.45f, 1.0f, 0.5f, 1.0f) : (focusActive ? cyan : white));
        b.rect(cx - g - l, cy - t * 0.5f, l, t, cc);
        b.rect(cx + g, cy - t * 0.5f, l, t, cc);
        b.rect(cx - t * 0.5f, cy - g - l, t, l, cc);
        b.rect(cx - t * 0.5f, cy + g, t, l, cc);
        b.rect(cx - t * 0.5f, cy - t * 0.5f, t, t, cc);
        // 열린 포털을 조준하면 조준점 아래에 목적지: "> 12 KINGS ROW"
        if (!grap.active) if (int to = portalAimCell(); to >= 0) {
            std::string label = "> " + std::to_string(to) + " " + roomTitle(to);
            float tw = textWidth(label, 2.0f * ui);
            b.rect(cx - tw * 0.5f - 8 * ui, cy - 46 * ui, tw + 16 * ui, 26 * ui, glm::vec4(0, 0, 0, 0.6f));     // 밝은 막 위에서도 읽히게
            drawTextCentered(b, cx, cy - 39 * ui, 2.0f * ui, label, white);
        }
    }

    drawBossHud(b, w, h);
    const AbilityDef* ab = curAbility();
    std::vector<std::string> rows;
    if (ab && ab->drawHud) {
        size_t from = b.tris.size();
        hudCapture = &rows;
        ab->drawHud(b, w, h);
        hudCapture = nullptr;
        // 능력이 오른쪽 아래에 쌓는 나머지 글자는 스킬 묶음 위로 올린다
        const int T = 3 * Batch2D::STRIDE;
        for (size_t i = from; i + T <= b.tris.size(); i += T) {
            bool corner = true;
            for (int v = 0; v < 3; ++v)
                if (b.tris[i + v * Batch2D::STRIDE] < w * 0.65f || b.tris[i + v * Batch2D::STRIDE + 1] > h * 0.42f) corner = false;
            if (corner)
                for (int v = 0; v < 3; ++v) b.tris[i + v * Batch2D::STRIDE + 1] += 110 * ui;
        }
    }
    const glm::vec4 panel(0.01f, 0.04f, 0.07f, 0.55f), grey(0.75f, 0.8f, 0.85f, 0.35f);
    const float tiltK = 0.3f / w;     // 사진 정도로 살짝만 (가장자리에서 멀수록 조금 작아진다)
    auto cyanA = [&](float a) { return glm::vec4(cyan.r, cyan.g, cyan.b, a); };

    // 왼쪽 위 레이더: 바라보는 쪽이 위. RANGE m 안의 적은 점, 그보다 멀면 테두리에 흐린 점, 높이 차이가 크면 위·아래 삼각형
    float radarR = 64 * ui;
    {
        size_t from = b.tris.size();
        glm::vec2 c(26 * ui + radarR, h - 26 * ui - radarR);
        const float RANGE = 45.0f, half = 0.62f;
        disk(b, c, radarR, panel, 64);
        // 시야 부채꼴: 가운데가 진하고 끝으로 갈수록 옅게
        for (int k = 0; k < 16; ++k) {
            float a0 = -half + 2 * half * k / 16, a1 = -half + 2 * half * (k + 1) / 16;
            b.vert(c.x, c.y, glm::vec4(0.55f, 1.0f, 0.75f, 0.32f));
            b.vert(c.x + radarR * sinf(a0), c.y + radarR * cosf(a0), glm::vec4(0.55f, 1.0f, 0.75f, 0.03f));
            b.vert(c.x + radarR * sinf(a1), c.y + radarR * cosf(a1), glm::vec4(0.55f, 1.0f, 0.75f, 0.03f));
        }
        ring(b, c, radarR, 6.0f * ui, cyanA(0.10f), 64);
        ring(b, c, radarR, 1.5f * ui, cyanA(0.95f), 64);
        ring(b, c, radarR * 0.66f, 1.0f * ui, cyanA(0.16f), 48);
        ring(b, c, radarR * 0.33f, 1.0f * ui, cyanA(0.16f), 32);
        for (int k = 0; k < 24; ++k) {   // 눈금
            float a = 2 * PI * k / 24, l = (k % 6 == 0 ? 7.0f : 3.5f) * ui;
            glm::vec2 d(sinf(a), cosf(a));
            hudLine(b, c + d * (radarR - l), c + d * radarR, 1.2f * ui, cyanA(k % 6 == 0 ? 0.9f : 0.45f));
        }
        glm::vec4 me(1.0f, 0.88f, 0.35f, 1.0f);
        b.tri(c + glm::vec2(0, 6 * ui), c + glm::vec2(-4.5f * ui, -4.5f * ui), c + glm::vec2(0, -2 * ui), me);
        b.tri(c + glm::vec2(0, 6 * ui), c + glm::vec2(0, -2 * ui), c + glm::vec2(4.5f * ui, -4.5f * ui), me);
        glm::vec3 f(sinf(player.yaw), 0, -cosf(player.yaw)), r(cosf(player.yaw), 0, sinf(player.yaw));
        for (const Enemy& e : enemies) {
            if (!e.alive) continue;
            glm::vec3 d = e.pos - player.pos;
            glm::vec2 p(glm::dot(d, r), glm::dot(d, f));
            float L = glm::length(p) / RANGE;
            bool isFar = L > 1.0f;
            if (isFar) p /= L;
            glm::vec2 q = c + p / RANGE * radarR * 0.9f;
            glm::vec4 ec(1.0f, 0.28f, 0.22f, isFar ? 0.5f : 1.0f);
            disk(b, q, (isFar ? 4.0f : 6.0f) * ui, glm::vec4(ec.r, ec.g, ec.b, ec.a * 0.22f), 12);
            disk(b, q, (isFar ? 2.0f : 3.0f) * ui, ec, 10);
            if (fabsf(d.y) > 4.0f) {     // 위·아래에 있는 적
                float sgn = d.y > 0 ? 1.0f : -1.0f, o = 5.5f * ui * sgn;
                b.tri(q + glm::vec2(-2.5f * ui, o), q + glm::vec2(2.5f * ui, o), q + glm::vec2(0, o + 3.5f * ui * sgn), ec);
            }
        }
        visorTilt(b, from, 0.0f, h * 0.5f, tiltK);
    }

    // 왼쪽 아래 체력: 굵은 큰 숫자(백분율) + 칸 막대 (칸 하나 = 체력 1, 보너스 체력은 금색으로 이어서)
    {
        size_t from = b.tris.size();
        float x0 = 30 * ui, y0 = 28 * ui, hs = 4.6f * ui;
        float frac = stats.maxHp > 0 ? std::clamp(player.hp / (float)stats.maxHp, 0.0f, 1.0f) : 0.0f;
        bool low = frac <= 0.34f;
        float pulse = low ? 0.6f + 0.4f * sinf(globalTime * 8.0f) : 1.0f;
        glm::vec4 hc = low ? glm::vec4(1.0f, 0.32f, 0.25f, pulse) : cyan;
        std::string num = std::to_string((int)lroundf(frac * 100.0f));
        drawTextF(b, 1, x0, y0, hs, num, glm::vec4(1, 1, 1, 0.97f));
        float bx = x0 + textWidthF(1, num, hs) + 14 * ui, bw = 300 * ui, bh = 10 * ui, by = y0 + 3 * ui;
        b.rect(bx - 3 * ui, by - 3 * ui, bw + 6 * ui, bh + 6 * ui, panel);
        int total = std::max(1, stats.maxHp + player.bonusHp);
        float seg = bw / total;
        for (int i = 0; i < total; ++i) {
            bool gold = i >= stats.maxHp, on = gold || i < player.hp;
            glm::vec4 c1 = gold ? glm::vec4(1.0f, 0.85f, 0.2f, 1.0f) : (on ? hc : glm::vec4(1, 1, 1, 0.08f));
            glm::vec4 c0 = on ? glm::vec4(c1.r * 0.55f, c1.g * 0.55f, c1.b * 0.55f, c1.a) : c1;   // 아래쪽이 어두운 그러데이션
            float sx = bx + i * seg, sw = seg - 3 * ui;
            b.vert(sx, by, c0); b.vert(sx + sw, by, c0); b.vert(sx + sw, by + bh, c1);
            b.vert(sx, by, c0); b.vert(sx + sw, by + bh, c1); b.vert(sx, by + bh, c1);
            if (on) b.rect(sx, by + bh + 2 * ui, sw, 2 * ui, glm::vec4(c1.r, c1.g, c1.b, 0.18f));
        }
        glowLine(b, glm::vec2(bx, by - 8 * ui), glm::vec2(bx + bw * 0.55f, by - 8 * ui), 1.2f * ui, cyanA(0.6f));
        hudLine(b, glm::vec2(bx + bw * 0.6f, by - 8 * ui), glm::vec2(bx + bw * 0.75f, by - 8 * ui), 1.2f * ui, cyanA(0.3f));
        for (int i = 0; i < 6; ++i)
            b.rect(bx + i * 7 * ui, by + bh + 8 * ui, 4 * ui, 1.5f * ui, cyanA(0.55f));
        drawTextF(b, 0, bx + bw + 9 * ui, by + 1 * ui, 1.3f * ui, "HP", cyanA(0.85f));
        visorTilt(b, from, 0.0f, h * 0.5f, tiltK);
    }

    // 오른쪽 아래 스킬 묶음: 좌클 우클 Q E SHIFT R + 탄약 + 무기. 쿨다운은 시계방향으로 걷히는 어둠 + 남은 초
    {
        // 능력 쿨다운 줄 읽기: "[Q] GIANT SLAM 4S", "[RMB/SHIFT] BLINK READY", "[E] PROTEGO ACTIVE / CD 3S" ...
        enum { K_LMB, K_RMB, K_Q, K_E, K_SHIFT, K_R, K_N };
        struct Row { bool has = false; int secs = 0; bool active = false; std::string text; };
        Row rk[K_N];
        std::string ammo;
        bool reloading = false;
        for (const std::string& row : rows) {
            if (row == "RELOADING") { reloading = true; continue; }
            if (row.rfind("AMMO ", 0) == 0) { ammo = row.substr(5); continue; }
            size_t close = row.find(']');
            if (close == std::string::npos) continue;
            std::string keys = row.substr(1, close - 1), rest = row.substr(close + 1);
            Row r; r.has = true; r.text = row;
            size_t sp = rest.find_last_of(' ');
            std::string last = sp == std::string::npos ? rest : rest.substr(sp + 1);
            if (!last.empty() && last.back() == 'S') last.pop_back();
            if (!last.empty() && last.find_first_not_of("0123456789") == std::string::npos) r.secs = std::stoi(last);
            for (const char* word : { "ACTIVE", "CHARGING", "HEALING", "DRINKING", "REWINDING", "RETURNING", "BOUNCING", "RELEASE" })
                if (rest.find(word) != std::string::npos) r.active = true;
            for (size_t p0 = 0; p0 <= keys.size(); ) {
                size_t p1 = keys.find('/', p0);
                std::string k = keys.substr(p0, p1 == std::string::npos ? std::string::npos : p1 - p0);
                int idx = k == "LMB" ? K_LMB : k == "RMB" ? K_RMB : k == "Q" ? K_Q : k == "E" ? K_E : k == "SHIFT" ? K_SHIFT : -1;
                if (idx >= 0) rk[idx] = r;
                if (p1 == std::string::npos) break;
                p0 = p1 + 1;
            }
        }
        // 초 단위 글자에서 부드러운 비율로: 숫자가 바뀐 순간이 정확한 남은 시간이라 그때 끝 시각을 다시 맞춘다
        struct Track { float last = 0, end = 0, peak = 1, flash = 0; };
        static Track tr[K_N];
        static int trAbility = -2;
        int abId = ab ? ab->id : -1;
        if (abId != trAbility) { for (Track& t : tr) t = Track(); trAbility = abId; }
        auto smooth = [&](int k, float remain, bool exact) {
            Track& t = tr[k];
            float now = globalTime;
            if (remain <= 0.0f) {
                if (t.last > 0.0f) t.flash = 1.0f;
                t.last = 0.0f;
                return 0.0f;
            }
            if (exact) {
                if (t.last <= 0.0f || remain > t.last + 0.05f) t.peak = remain;
                t.last = remain;
                return std::clamp(remain / t.peak, 0.0f, 1.0f);
            }
            if (t.last <= 0.0f || remain > t.last) { t.peak = remain; t.end = now + remain; }
            else if (remain < t.last) t.end = now + remain;
            t.last = remain;
            return std::clamp((t.end - now) / t.peak, 0.0f, 1.0f);
        };
        static double prevT = glfwGetTime();
        float fdt = (float)std::min(0.1, glfwGetTime() - prevT);
        prevT = glfwGetTime();
        for (Track& t : tr) t.flash = std::max(0.0f, t.flash - fdt * 2.5f);

        struct Slot { const char* key; std::string icon; bool on; float cd; int secs; float fill; bool active; glm::vec4 col; std::string note; };
        auto iconFor = [&](const char* k, const char* base) {
            std::string a = "a" + std::to_string(abId) + "_" + k;
            return icons.count(a) ? a : std::string(base);
        };
        Slot sl[K_N];
        const char* keyName[K_N] = { "LMB", "RMB", "Q", "E", "SHIFT", "R" };
        const char* keyLow[K_N] = { "lmb", "rmb", "q", "e", "shift", "r" };
        const char* baseIcon[K_N] = { "base_lmb", "base_rmb", "", "", "base_shift", "base_r" };
        AbilityKey akey[5] = { AK_LMB, AK_RMB, AK_Q, AK_E, AK_SHIFT };
        for (int k = 0; k < K_N; ++k) {
            Slot& s = sl[k];
            s = { keyName[k], iconFor(keyLow[k], baseIcon[k]), false, 0.0f, 0, -1.0f, false, cyan, "" };
            // "[RMB/SHIFT] BLINK" 처럼 한 줄을 나눠 쓰는 키는 짝 키의 능력 아이콘을 같이 쓴다
            if (rk[k].has && !icons.count("a" + std::to_string(abId) + "_" + keyLow[k]))
                for (int o = 0; o < 5; ++o)
                    if (o != k && rk[o].text == rk[k].text && icons.count("a" + std::to_string(abId) + "_" + keyLow[o]))
                        s.icon = "a" + std::to_string(abId) + "_" + keyLow[o];
            bool owned = k < 5 && ab && abilityOwns(akey[k]);
            if (owned || rk[k].has) {
                s.on = true;
                s.secs = rk[k].secs;
                s.active = rk[k].active;
                s.cd = smooth(k, (float)rk[k].secs, false);
            } else if (k == K_LMB) {
                s.on = true;
                s.cd = smooth(k, player.fireCd, true);
            } else if (k == K_RMB) {
                s.on = true; s.active = grap.active;
            } else if (k == K_SHIFT) {
                s.on = true; s.fill = focusEnergy; s.active = focusActive;
            } else if (k == K_R) {
                s.on = arrowCount > 0 || arrow.active;
                s.active = arrow.active;
                s.col = glm::vec4(1.0f, 0.42f, 0.3f, 1.0f);
                if (arrow.active) { s.cd = smooth(k, arrow.t, true); s.secs = (int)ceilf(arrow.t); }
                else if (arrowCount > 0) s.note = "X" + std::to_string(arrowCount);
            }
            if (k < 5 && !ab && (k == K_Q || k == K_E)) s.on = false;
        }

        size_t from = b.tris.size();
        float S = 44 * ui, gap = 9 * ui, y0 = 30 * ui, right = w - 26 * ui;
        // 무기 (윤곽 아이콘이 있으면 그것, 없으면 선으로)
        float gw = 104 * ui, gx = right - gw;
        const std::string wIcon = icons.count("a" + std::to_string(abId) + "_weapon") ? "a" + std::to_string(abId) + "_weapon" : "weapon";   // 능력마다 무기 그림
        if (icons.count(wIcon)) {
            auto& uv = icons[wIcon];
            b.quadUV(gx, y0 - 30 * ui, gx + gw, y0 - 30 * ui + gw, uv.first, uv.second, glm::vec4(1, 1, 1, 0.92f));
        } else {
            const glm::vec2 gun[] = { {0.00f,0.17f},{0.10f,0.20f},{0.14f,0.24f},{0.52f,0.24f},{0.56f,0.28f},{0.70f,0.28f},
                {0.72f,0.22f},{1.00f,0.22f},{1.00f,0.18f},{0.72f,0.17f},{0.66f,0.12f},{0.46f,0.12f},{0.44f,0.02f},
                {0.38f,0.02f},{0.36f,0.12f},{0.26f,0.12f},{0.22f,0.04f},{0.16f,0.04f},{0.17f,0.12f},{0.08f,0.10f},{0.00f,0.03f} };
            const int gn = sizeof(gun) / sizeof(gun[0]);
            for (int i = 0; i < gn; ++i)
                glowLine(b, glm::vec2(gx, y0 + 6 * ui) + gun[i] * gw, glm::vec2(gx, y0 + 6 * ui) + gun[(i + 1) % gn] * gw, 1.3f * ui, glm::vec4(1, 1, 1, 0.9f));
        }
        // 탄약: 능력이 "AMMO 7/40" 를 쓰면 그 숫자, 아니면 무한
        std::string big = reloading ? "--" : ammo.empty() ? std::string(1, INF_CH) : ammo.substr(0, ammo.find('/'));
        std::string small = !reloading && ammo.find('/') != std::string::npos ? ammo.substr(ammo.find('/')) : "";
        float as = 4.2f * ui, sw2 = textWidthF(0, small, 1.6f * ui), bw2 = textWidthF(1, big, as);
        float ax = gx - 14 * ui - sw2 - bw2;
        drawTextF(b, 1, ax, y0 + 4 * ui, as, big, glm::vec4(1, 1, 1, 0.97f));
        if (!small.empty()) drawTextF(b, 0, ax + bw2 + 2 * ui, y0 + 4 * ui, 1.6f * ui, small, glm::vec4(1, 1, 1, 0.6f));
        if (reloading) drawTextF(b, 0, ax, y0 - 12 * ui, 1.2f * ui, "RELOADING", cyanA(0.9f));
        for (int i = 0; i < 4; ++i) b.rect(ax + i * 8 * ui, y0 - 4 * ui, 5 * ui, 1.5f * ui, cyanA(0.7f));

        auto drawSlot = [&](int k, float ix, float y0) {
            const Slot& s = sl[k];
            glm::vec2 c(ix + S * 0.5f, y0 + S * 0.5f);
            float pulse = s.active ? 0.6f + 0.4f * sinf(globalTime * 7.0f) : 1.0f;
            glm::vec4 lc = !s.on ? grey : s.active ? glm::vec4(1, 1, 1, pulse) : glm::vec4(s.col.r, s.col.g, s.col.b, 0.9f);
            roundBox(b, ix - 2 * ui, y0 - 2 * ui, S + 4 * ui, S + 4 * ui, 9 * ui, 4.5f * ui, glm::vec4(0), glm::vec4(lc.r, lc.g, lc.b, s.active ? 0.3f : 0.1f));
            roundBox(b, ix, y0, S, S, 7 * ui, 1.3f * ui, panel, lc);
            if (s.on && s.fill >= 0.0f)
                b.rect(ix + 3 * ui, y0 + 3 * ui, S - 6 * ui, (S - 6 * ui) * s.fill, glm::vec4(s.col.r, s.col.g, s.col.b, 0.22f));
            float in = 5 * ui;
            glm::vec4 icol = !s.on ? glm::vec4(1, 1, 1, 0.18f) : s.cd > 0.0f ? glm::vec4(0.8f, 0.85f, 0.9f, 0.55f)
                           : glm::vec4(glm::mix(glm::vec3(1), glm::vec3(s.col), 0.35f), 0.97f);
            if (!s.icon.empty() && icons.count(s.icon)) {
                auto& uv = icons[s.icon];
                b.quadUV(ix + in, y0 + in, ix + S - in, y0 + S - in, uv.first, uv.second, icol);
            } else {
                float ks = std::min(2.0f * ui, (S - 14 * ui) / textWidthF(1, s.key, 1.0f));
                drawTextF(b, 1, c.x - textWidthF(1, s.key, ks) * 0.5f, c.y - 3.5f * ks, ks, s.key, icol);
            }
            if (s.cd > 0.0f) {
                // 남은 몫만큼 어둡게 (위에서 시계방향으로 걷힌다) + 경계 바늘
                float a0 = 2 * PI * (1.0f - s.cd), half = S * 0.5f - 2 * ui;
                int n = std::max(2, (int)(64 * s.cd));
                auto onBox = [&](float a) { glm::vec2 d(sinf(a), cosf(a)); return c + d * (half / std::max(fabsf(d.x), fabsf(d.y))); };
                for (int i = 0; i < n; ++i)
                    b.tri(c, onBox(a0 + (2 * PI - a0) * i / n), onBox(a0 + (2 * PI - a0) * (i + 1) / n), glm::vec4(0, 0, 0, 0.6f));
                glowLine(b, c, onBox(a0), 1.4f * ui, cyanA(0.95f));
                if (s.secs > 0) {
                    std::string t = std::to_string(s.secs);
                    float ts = 2.3f * ui;
                    drawTextF(b, 1, c.x - textWidthF(1, t, ts) * 0.5f, c.y - 3.5f * ts, ts, t, glm::vec4(1, 1, 1, 1));
                }
            }
            if (tr[k].flash > 0.0f) {   // 다 돌면 번쩍
                float g = (1.0f - tr[k].flash) * 8 * ui;
                roundBox(b, ix - g, y0 - g, S + 2 * g, S + 2 * g, 7 * ui + g, 2.0f * ui, glm::vec4(0), glm::vec4(1, 1, 1, tr[k].flash));
            }
            if (!s.note.empty()) drawTextF(b, 1, ix + S - textWidthF(1, s.note, 1.3f * ui) - 3 * ui, y0 + 4 * ui, 1.3f * ui, s.note, lc);
            float ls = 1.15f * ui;
            drawTextF(b, 0, c.x - textWidthF(0, s.key, ls) * 0.5f, y0 - 14 * ui, ls, s.key, s.on ? glm::vec4(1, 1, 1, 0.7f) : grey);
        };
        float ix = ax - 18 * ui - K_R * S - (K_R - 1) * gap;
        for (int k = 0; k < K_R; ++k, ix += S + gap) drawSlot(k, ix, y0);
        if (ab) {   // 능력 이름은 무기 위 (Z 로 해제)
            std::string an = ab->name;
            float ns = 1.6f * ui, zw = textWidthF(0, "  [Z]", 1.3f * ui);
            drawTextF(b, 1, right - zw - textWidthF(1, an, ns), y0 + S + 10 * ui, ns, an, glm::vec4(0.55f, 0.75f, 1.0f, 0.97f));
            drawTextF(b, 0, right - zw, y0 + S + 10 * ui, 1.3f * ui, "  [Z]", glm::vec4(1, 1, 1, 0.5f));
        }
        visorTilt(b, from, (float)w, h * 0.5f, tiltK);
        // R (소모품) 칸은 왼쪽 아래 체력 위
        size_t fromR = b.tris.size();
        drawSlot(K_R, 30 * ui, 86 * ui);
        visorTilt(b, fromR, 0.0f, h * 0.5f, tiltK);
    }

    // 이 방에 놓인 이상 현상 위치 표시: 마름모 + 이름 + 거리. 화면 밖이면 가장자리에 붙이고 그쪽을 가리킨다
    if (encounterPlaced && currentCell == encounterCell && !player.dead && !nearEncounter()) {   // 가까우면 [F] 안내가 대신한다
        glm::vec3 wp = encounterPos + glm::vec3(0, 1.6f, 0);
        glm::vec4 clip = sceneVP * glm::vec4(wp, 1.0f);
        glm::vec2 ndc = glm::vec2(clip) / std::max(fabsf(clip.w), 1e-4f);
        bool behind = clip.w < 0.0f;
        if (behind) ndc = -ndc;
        glm::vec2 mx(0.9f, 0.82f);
        bool off = behind || fabsf(ndc.x) > mx.x || fabsf(ndc.y) > mx.y;
        if (off) {   // 같은 방향으로 가장자리까지 민다
            if (glm::length(ndc) < 1e-3f) ndc = glm::vec2(0, -1);
            ndc *= std::min(mx.x / std::max(fabsf(ndc.x), 1e-4f), mx.y / std::max(fabsf(ndc.y), 1e-4f));
        }
        glm::vec2 m((ndc.x * 0.5f + 0.5f) * w, (ndc.y * 0.5f + 0.5f) * h);
        glm::vec4 mc(1.0f, 0.42f, 0.95f, 0.75f + 0.25f * sinf(globalTime * 4.0f));
        float d = 9 * ui;
        glm::vec2 q[4] = { m + glm::vec2(0, d), m + glm::vec2(d, 0), m + glm::vec2(0, -d), m + glm::vec2(-d, 0) };
        for (int i = 0; i < 4; ++i) glowLine(b, q[i], q[(i + 1) % 4], 1.6f * ui, mc);
        disk(b, m, 2 * ui, mc, 8);
        if (off) {   // 화면 밖: 마름모 바깥에 방향 삼각형
            glm::vec2 dir = glm::normalize(m - glm::vec2(cx, cy)), nrm(-dir.y, dir.x);
            glm::vec2 tip = m + dir * (d + 9 * ui), base = m + dir * (d + 3 * ui);
            b.tri(tip, base + nrm * 4.0f * ui, base - nrm * 4.0f * ui, mc);
        }
        int dist = (int)lroundf(glm::length(encounterPos - player.pos));
        const std::string name = "ANOMALY", ds = std::to_string(dist) + " M";
        drawTextF(b, 1, m.x - textWidthF(1, name, 1.5f * ui) * 0.5f, m.y + d + 7 * ui, 1.5f * ui, name, glm::vec4(1, 1, 1, 0.95f));
        hudLine(b, m + glm::vec2(0, d), m + glm::vec2(0, d + 5 * ui), 1.2f * ui, glm::vec4(1, 1, 1, 0.8f));
        drawTextF(b, 0, m.x - textWidthF(0, ds, 1.3f * ui) * 0.5f, m.y - d - 15 * ui, 1.3f * ui, ds, glm::vec4(1, 1, 1, 0.8f));
    }

    // 위 가운데 목표: 체크 칸 + 웨이브/방 상태 + 처치 수
    {
        std::string ws = currentCell == HUB_CELL ? "HUB"
                       : (roomCleared[currentCell] ? "ROOM " + std::to_string(currentCell) + " CLEAR"
                                                   : "WAVE " + std::to_string(wave) + "/" + std::to_string(ROOM_WAVES));
        std::string ks = "KILLS " + std::to_string(kills);
        float s = 2.1f * ui, tw = textWidthF(1, ws, s), kw = textWidthF(0, ks, 1.5f * ui);
        float x = cx - (24 * ui + tw + 14 * ui + kw) * 0.5f, y = h - 42 * ui, bs = 13 * ui;
        roundBox(b, x, y, bs, bs, 2 * ui, 1.5f * ui, glm::vec4(0, 0, 0, 0.3f), white);
        if (currentCell != HUB_CELL && roomCleared[currentCell]) {
            hudLine(b, glm::vec2(x + 2.5f * ui, y + 6.5f * ui), glm::vec2(x + 5.5f * ui, y + 3 * ui), 2 * ui, cyan);
            hudLine(b, glm::vec2(x + 5.5f * ui, y + 3 * ui), glm::vec2(x + 11 * ui, y + 11 * ui), 2 * ui, cyan);
        }
        drawTextF(b, 1, x + 24 * ui, y, s, ws, white);
        drawTextF(b, 0, x + 24 * ui + tw + 14 * ui, y + 1 * ui, 1.5f * ui, ks, glm::vec4(1, 1, 1, 0.55f));
        // 아래 가는 선: 가운데가 진하고 양끝이 사라진다
        float lx0 = cx - 170 * ui, lx1 = cx + 170 * ui, ly = y - 9 * ui;
        b.vert(lx0, ly, cyanA(0)); b.vert(cx, ly, cyanA(0.5f)); b.vert(cx, ly + 1.2f * ui, cyanA(0.5f));
        b.vert(lx0, ly, cyanA(0)); b.vert(cx, ly + 1.2f * ui, cyanA(0.5f)); b.vert(lx0, ly + 1.2f * ui, cyanA(0));
        b.vert(cx, ly, cyanA(0.5f)); b.vert(lx1, ly, cyanA(0)); b.vert(lx1, ly + 1.2f * ui, cyanA(0));
        b.vert(cx, ly, cyanA(0.5f)); b.vert(lx1, ly + 1.2f * ui, cyanA(0)); b.vert(cx, ly + 1.2f * ui, cyanA(0.5f));
    }
    float underRadar = h - 26 * ui - 2 * radarR - 24 * ui;
    drawText(b, 26 * ui, underRadar - 18 * ui, 1.3f * ui, std::to_string((int)fps) + " FPS" + (godMode ? "   GOD" : ""), glm::vec4(1, 1, 1, 0.5f));

    if (bannerT > 0.0f && !player.dead && !rotAnimActive)
        drawTextCentered(b, cx, h * 0.68f, 3.4f * ui, bannerText, glm::vec4(0.6f, 1.0f, 1.0f, std::min(1.0f, bannerT)));
    else if (waveBannerT > 0.0f && !player.dead && !rotAnimActive)
        drawTextCentered(b, cx, h * 0.68f, 6.0f * ui, "WAVE " + std::to_string(wave), glm::vec4(1, 1, 1, std::min(1.0f, waveBannerT)));
    if (grap.onTrain)
        drawTextCentered(b, cx, h * 0.36f, 1.8f * ui, "HOLD RMB - RIDING TO THE NEXT ROOM", glm::vec4(1.0f, 0.85f, 0.2f, 1.0f));
    if (helpT > 0.0f && ab) {
        // 능력 도움말: '\n' 으로 나뉜 줄마다
        glm::vec4 hc(1, 1, 1, std::min(1.0f, helpT) * 0.85f);
        std::string help = ab->help;
        for (int ln = 0; !help.empty(); ++ln) {
            size_t nl = help.find('\n');
            drawTextCentered(b, cx, h * 0.26f - 20 * ui * ln, 1.7f * ui, help.substr(0, nl), hc);
            help = nl == std::string::npos ? "" : help.substr(nl + 1);
        }
    } else if (helpT > 0.0f) {
        glm::vec4 hc(1, 1, 1, std::min(1.0f, helpT) * 0.85f);
        drawTextCentered(b, cx, h * 0.26f, 1.7f * ui, "WASD MOVE   SPACE JUMP   CTRL SPRINT   HOLD RMB WEB SWING", hc);
        drawTextCentered(b, cx, h * 0.26f - 20 * ui, 1.7f * ui, "LMB SHOOT   HOLD SHIFT BULLET TIME   R ITEM   SHIFT+R RESTART", hc);
    }
    if (player.dead) {
        drawTextCentered(b, cx, h * 0.55f, 6.0f * ui, "YOU WERE HIT", glm::vec4(1, 0.25f, 0.2f, 1));
        drawTextCentered(b, cx, h * 0.47f, 2.2f * ui, "PRESS R TO RESPAWN IN THIS ROOM", white);
    }
    drawText(b, 26 * ui, underRadar, 1.3f * ui, "TAB CUBE", glm::vec4(1, 1, 1, 0.6f));
    if (rotAnimActive) drawTextCentered(b, cx, h * 0.68f, 3.0f * ui, "WORLD ROTATING", glm::vec4(1.0f, 0.85f, 0.2f, 1.0f));
    // 이상 현상 알림 (아이템 이름은 숨긴다)
    if (encounterCell >= 0) {
        const int highlighted = encounterBannerT > 0.0f && hasEncounterInRoom(encounterNoticeCell)
            ? encounterNoticeCell : encounterCell;
        bool here = currentCell == highlighted;
        std::string es = here ? "SOMETHING STRANGE IS IN THIS ROOM" : "STRANGE PHENOMENON IN ROOM " + std::to_string(highlighted) + "   [TAB]";
        float big = encounterBannerT > 0.0f ? 2.6f : 1.8f;
        drawTextCentered(b, cx, h - 70 * ui, big * ui, es, glm::vec4(1.0f, 0.35f, 0.95f, 0.75f + 0.25f * sinf(globalTime * 5.0f)));
    }
    if (nearEncounter())
        drawTextCentered(b, cx, h * 0.38f, 2.4f * ui, "[F] INVESTIGATE", glm::vec4(1.0f, 0.4f, 0.95f, 1.0f));
    drawBossEnding(b, w, h);
    if (wheelOpen) drawWheel(b, w, h);
    if (settingsOpen) drawSettings(b, w, h);

    hudHolo = true;
    flushHUD(b, w, h);
}

void renderCubeHUD(int w, int h) {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float ui = h / 720.0f;
    Batch2D b;
    glm::vec4 white(1, 1, 1, 0.92f), dim(1, 1, 1, 0.65f), yellow(1.0f, 0.85f, 0.2f, 1.0f), cyan(0.3f, 0.95f, 1.0f, 1.0f);

    // 큐브 공간 → 프레임버퍼 픽셀 (y 위 방향)
    auto toFb = [&](glm::vec3 p) {
        glm::vec4 c = cubeVP * cubeModel() * glm::vec4(p, 1.0f);
        return glm::vec2((c.x / c.w * 0.5f + 0.5f) * w, (c.y / c.w * 0.5f + 0.5f) * h);
    };

    drawTextCentered(b, w * 0.5f, h - 44 * ui, 2.6f * ui, "CUBE", white);
    glm::vec2 cur = toFb(glm::vec3(cubies[currentCell].pos));
    drawTextCentered(b, cur.x, cur.y - 3 * ui, 1.3f * ui, "YOU", cyan);
    for (int cell = 0; cell < 27; ++cell) {
        if (!hasEncounterInRoom(cell)) continue;
        glm::vec2 ep = toFb(glm::vec3(cubies[cell].pos));
        drawTextCentered(b, ep.x, ep.y + 10 * ui, 1.3f * ui, "STRANGE", glm::vec4(1.0f, 0.35f, 0.95f, 1.0f));
    }
    glm::vec2 g = toFb(glm::vec3(0, -2.7f, 0));
    drawTextCentered(b, g.x, g.y - 6 * ui, 1.3f * ui, "GRAVITY", white);

    if (assembling) {       // 조립 연출 중엔 조작 안내 대신
        drawTextCentered(b, w * 0.5f, 60 * ui, 2.6f * ui, hubBeacon ? "THE HUB AWAITS" : "THE CUBE ASSEMBLES", glm::vec4(1.0f, 0.8f, 0.35f, 1.0f));
        flushHUD(b, w, h);
        return;
    }
    drawTextCentered(b, w * 0.5f, 84 * ui, 1.6f * ui, "DRAG OUTSIDE THE CUBE - ROTATE WHOLE CUBE", dim);
    drawTextCentered(b, w * 0.5f, 62 * ui, 1.6f * ui, "DRAG ON A CELL - TURN THAT SLICE (YELLOW)", yellow);
    drawTextCentered(b, w * 0.5f, 40 * ui, 1.6f * ui, "DOUBLE CLICK OR ENTER - GO TO THAT CELL", dim);
    drawTextCentered(b, w * 0.5f, 18 * ui, 1.6f * ui, "R - RESET CUBE      TAB - BACK AND APPLY ROTATION", dim);

    if (cubies[currentCell].orient != worldOrient)
        drawText(b, 20 * ui, h - 48 * ui, 1.6f * ui, "YOUR WORLD WILL ROTATE", yellow);

    flushHUD(b, w, h);
}

void flushHUD(Batch2D& b, int w, int h) {
    ensureAtlas();
    // 픽셀 좌표 → NDC (3x3 동차좌표, 행 우선)
    float m[9] = { 2.0f / w, 0, -1, 0, 2.0f / h, -1, 0, 0, 1 };
    glUseProgram(hudProg);
    glUniformMatrix3fv(U(hudProg, "xform"), 1, GL_TRUE, m);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTex);
    glUniform1i(U(hudProg, "atlas"), 0);
    glUniform1f(U(hudProg, "holo"), hudHolo ? 1.0f : 0.0f);
    glUniform1f(U(hudProg, "time"), (float)glfwGetTime());
    glUniform1f(U(hudProg, "uiScale"), h / 720.0f);
    hudHolo = false;
    glBindVertexArray(hudVao);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo);
    // 꼭짓점 형식은 Batch2D 가 정한다 (위치, 색, uv)
    const GLsizei st = Batch2D::STRIDE * sizeof(float);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, st, (void*)0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, st, (void*)(2 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glBufferData(GL_ARRAY_BUFFER, b.tris.size() * sizeof(float), b.tris.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(b.tris.size() / Batch2D::STRIDE));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

// ===================================================================
// 타이틀 화면: 시작하면 뜬다. 뒤로 허브 장면이 천천히 돌고, PLAY / SETTINGS / QUIT
// ===================================================================
bool titleOpen = true;
static int titleSel = 0;
static const char* TITLE_ITEMS[] = { "PLAY", "SETTINGS", "QUIT" };
static const int TITLE_N = 3;

static float titleItemY(int i, int h) { return h * 0.40f - i * 54.0f * (h / 720.0f); }

static void titleDo(int i) {
    if (i == 0) {
        titleOpen = false;
        glfwSetInputMode(gWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    } else if (i == 1) settingsOpen = true;
    else glfwSetWindowShouldClose(gWindow, true);
}

void titleKey(int key) {
    if (key == GLFW_KEY_UP || key == GLFW_KEY_W) titleSel = (titleSel + TITLE_N - 1) % TITLE_N;
    else if (key == GLFW_KEY_DOWN || key == GLFW_KEY_S) titleSel = (titleSel + 1) % TITLE_N;
    else if (key == GLFW_KEY_ENTER || key == GLFW_KEY_SPACE) titleDo(titleSel);
}

// 창 좌표(위가 0) → 고른 줄, 없으면 -1
static int titleHit(double mx, double my) {
    int ww, wh, fw, fh;
    glfwGetWindowSize(gWindow, &ww, &wh);
    glfwGetFramebufferSize(gWindow, &fw, &fh);
    if (ww <= 0 || wh <= 0) return -1;
    float x = (float)mx * fw / ww, y = fh - (float)my * fh / wh, ui = fh / 720.0f;
    for (int i = 0; i < TITLE_N; ++i) {
        float iy = titleItemY(i, fh);
        if (x > 70 * ui && x < 420 * ui && y > iy - 14 * ui && y < iy + 34 * ui) return i;
    }
    return -1;
}

void titleMouse(double mx, double my, bool click) {
    int i = titleHit(mx, my);
    if (i < 0) return;
    titleSel = i;
    if (click) titleDo(i);
}

void drawTitle(Batch2D& b, int w, int h) {
    float ui = h / 720.0f, t = (float)glfwGetTime();
    glm::vec4 cyan(0.45f, 0.92f, 1.0f, 1.0f);
    // 왼쪽을 어둡게 (글자가 장면 위에서 읽히게)
    const int bands = 24;
    for (int k = 0; k < bands; ++k) {
        float x0 = w * 0.62f * k / bands, x1 = w * 0.62f * (k + 1) / bands;
        b.rect(x0, 0, x1 - x0 + 1, (float)h, glm::vec4(0.0f, 0.02f, 0.05f, 0.78f * (1.0f - (float)k / bands)));
    }
    b.rect(0, 0, (float)w, (float)h, glm::vec4(0, 0, 0, 0.18f));

    // 돌아가는 3x3 큐브 선 (게임 이름 옆)
    glm::vec2 cc(w * 0.73f, h * 0.55f);
    float cs = 95.0f * ui;
    glm::mat3 R = glm::mat3(glm::rotate(glm::mat4(1), 0.45f, glm::vec3(1, 0, 0))) * glm::mat3(glm::rotate(glm::mat4(1), t * 0.35f, glm::vec3(0, 1, 0)));
    auto P = [&](glm::vec3 p) { glm::vec3 q = R * p; float f = 7.0f / (7.0f - q.z); return cc + glm::vec2(q.x, q.y) * cs * f; };
    for (int a = 0; a < 3; ++a)
        for (int i = 0; i <= 3; ++i)
            for (int j = 0; j <= 3; ++j) {
                if ((i != 0 && i != 3) && (j != 0 && j != 3)) continue;   // 겉면 격자만
                glm::vec3 p0(0), p1(0);
                float u = -1.0f + i * 2.0f / 3.0f, v = -1.0f + j * 2.0f / 3.0f;
                p0[a] = -1.0f; p1[a] = 1.0f;
                p0[(a + 1) % 3] = p1[(a + 1) % 3] = u;
                p0[(a + 2) % 3] = p1[(a + 2) % 3] = v;
                bool edge = (i == 0 || i == 3) && (j == 0 || j == 3);
                glowLine(b, P(p0), P(p1), (edge ? 2.2f : 1.0f) * ui, glm::vec4(cyan.r, cyan.g, cyan.b, edge ? 0.9f : 0.4f));
            }
    ring(b, cc, cs * 2.0f, 1.0f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.18f), 96);

    // 게임 이름
    float tx = 80 * ui, ty = h * 0.60f, ts = 16.0f * ui;
    drawText(b, tx + 3 * ui, ty - 3 * ui, ts, "CUBE", glm::vec4(0.1f, 0.5f, 1.0f, 0.35f));
    drawText(b, tx, ty, ts, "CUBE", glm::vec4(0.85f, 0.98f, 1.0f, 1.0f));
    hudLine(b, { tx, ty - 22 * ui }, { tx + textWidth("CUBE", ts), ty - 22 * ui }, 2.0f * ui, cyan);
    drawText(b, tx, ty - 46 * ui, 1.8f * ui, "ROTATE THE WORLD. CLEAR EVERY ROOM.", glm::vec4(1, 1, 1, 0.7f));

    // 메뉴
    for (int i = 0; i < TITLE_N; ++i) {
        bool on = i == titleSel;
        float y = titleItemY(i, h), x = tx + (on ? 18 * ui : 0);
        if (on) {
            float pulse = 0.75f + 0.25f * sinf(t * 5.0f);
            b.rect(tx - 10 * ui, y - 12 * ui, 330 * ui, 44 * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.14f));
            b.rect(tx - 10 * ui, y - 12 * ui, 4 * ui, 44 * ui, glm::vec4(cyan.r, cyan.g, cyan.b, pulse));
            drawText(b, tx + 2 * ui, y, 3.2f * ui, ">", glm::vec4(1.0f, 0.85f, 0.3f, pulse));
        }
        drawText(b, x + 18 * ui, y, 3.2f * ui, TITLE_ITEMS[i], on ? glm::vec4(1.0f, 0.85f, 0.3f, 1.0f) : glm::vec4(1, 1, 1, 0.75f));
    }
    drawText(b, tx, 30 * ui, 1.3f * ui, "UP/DOWN OR MOUSE SELECT   ENTER OR CLICK", glm::vec4(1, 1, 1, 0.5f));
    drawText(b, w - 30 * ui - textWidth("2026 COMPUTER GRAPHICS", 1.3f * ui), 30 * ui, 1.3f * ui, "2026 COMPUTER GRAPHICS", glm::vec4(1, 1, 1, 0.5f));
}

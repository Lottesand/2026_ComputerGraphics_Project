// HUD: 2D 동차좌표 변환과 선 글꼴
#include "cube.h"

// 가는 각진 산세리프 선 글꼴. 칸은 가로 0~8, 세로 0~12 (아래가 0). 점 하나 = 두 글자 (0~9, a=10, b=11, c=12), 공백 = 선 끊기
// 크기는 예전 5x7 비트맵과 같게 맞춰서 (글자 폭 6s, 높이 7s) 능력·설정 화면의 배치가 그대로다
static const char* strokeGlyph(char ch) {
    switch (ch >= 'a' && ch <= 'z' ? (char)(ch - 'a' + 'A') : ch) {
    case '0': return "2c6c8a826020020a2c 6923";
    case '1': return "2a5c50";
    case '2': return "0a2c6c8a88020080";
    case '3': return "0c8c47678582602002";
    case '4': return "606c0484";
    case '5': return "8c0c076785826000";
    case '6': return "7c2c0a02206082856707";
    case '7': return "0c8c8a30";
    case '8': return "26080a2c6c8a88662604022060828466";
    case '9': return "1060828a6c2c0a072585";
    case 'A': return "00093c5c8980 0585";
    case 'B': return "000c6c8a886606 6684826000";
    case 'C': return "8a6c2c0a02206082";
    case 'D': return "000c5c89835000";
    case 'E': return "8c0c0080 0666";
    case 'F': return "8c0c00 0666";
    case 'G': return "8a6c2c0a022060828646";
    case 'H': return "000c 808c 0686";
    case 'I': return "2c6c 4c40 2060";
    case 'J': return "8c8260200204";
    case 'K': return "000c 8c04 3780";
    case 'L': return "0c0080";
    case 'M': return "000c468c80";
    case 'N': return "000c808c";
    case 'O': return "2c6c8a826020020a2c";
    case 'P': return "000c6c8a876505";
    case 'Q': return "2c6c8a826020020a2c 5380";
    case 'R': return "000c6c8a876505 4580";
    case 'S': return "8a6c2c0a0826668482602002";
    case 'T': return "0c8c 4c40";
    case 'U': return "0c022060828c";
    case 'V': return "0c408c";
    case 'W': return "0c2047608c";
    case 'X': return "0c80 008c";
    case 'Y': return "0c468c 4640";
    case 'Z': return "0c8c0080";
    case ':': return "4142 4849";
    case '/': return "107c";
    case '-': return "1676";
    case '.': return "4041";
    case '(': return "5c393350";
    case ')': return "3c595330";
    case '[': return "6c3c3060";
    case ']': return "2c5c5020";
    case '+': return "1676 4329";
    case '%': return "008c 090b2b2909 6163838161";
    case '<': return "7a1672";
    case '>': return "1a7612";
    case '!': return "4c44 4041";
    default: return nullptr;
    }
}

static int strokeDigit(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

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

float textWidth(const std::string& s, float scale) {
    return s.empty() ? 0.0f : (s.size() * 6.0f - 1.0f) * scale;
}

void drawText(Batch2D& b, float x, float y, float s, const std::string& str, const glm::vec4& col) {
    float t = std::max(1.1f, 0.5f * s), u = s * 5.0f / 8.0f * 0.92f, v = s * 7.0f / 12.0f;   // 선 두께, 칸 한 단위 (가로는 살짝 좁게)
    for (int pass = 0; pass < 2; ++pass) {
        // 밝은 배경에서도 읽히게 옅은 그림자 먼저
        glm::vec4 c = pass == 0 ? glm::vec4(0, 0, 0, col.a * 0.45f) : col;
        float off = pass == 0 ? std::max(1.0f, 0.4f * s) : 0.0f;
        float cx = x + s * 0.2f;
        for (char ch : str) {
            if (const char* g = strokeGlyph(ch)) {
                glm::vec2 prev; bool has = false;
                for (const char* q = g; *q; ) {
                    if (*q == ' ') { has = false; ++q; continue; }
                    glm::vec2 p(cx + strokeDigit(q[0]) * u + off, y + strokeDigit(q[1]) * v - off);
                    if (has) hudLine(b, prev, p, t, c);
                    prev = p; has = true; q += 2;
                }
            }
            cx += 6.0f * s;
        }
    }
}

void drawTextCentered(Batch2D& b, float cx, float y, float s, const std::string& str, const glm::vec4& col) {
    drawText(b, cx - textWidth(str, s) * 0.5f, y, s, str, col);
}

// 헬멧 바이저 느낌: from 이후에 그린 점들을 화면 가장자리 세로줄 edgeX 를 축으로 안쪽으로 눕힌 판에 투영한다.
// 가운데로 갈수록 멀어져서 작아지고 화면 가운데 높이(midY) 쪽으로 모인다
static void visorTilt(Batch2D& b, size_t from, float edgeX, float midY, float k) {
    for (size_t i = from; i + 1 < b.tris.size(); i += 6) {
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

    const AbilityDef* ab = curAbility();
    if (ab && ab->drawHud) {
        size_t from = b.tris.size();
        ab->drawHud(b, w, h);
        // 능력들이 오른쪽 아래에 쌓는 쿨다운 글자를 스킬 묶음 위로 올린다 (능력 파일은 그대로)
        for (size_t i = from; i + 17 < b.tris.size(); i += 18) {
            bool corner = true;
            for (int v = 0; v < 3; ++v)
                if (b.tris[i + v * 6] < w * 0.55f || b.tris[i + v * 6 + 1] > h * 0.42f) corner = false;
            if (corner)
                for (int v = 0; v < 3; ++v) b.tris[i + v * 6 + 1] += 96 * ui;
        }
    }
    const glm::vec4 dimLine(1, 1, 1, 0.28f), panel(0.02f, 0.06f, 0.09f, 0.45f);
    const float tiltK = 0.85f / w;

    // 왼쪽 위 레이더: 바라보는 쪽이 위. RANGE m 안의 적은 점, 그보다 멀면 테두리에 흐린 점
    float radarR = 62 * ui;
    {
        size_t from = b.tris.size();
        glm::vec2 c(24 * ui + radarR, h - 24 * ui - radarR);
        const float RANGE = 45.0f, half = 0.62f;
        disk(b, c, radarR, panel);
        for (int k = 0; k < 12; ++k) {
            float a0 = -half + 2 * half * k / 12, a1 = -half + 2 * half * (k + 1) / 12;
            b.tri(c, c + radarR * glm::vec2(sinf(a0), cosf(a0)), c + radarR * glm::vec2(sinf(a1), cosf(a1)),
                glm::vec4(0.6f, 0.95f, 0.4f, 0.2f));
        }
        ring(b, c, radarR, 1.5f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.9f));
        ring(b, c, radarR * 0.5f, 1.0f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.22f));
        glm::vec4 me(1.0f, 0.9f, 0.3f, 1.0f);
        b.tri(c + glm::vec2(0, 5 * ui), c + glm::vec2(-4 * ui, -4 * ui), c + glm::vec2(0, -2 * ui), me);
        b.tri(c + glm::vec2(0, 5 * ui), c + glm::vec2(0, -2 * ui), c + glm::vec2(4 * ui, -4 * ui), me);
        glm::vec3 f(sinf(player.yaw), 0, -cosf(player.yaw)), r(cosf(player.yaw), 0, sinf(player.yaw));
        for (const Enemy& e : enemies) {
            if (!e.alive) continue;
            glm::vec3 d = e.pos - player.pos;
            glm::vec2 p(glm::dot(d, r), glm::dot(d, f));
            float L = glm::length(p) / RANGE;
            bool far = L > 1.0f;
            if (far) p /= L;
            disk(b, c + p / RANGE * radarR * 0.92f, (far ? 2.2f : 3.2f) * ui,
                glm::vec4(1.0f, 0.25f, 0.2f, far ? 0.45f : 1.0f), 10);
        }
        visorTilt(b, from, 0.0f, h * 0.5f, tiltK);
    }

    // 왼쪽 아래 체력: 큰 숫자(백분율) + 긴 칸 막대 (칸 하나 = 체력 1, 보너스 체력은 금색으로 이어서)
    {
        size_t from = b.tris.size();
        float x0 = 28 * ui, y0 = 26 * ui, hs = 4.2f * ui;
        float frac = stats.maxHp > 0 ? std::clamp(player.hp / (float)stats.maxHp, 0.0f, 1.0f) : 0.0f;
        glm::vec4 hc = frac > 0.34f ? cyan : glm::vec4(1.0f, 0.35f, 0.25f, 1.0f);
        std::string num = std::to_string((int)lroundf(frac * 100.0f));
        drawText(b, x0, y0, hs, num, glm::vec4(1, 1, 1, 0.95f));
        float bx = x0 + textWidth(num, hs) + 16 * ui, bw = 300 * ui, bh = 9 * ui, by = y0 + 4 * ui;
        int total = std::max(1, stats.maxHp + player.bonusHp);
        float seg = bw / total;
        for (int i = 0; i < total; ++i) {
            glm::vec4 col = i >= stats.maxHp ? glm::vec4(1.0f, 0.87f, 0.19f, 1.0f)
                          : (i < player.hp ? hc : glm::vec4(1, 1, 1, 0.12f));
            b.rect(bx + i * seg, by, seg - 2 * ui, bh, col);
        }
        b.rect(bx, by + bh + 5 * ui, bw * 0.12f, 1.2f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.6f));
        b.rect(bx, by - 6 * ui, bw * 0.55f, 1.2f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.45f));
        b.rect(bx + bw * 0.6f, by - 6 * ui, bw * 0.15f, 1.2f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.3f));
        drawText(b, bx + bw + 8 * ui, by, 1.3f * ui, "HP", glm::vec4(cyan.r, cyan.g, cyan.b, 0.8f));
        visorTilt(b, from, 0.0f, h * 0.5f, tiltK);
    }

    // 오른쪽 아래 스킬 묶음: 둥근 칸 (Q, E, SHIFT, R) + 탄약 + 무기 윤곽
    {
        size_t from = b.tris.size();
        float S = 40 * ui, gap = 9 * ui, y0 = 22 * ui, right = w - 24 * ui;
        // 무기 윤곽 (소총 옆모습, 가로 0~1 세로 0~0.3)
        float gw = 104 * ui, gx = right - gw, gy = y0 + 6 * ui;
        const glm::vec2 gun[] = { {0.00f,0.17f},{0.10f,0.20f},{0.14f,0.24f},{0.52f,0.24f},{0.56f,0.28f},{0.70f,0.28f},
            {0.72f,0.22f},{1.00f,0.22f},{1.00f,0.18f},{0.72f,0.17f},{0.66f,0.12f},{0.46f,0.12f},{0.44f,0.02f},
            {0.38f,0.02f},{0.36f,0.12f},{0.26f,0.12f},{0.22f,0.04f},{0.16f,0.04f},{0.17f,0.12f},{0.08f,0.10f},
            {0.00f,0.03f} };
        const int gn = sizeof(gun) / sizeof(gun[0]);
        for (int i = 0; i < gn; ++i)
            hudLine(b, glm::vec2(gx, gy) + gun[i] * gw, glm::vec2(gx, gy) + gun[(i + 1) % gn] * gw, 1.3f * ui, glm::vec4(1, 1, 1, 0.9f));
        // 탄약: 기본 총은 무한 (∞ 를 고리 두 개로). 능력이 있으면 탄약은 능력이 위 글자 줄에 직접 쓴다
        glm::vec2 inf(gx - 26 * ui, y0 + S * 0.5f);
        if (!ab) {
        ring(b, inf - glm::vec2(7 * ui, 0), 7 * ui, 2.0f * ui, glm::vec4(1, 1, 1, 0.95f), 20);
        ring(b, inf + glm::vec2(7 * ui, 0), 7 * ui, 2.0f * ui, glm::vec4(1, 1, 1, 0.95f), 20);
        for (int i = 0; i < 4; ++i) b.rect(inf.x - 16 * ui + i * 9 * ui, y0 - 2 * ui, 6 * ui, 1.5f * ui, glm::vec4(cyan.r, cyan.g, cyan.b, 0.7f));
        }

        bool hasArrow = arrowCount > 0 || arrow.active;
        bool ownShift = abilityOwns(AK_SHIFT);
        struct Slot { const char* key; bool lit; float fill; std::string note; glm::vec4 col; };
        Slot slots[4] = {
            { "Q", ab && ab->q, 1.0f, "", cyan },
            { "E", ab && ab->e, 1.0f, "", cyan },
            { "SHIFT", true, ownShift ? 1.0f : focusEnergy, "", focusActive ? glm::vec4(1, 1, 1, 1) : cyan },
            { "R", hasArrow, 1.0f, arrow.active ? std::to_string((int)ceilf(arrow.t)) + "S" : (arrowCount > 0 ? "X" + std::to_string(arrowCount) : ""),
              glm::vec4(1.0f, 0.35f, 0.25f, 1.0f) },
        };
        float ix = inf.x - 32 * ui - 4 * S - 3 * gap;
        for (const Slot& sl : slots) {
            glm::vec4 lc = sl.lit ? sl.col : dimLine;
            roundBox(b, ix, y0, S, S, 7 * ui, 1.3f * ui, panel, lc);
            if (sl.lit && sl.fill < 1.0f)
                b.rect(ix + 3 * ui, y0 + 3 * ui, S - 6 * ui, (S - 6 * ui) * sl.fill, glm::vec4(sl.col.r, sl.col.g, sl.col.b, 0.22f));
            float ks = std::min(1.7f * ui, (S - 10 * ui) / textWidth(sl.key, 1.0f));
            drawTextCentered(b, ix + S * 0.5f, y0 + S * 0.5f - 3.5f * ks, ks, sl.key, lc);
            if (!sl.note.empty()) drawTextCentered(b, ix + S * 0.5f, y0 - 14 * ui, 1.2f * ui, sl.note, lc);
            ix += S + gap;
        }
        if (ab) {   // 능력 이름은 무기 윤곽 위 (Z 로 해제)
            std::string an = std::string(ab->name) + "  [Z]";
            drawText(b, right - textWidth(an, 1.4f * ui), y0 + S + 6 * ui, 1.4f * ui, an, glm::vec4(0.45f, 0.65f, 1.0f, 0.95f));
        }
        visorTilt(b, from, (float)w, h * 0.5f, tiltK);
    }

    // 위 가운데 목표: 체크 칸 + 웨이브/방 상태 + 처치 수
    {
        std::string ws = currentCell == HUB_CELL ? "HUB"
                       : (roomCleared[currentCell] ? "ROOM " + std::to_string(currentCell) + " CLEAR"
                                                   : "WAVE " + std::to_string(wave) + "/" + std::to_string(ROOM_WAVES));
        std::string ks = "KILLS " + std::to_string(kills);
        float s = 2.0f * ui, tw = textWidth(ws, s), kw = textWidth(ks, 1.4f * ui);
        float x = cx - (22 * ui + tw + 14 * ui + kw) * 0.5f, y = h - 40 * ui, bs = 12 * ui;
        glm::vec2 p0(x, y), p1(x + bs, y), p2(x + bs, y + bs), p3(x, y + bs);
        float t = 1.5f * ui;
        hudLine(b, p0, p1, t, white); hudLine(b, p1, p2, t, white); hudLine(b, p2, p3, t, white); hudLine(b, p3, p0, t, white);
        if (currentCell != HUB_CELL && roomCleared[currentCell]) {
            hudLine(b, glm::vec2(x + 2 * ui, y + 6 * ui), glm::vec2(x + 5 * ui, y + 2 * ui), 2 * ui, cyan);
            hudLine(b, glm::vec2(x + 5 * ui, y + 2 * ui), glm::vec2(x + 11 * ui, y + 11 * ui), 2 * ui, cyan);
        }
        drawText(b, x + 22 * ui, y, s, ws, white);
        drawText(b, x + 22 * ui + tw + 14 * ui, y + 1 * ui, 1.4f * ui, ks, glm::vec4(1, 1, 1, 0.55f));
    }
    float underRadar = h - 24 * ui - 2 * radarR - 26 * ui;
    drawText(b, 24 * ui, underRadar - 18 * ui, 1.3f * ui, std::to_string((int)fps) + " FPS" + (godMode ? "   GOD" : ""), glm::vec4(1, 1, 1, 0.5f));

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
    drawText(b, 24 * ui, underRadar, 1.3f * ui, "TAB CUBE", glm::vec4(1, 1, 1, 0.6f));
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
    if (wheelOpen) drawWheel(b, w, h);
    if (settingsOpen) drawSettings(b, w, h);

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

    drawTextCentered(b, w * 0.5f, 84 * ui, 1.6f * ui, "DRAG OUTSIDE THE CUBE - ROTATE WHOLE CUBE", dim);
    drawTextCentered(b, w * 0.5f, 62 * ui, 1.6f * ui, "DRAG ON A CELL - TURN THAT SLICE (YELLOW)", yellow);
    drawTextCentered(b, w * 0.5f, 40 * ui, 1.6f * ui, "DOUBLE CLICK OR ENTER - GO TO THAT CELL", dim);
    drawTextCentered(b, w * 0.5f, 18 * ui, 1.6f * ui, "R - RESET CUBE      TAB - BACK AND APPLY ROTATION", dim);

    if (cubies[currentCell].orient != worldOrient)
        drawText(b, 20 * ui, h - 48 * ui, 1.6f * ui, "YOUR WORLD WILL ROTATE", yellow);

    flushHUD(b, w, h);
}

void flushHUD(Batch2D& b, int w, int h) {
    // 픽셀 좌표 → NDC (3x3 동차좌표, 행 우선)
    float m[9] = { 2.0f / w, 0, -1, 0, 2.0f / h, -1, 0, 0, 1 };
    glUseProgram(hudProg);
    glUniformMatrix3fv(U(hudProg, "xform"), 1, GL_TRUE, m);
    glBindVertexArray(hudVao);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo);
    glBufferData(GL_ARRAY_BUFFER, b.tris.size() * sizeof(float), b.tris.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(b.tris.size() / 6));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

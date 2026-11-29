// 능력 8: (아직 비어 있음. 이름과 키별 기능을 정하면 이 파일만 채운다 — ABILITIES.md)
// 좌클 :
// 우클 :
// Q    :
// E    :
// Shift:
#include "../cube.h"

// 이 능력의 상태는 전부 이 파일 안 static 으로 둔다 (다른 파일과 안 겹치게)
static float qCd = 0.0f, eCd = 0.0f;

// 키를 누른 순간. 안 쓰는 키는 def() 에서 nullptr 로 두면 기본 동작(사격, 웹스윙, 불릿타임)이 그대로 남는다
static void keyLmb() {}
static void keyRmb() {}
static void keyQ() { if (qCd > 0.0f) return; qCd = 5.0f; /* Q 기능 */ }
static void keyE() { if (eCd > 0.0f) return; eCd = 5.0f; /* E 기능 */ }
static void keyShift() {}

// 매 프레임. 누르고 있는 동안 계속하는 기능은 abilityHeld(AK_RMB) 처럼 여기서 본다
static void tick(float dt) {
    qCd = std::max(0.0f, qCd - dt);
    eCd = std::max(0.0f, eCd - dt);
}

static void reset() { qCd = eCd = 0.0f; }

static void drawHud(Batch2D& b, int w, int h) {
    float ui = h / 720.0f;
    glm::vec4 c(1, 1, 1, 0.9f);
    std::string es = eCd > 0.0f ? "[E] " + std::to_string((int)ceilf(eCd)) : "[E] READY";
    std::string qs = qCd > 0.0f ? "[Q] " + std::to_string((int)ceilf(qCd)) : "[Q] READY";
    drawText(b, w - textWidth(es, 2.0f * ui) - 24 * ui, 60 * ui, 2.0f * ui, es, c);
    drawText(b, w - textWidth(qs, 2.0f * ui) - 24 * ui, 32 * ui, 2.0f * ui, qs, c);
}

static AbilityDef def() {
    AbilityDef d;
    d.id = 8;
    d.name = "ABILITY 8";
    d.help = "Q ...   E ...\nZ REVERT";
    d.ready = false;            // 다 만들면 true → 랜덤 인카운터에 나온다
    d.lmb = nullptr;            // keyLmb 로 바꾸면 좌클 사격 대신 이 기능
    d.rmb = nullptr;            // keyRmb 로 바꾸면 웹스윙 대신
    d.q = keyQ;
    d.e = keyE;
    d.shift = nullptr;          // keyShift 로 바꾸면 불릿타임 대신 (또는 d.sprintSlide = true)
    d.update = tick;
    d.equip = reset;
    d.reset = reset;
    d.drawHud = drawHud;
    return d;
}
REGISTER_ABILITY(def());

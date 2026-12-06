// 소리: XAudio2 (Windows 기본, 외부 라이브러리 없음). 파일은 assets/sounds/<그룹>/<이름>.wav (PCM 16bit, 모노 권장)
// 이름 "tracer/fire" → assets/sounds/tracer/fire.wav. 그 파일이 없고 fire1.wav, fire2.wav ... 가 있으면 그중 하나를 무작위로 고른다.
// 처음 쓸 때 파일을 읽어 메모리에 둔다. 재생은 XAudio2 스레드가 하므로 게임 루프를 멈추지 않는다.
// 원본 소리 변환: tools/sound_convert.py. 사용법은 ABILITIES.md "소리" 절.
#include "cube.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef APIENTRY             // GLFW 가 먼저 정의한 것과 같은 값 (C4005 경고만 없앤다)
#include <windows.h>
#include <xaudio2.h>
#include <mutex>
#include <unordered_map>
#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "ole32.lib")

namespace {

const int MAX_VOICES = 64;          // 동시에 나는 소리 수
const float MAX_PITCH = 4.0f;       // pitch 인자 상한
const float REF_DIST = 6.0f;        // 3D 소리: 이 거리까지는 볼륨 그대로
const float MAX_DIST_DEFAULT = 140.0f;  // 3D 소리: 이 거리에서 0 (방 한 변 180m)
const float PAN_AMOUNT = 0.8f;      // 1 이면 옆 소리가 한쪽 귀에서만 난다

struct Clip {
    WAVEFORMATEX fmt{};
    std::vector<BYTE> data;
    bool ok = false;
};

struct Voice {
    IXAudio2SourceVoice* v = nullptr;
    WORD channels = 0;
    DWORD rate = 0;
    int id = 0;             // loopSound 가 준 번호 (0 = 한 번 재생)
    bool spatial = false;
    glm::vec3 pos{ 0.0f };
    float volume = 1.0f, maxDist = MAX_DIST_DEFAULT;
    double startT = 0.0;
    const Clip* clip = nullptr;
};

IXAudio2* engine = nullptr;
IXAudio2MasteringVoice* master = nullptr;
UINT32 masterChannels = 2;
bool comInit = false;
std::recursive_mutex mtx;
std::unordered_map<std::string, Clip> clips;
std::unordered_map<std::string, std::vector<std::string>> variants;   // "steve/hit" → { "steve/hit1", ... }
Voice voices[MAX_VOICES];
int nextLoopId = 1;
double clockT = 0.0;
std::mt19937 rng{ 1234567u };

glm::vec3 lisPos{ 0.0f };
glm::mat4 lisVP{ 0.0f };
bool lisManual = false;      // --soundtest: 게임 카메라 대신 직접 준 듣는 위치

bool fileExists(const std::string& p) { std::ifstream f(p, std::ios::binary); return f.good(); }
std::string pathOf(const std::string& name) { return "assets/sounds/" + name + ".wav"; }

// RIFF WAVE (PCM 8/16bit) 읽기
bool readWav(const std::string& path, Clip& c) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) return false;
    size_t p = 12;
    bool haveFmt = false;
    while (p + 8 <= b.size()) {
        uint32_t sz;
        memcpy(&sz, b.data() + p + 4, 4);
        const char* id = b.data() + p;
        size_t body = p + 8;
        if (body + sz > b.size()) sz = (uint32_t)(b.size() - body);
        if (!memcmp(id, "fmt ", 4) && sz >= 16) {
            memcpy(&c.fmt, b.data() + body, 16);
            haveFmt = true;
        } else if (!memcmp(id, "data", 4)) {
            c.data.assign(b.begin() + body, b.begin() + body + sz);
        }
        p = body + sz + (sz & 1);
    }
    if (haveFmt && c.fmt.wFormatTag == 0x11 && c.fmt.nChannels == 1 && c.fmt.wBitsPerSample == 4) {
        // IMA ADPCM 모노, 블록 머리 없이 처음부터 한 줄 (배포 압축본용, tools/pack_release.py). 읽을 때 PCM 16bit 로 푼다
        static const int idxT[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
        static const int stepT[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
            107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166,
            1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
            10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
        std::vector<uint8_t> pcm(c.data.size() * 4);
        int16_t* o = (int16_t*)pcm.data();
        int val = 0, idx = 0;
        for (size_t i = 0; i < c.data.size() * 2; ++i) {
            const int code = ((uint8_t)c.data[i >> 1] >> ((i & 1) ? 0 : 4)) & 15, step = stepT[idx];
            int diff = step >> 3;
            if (code & 4) diff += step;
            if (code & 2) diff += step >> 1;
            if (code & 1) diff += step >> 2;
            val = glm::clamp(code & 8 ? val - diff : val + diff, -32768, 32767);
            idx = glm::clamp(idx + idxT[code], 0, 88);
            o[i] = (int16_t)val;
        }
        c.data.swap(pcm);
        c.fmt.wFormatTag = WAVE_FORMAT_PCM;
        c.fmt.wBitsPerSample = 16;
        c.fmt.nBlockAlign = 2;
        c.fmt.nAvgBytesPerSec = c.fmt.nSamplesPerSec * 2;
    }
    if (!haveFmt || c.data.empty() || c.fmt.wFormatTag != WAVE_FORMAT_PCM) return false;
    if (c.fmt.nChannels < 1 || c.fmt.nChannels > 2 || (c.fmt.wBitsPerSample != 16 && c.fmt.wBitsPerSample != 8)) return false;
    c.fmt.cbSize = 0;
    c.data.resize(c.data.size() - c.data.size() % c.fmt.nBlockAlign);
    return !c.data.empty();
}

const Clip* getClip(const std::string& name) {
    auto it = clips.find(name);
    if (it != clips.end()) return it->second.ok ? &it->second : nullptr;
    Clip& c = clips[name];
    c.ok = readWav(pathOf(name), c);
    if (!c.ok && fileExists(pathOf(name))) std::cout << "[audio] 읽을 수 없는 WAV (PCM 16bit 모노/스테레오만): " << pathOf(name) << "\n";
    return c.ok ? &c : nullptr;
}

// name 그대로 있으면 그것, 없으면 name1, name2, ... 중 하나
const Clip* pickClip(const std::string& name) {
    if (const Clip* c = getClip(name)) return c;
    auto it = variants.find(name);
    if (it == variants.end()) {
        std::vector<std::string> v;
        for (int i = 1; i < 100; ++i) {
            std::string n = name + std::to_string(i);
            if (!getClip(n)) { if (i > 1) break; continue; }   // 0 이나 1 부터 시작해도 되게 한 칸은 건너뛴다
            v.push_back(n);
        }
        if (v.empty()) std::cout << "[audio] 소리 없음: " << pathOf(name) << "\n";
        it = variants.emplace(name, std::move(v)).first;
    }
    if (it->second.empty()) return nullptr;
    return getClip(it->second[std::uniform_int_distribution<size_t>(0, it->second.size() - 1)(rng)]);
}

bool busy(const Voice& s) {
    if (!s.v || !s.clip) return false;
    XAUDIO2_VOICE_STATE st;
    s.v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
    return st.BuffersQueued > 0;
}

// 쉬는 음성(같은 형식이면 재사용). 다 차면 가장 오래된 한 번 재생 소리를 끊는다
Voice* grabVoice(const Clip& c) {
    Voice* idleSame = nullptr; Voice* idleAny = nullptr; Voice* oldest = nullptr;
    for (Voice& s : voices) {
        if (busy(s)) {
            if (!s.id && (!oldest || s.startT < oldest->startT)) oldest = &s;
            continue;
        }
        s.clip = nullptr;
        if (s.v && s.channels == c.fmt.nChannels && s.rate == c.fmt.nSamplesPerSec) { idleSame = &s; break; }
        if (!idleAny || (idleAny->v && !s.v)) idleAny = &s;   // 빈 칸을 먼저 (다른 형식 음성을 덜 지운다)
    }
    Voice* s = idleSame ? idleSame : idleAny ? idleAny : oldest;
    if (!s) return nullptr;
    if (s->v && (s->channels != c.fmt.nChannels || s->rate != c.fmt.nSamplesPerSec)) {
        s->v->DestroyVoice();
        s->v = nullptr;
    }
    if (s->v) {
        s->v->Stop();
        s->v->FlushSourceBuffers();
    } else {
        WAVEFORMATEX f = c.fmt;
        if (FAILED(engine->CreateSourceVoice(&s->v, &f, 0, MAX_PITCH))) { s->v = nullptr; return nullptr; }
        s->channels = c.fmt.nChannels;
        s->rate = c.fmt.nSamplesPerSec;
    }
    s->id = 0; s->spatial = false; s->clip = &c; s->startT = clockT;
    return s;
}

// 듣는 사람 기준 볼륨과 좌우 (pan -1 왼쪽 ~ 1 오른쪽)
void spatialize(const glm::vec3& p, float maxDist, float& gain, float& pan) {
    float d = glm::length(p - lisPos);
    gain = d <= REF_DIST ? 1.0f : REF_DIST / d;                              // 거리 반비례
    gain *= glm::clamp(1.0f - (d - REF_DIST) / std::max(1.0f, maxDist - REF_DIST), 0.0f, 1.0f);   // 끝에서 0 으로
    glm::vec4 c = lisVP * glm::vec4(p, 1.0f);                                // 카메라 화면 기준 좌우 (뒤쪽도 x 부호는 그대로)
    float den = fabsf(c.x) + fabsf(c.w);
    pan = den > 1e-5f ? glm::clamp(c.x / den * 2.0f, -1.0f, 1.0f) * PAN_AMOUNT : 0.0f;
    if (d < 1.0f) pan *= d;                                                   // 바로 옆은 가운데로
}

void applyLevels(Voice& s) {
    float gain = 1.0f, pan = 0.0f;
    if (s.spatial) spatialize(s.pos, s.maxDist, gain, pan);
    s.v->SetVolume(s.volume * gain);
    float m[2 * 8] = {};
    UINT32 outCh = std::min<UINT32>(masterChannels, 8);
    if (outCh < 2) { m[0] = m[1] = 1.0f / s.channels; s.v->SetOutputMatrix(nullptr, s.channels, outCh, m); return; }
    float a = (pan + 1.0f) * 0.25f * glm::pi<float>();                       // 같은 세기 패닝
    float l = cosf(a) * 1.41421356f, r = sinf(a) * 1.41421356f;
    if (s.channels == 1) { m[0] = l; m[1] = r; }
    else { m[0] = l; m[3] = r; }                                              // 스테레오: [출력 * 2 + 입력], 왼→왼, 오→오
    s.v->SetOutputMatrix(nullptr, s.channels, outCh, m);
}

int start(const std::string& name, float volume, float pitch, bool spatial, glm::vec3 pos, float maxDist, bool loop) {
    if (!engine) return 0;
    std::lock_guard<std::recursive_mutex> lk(mtx);
    const Clip* c = pickClip(name);
    if (!c) return 0;
    Voice* s = grabVoice(*c);
    if (!s) return 0;
    s->volume = volume; s->spatial = spatial; s->pos = pos; s->maxDist = maxDist;
    if (loop) s->id = nextLoopId++;
    XAUDIO2_BUFFER buf{};
    buf.AudioBytes = (UINT32)c->data.size();
    buf.pAudioData = c->data.data();
    buf.Flags = XAUDIO2_END_OF_STREAM;
    buf.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
    s->v->SubmitSourceBuffer(&buf);
    s->v->SetFrequencyRatio(glm::clamp(pitch, 1.0f / MAX_PITCH, MAX_PITCH));
    applyLevels(*s);
    s->v->Start();
    return loop ? s->id : 1;
}

Voice* findLoop(int id) {
    if (id <= 0) return nullptr;
    for (Voice& s : voices) if (s.id == id && s.v) return &s;
    return nullptr;
}

}  // namespace

void initAudio() {
    if (engine) return;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    comInit = SUCCEEDED(hr);
    if (FAILED(XAudio2Create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR))) {
        std::cout << "[audio] XAudio2 를 만들지 못함. 소리 없이 진행\n";
        engine = nullptr;
        return;
    }
    if (FAILED(engine->CreateMasteringVoice(&master))) {
        std::cout << "[audio] 출력 장치 없음. 소리 없이 진행\n";
        engine->Release();
        engine = nullptr;
        return;
    }
    XAUDIO2_VOICE_DETAILS d;
    master->GetVoiceDetails(&d);
    masterChannels = d.InputChannels;
    master->SetVolume(gfx.volume);
}

void shutdownAudio() {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    for (Voice& s : voices) if (s.v) { s.v->DestroyVoice(); s = Voice{}; }
    if (master) master->DestroyVoice();
    master = nullptr;
    if (engine) engine->Release();
    engine = nullptr;
    clips.clear();
    variants.clear();
    if (comInit) CoUninitialize();
    comInit = false;
}

void updateAudio(float dt) {
    if (!engine) return;
    std::lock_guard<std::recursive_mutex> lk(mtx);
    clockT += dt;
    master->SetVolume(glm::clamp(gfx.volume, 0.0f, 1.0f));
    if (!lisManual) { lisPos = eyePosition(); lisVP = sceneVP; }
    for (Voice& s : voices) if (s.spatial && busy(s)) applyLevels(s);   // 움직이는 카메라 따라 좌우·거리 다시
}

void preloadSound(const std::string& name) {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    pickClip(name);
}

void playSound(const std::string& name, float volume, float pitch) { start(name, volume, pitch, false, glm::vec3(0.0f), 0.0f, false); }

void playSoundAt(const std::string& name, glm::vec3 pos, float volume, float pitch, float maxDist) {
    start(name, volume, pitch, true, pos, maxDist, false);
}

int loopSound(const std::string& name, float volume, float pitch) { return start(name, volume, pitch, false, glm::vec3(0.0f), 0.0f, true); }

int loopSoundAt(const std::string& name, glm::vec3 pos, float volume, float pitch, float maxDist) {
    return start(name, volume, pitch, true, pos, maxDist, true);
}

void moveSound(int id, glm::vec3 pos) {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    if (Voice* s = findLoop(id)) { s->pos = pos; applyLevels(*s); }
}

void setSoundVolume(int id, float volume, float pitch) {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    if (Voice* s = findLoop(id)) {
        s->volume = volume;
        s->v->SetFrequencyRatio(glm::clamp(pitch, 1.0f / MAX_PITCH, MAX_PITCH));
        applyLevels(*s);
    }
}

void stopSound(int id) {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    if (Voice* s = findLoop(id)) {
        s->v->Stop();
        s->v->FlushSourceBuffers();
        s->id = 0;
        s->clip = nullptr;
    }
}

void stopAllSounds() {
    std::lock_guard<std::recursive_mutex> lk(mtx);
    for (Voice& s : voices) if (s.v) { s.v->Stop(); s.v->FlushSourceBuffers(); s.id = 0; s.clip = nullptr; }
}

// Cube.exe --soundtest [이름 ...]: 창 없이 소리 몇 개를 차례로(마지막은 좌→우로 움직이며) 내고 끝난다
int soundTest(int argc, char** argv) {
    std::vector<std::string> names;
    for (int i = 2; i < argc; ++i) names.push_back(argv[i]);
    if (names.empty()) names = { "tracer/blink", "tracer/ult", "genji/sword", "genji/ult", "steve/sweep", "steve/explode", "yasuo/q", "yasuo/e" };
    initAudio();
    if (!engine) { std::cout << "[soundtest] FAIL no audio device\n"; return 1; }
    lisManual = true;
    lisPos = glm::vec3(0.0f);
    lisVP = glm::mat4(1.0f);   // x 축이 오른쪽
    int played = 0;
    auto wait = [](double s) { std::this_thread::sleep_for(std::chrono::milliseconds((int)(s * 1000))); };
    for (auto& n : names) {
        std::cout << "[soundtest] " << n << "\n";
        if (start(n, 1.0f, 1.0f, false, glm::vec3(0.0f), 0.0f, false)) ++played;
        wait(0.9);
    }
    // 동시에 40개 (음성 풀 확인)
    int many = 0;
    for (int i = 0; i < 40; ++i) many += start(names[i % names.size()], 0.08f, 0.8f + 0.01f * i, false, glm::vec3(0.0f), 0.0f, false) ? 1 : 0;
    wait(1.2);
    // 3D: 왼쪽 → 오른쪽, 멀어지며
    int id = start(names[0], 1.0f, 1.0f, true, glm::vec3(-10, 0, -3), MAX_DIST_DEFAULT, true);
    for (int k = 0; k <= 30; ++k) { moveSound(id, glm::vec3(-10.0f + k * (20.0f / 30.0f), 0, -3.0f - k)); wait(0.07); }
    stopSound(id);
    shutdownAudio();
    std::cout << "[soundtest] played " << played << "/" << names.size() << ", simultaneous " << many << "/40, loop " << (id > 0) << "\n";
    bool ok = played == (int)names.size() && many == 40 && id > 0;
    std::cout << (ok ? "[soundtest] done\n" : "[soundtest] FAIL\n");
    return ok ? 0 : 1;
}

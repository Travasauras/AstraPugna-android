#include "Audio.h"

#include <aaudio/AAudio.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

#include "AndroidOut.h"

namespace audio {
namespace {

constexpr float kTau = 6.28318530718f;

// ---------------------------------------------------------------------------------------------
// Shared state between the game thread and the audio thread
// ---------------------------------------------------------------------------------------------

struct Cmd {
    uint8_t sfx;
    float gl, gr, rate;
};
constexpr uint32_t kRing = 256;
Cmd gRing[kRing];
std::atomic<uint32_t> gHead{0}, gTail{0};   // game thread writes head, audio thread writes tail

std::atomic<float> gIntensity{0}, gMusicVol{0.65f}, gSfxVol{0.65f};
std::atomic<bool> gDisconnected{false};
AAudioStream *gStream = nullptr;
bool gPaused = false;
int gRate = 0;

uint32_t gNoise = 0x2545F491u;
inline float noise() {
    gNoise ^= gNoise << 13;
    gNoise ^= gNoise >> 17;
    gNoise ^= gNoise << 5;
    return (float) (gNoise & 0xFFFFFF) / 8388608.f - 1.f;
}
inline float onePole(float fc, float rate) { return 1.f - std::exp(-kTau * fc / rate); }
inline float softClip(float x) {
    if (x > 3) return 1;
    if (x < -3) return -1;
    return x * (27 + x * x) / (27 + 9 * x * x);
}
inline float midiHz(float n) { return 440.f * std::pow(2.f, (n - 69.f) / 12.f); }

// ---------------------------------------------------------------------------------------------
// Sound effects: rendered once into buffers at the stream's sample rate
// ---------------------------------------------------------------------------------------------

std::vector<float> gBuf[SFX_COUNT];
const int kMaxSame[SFX_COUNT] = {8, 4, 4, 5, 5, 3, 2, 2, 2, 2, 1, 2, 1, 1, 1, 4, 3, 5, 1};

template<class F>
void render(Sfx s, float seconds, float gain, F f) {
    const float R = (float) gRate;
    std::vector<float> &b = gBuf[s];
    b.assign((size_t) (seconds * R), 0.f);
    float peak = 1e-6f;
    for (size_t i = 0; i < b.size(); ++i) {
        b[i] = f((float) i / R);
        peak = std::fmax(peak, std::fabs(b[i]));
    }
    // Normalize, then a short fade at the end so nothing clicks.
    size_t fadeN = std::min(b.size(), (size_t) (0.01f * R));
    for (size_t i = 0; i < b.size(); ++i) {
        float fade = i + fadeN >= b.size() ? (float) (b.size() - i) / (float) fadeN : 1.f;
        b[i] = b[i] / peak * gain * fade;
    }
}

void buildSfx() {
    const float R = (float) gRate;
    float lp = 0, lp2 = 0, ph = 0;

    // Laser rifle: a classic "pew" - a bright tone diving in pitch, with a little buzz.
    ph = 0;
    lp = 0;
    render(SFX_RIFLE, 0.2f, 0.26f, [&](float t) {
        float f = 380 + 2100 * std::exp(-t * 26);
        ph += kTau * f / R;
        float tone = std::tanh(2.2f * std::sin(ph) + 0.6f * std::sin(2.01f * ph));
        float attack = std::fmin(1.f, t / 0.002f);
        float body = tone * attack * std::exp(-t / 0.055f);
        lp += onePole(5000, R) * (body - lp);
        return lp;
    });
    // Sharpshooter laser: a longer, heavier "pyeeew" with a charged crackle up front.
    ph = 0;
    lp = 0;
    lp2 = 0;
    render(SFX_SNIPER, 0.45f, 0.4f, [&](float t) {
        float f = 160 + 3200 * std::exp(-t * 11);
        ph += kTau * f / R;
        float mod = std::sin(ph * 0.5f) * 1.5f;   // ring-mod shimmer
        float tone = std::tanh(2.5f * std::sin(ph + mod));
        float n = noise();
        lp2 += onePole(6000, R) * (n - lp2);
        float crack = lp2 * std::exp(-t / 0.012f) * 0.8f;
        float attack = std::fmin(1.f, t / 0.002f);
        float s = (tone * std::exp(-t / 0.13f) + crack) * attack;
        lp += onePole(7000, R) * (s - lp);
        return lp;
    });
    lp = 0;
    ph = 0;
    render(SFX_CANNON, 0.7f, 0.6f, [&](float t) {
        float f = 40 + 110 * std::exp(-t * 9);
        ph += kTau * f / R;
        float n = noise();
        lp += onePole(500, R) * (n - lp);
        return std::sin(ph) * std::exp(-t / 0.2f) + lp * 3.f * std::exp(-t / 0.09f);
    });
    ph = 0;
    render(SFX_TURRET, 0.3f, 0.3f, [&](float t) {
        float f = 140 + 900 * std::exp(-t * 18);
        ph += kTau * f / R;
        float tone = std::tanh(3 * std::sin(ph)) + 0.5f * std::sin(0.5f * ph);
        return tone * std::fmin(1.f, t / 0.002f) * std::exp(-t / 0.08f);
    });
    lp = 0;
    ph = 0;
    render(SFX_EXPLODE_S, 0.8f, 0.5f, [&](float t) {
        float n = noise();
        lp += onePole(150 + 1600 * std::exp(-t * 5), R) * (n - lp);
        ph += kTau * 55 / R;
        float attack = 1 - std::exp(-t / 0.002f);
        return attack * (lp * 3.f * std::exp(-t / 0.18f) + std::sin(ph) * std::exp(-t / 0.12f));
    });
    lp = 0;
    lp2 = 0;
    ph = 0;
    render(SFX_EXPLODE_L, 2.2f, 0.8f, [&](float t) {
        float n = noise();
        lp += onePole(70 + 1100 * std::exp(-t * 2.2f), R) * (n - lp);
        lp2 += onePole(3000, R) * (n - lp2);
        float crackle = noise() > 0.995f - 0.03f * std::exp(-t * 3) ? noise() * 2.5f : 0.f;
        ph += kTau * (38 + 30 * std::exp(-t * 6)) / R;
        float attack = 1 - std::exp(-t / 0.004f);
        return attack * (lp * 3.5f * std::exp(-t / 0.55f) + crackle * lp2 * std::exp(-t / 0.4f) +
                         std::sin(ph) * 1.2f * std::exp(-t / 0.4f));
    });
    render(SFX_CLICK, 0.05f, 0.2f, [&](float t) { return std::sin(kTau * 1900 * t) * std::exp(-t / 0.007f); });
    ph = 0;
    render(SFX_ACK, 0.09f, 0.14f, [&](float t) {
        ph += kTau * (900 + 500 * std::exp(-t * 40)) / R;
        return std::sin(ph) * std::exp(-t / 0.025f);
    });
    auto bell = [](float t, float f, float start, float decay) {
        if (t < start) return 0.f;
        float u = t - start;
        return (std::sin(kTau * f * u) + 0.35f * std::sin(kTau * 2 * f * u)) * std::exp(-u / decay) *
               (1 - std::exp(-u / 0.004f));
    };
    render(SFX_READY, 0.45f, 0.2f, [&](float t) { return bell(t, 660, 0, 0.08f) + bell(t, 990, 0.1f, 0.14f); });
    render(SFX_BUILT, 0.75f, 0.2f, [&](float t) {
        return bell(t, 523.3f, 0, 0.1f) + bell(t, 659.3f, 0.12f, 0.1f) + bell(t, 784, 0.24f, 0.25f);
    });
    // Under attack: three rising-and-falling klaxon blasts.
    ph = 0;
    render(SFX_ALERT, 1.5f, 0.42f, [&](float t) {
        float u = std::fmod(t, 0.5f);
        float f = 520 + 380 * std::sin(kTau * 1.f * u);   // siren sweep
        ph += kTau * f / R;
        float gate = u < 0.42f ? std::fmin(1.f, u / 0.01f) * std::fmin(1.f, (0.42f - u) / 0.02f) : 0.f;
        float saw = std::fmod(ph / kTau, 1.f) * 2 - 1;
        return (std::tanh(2.f * std::sin(ph)) * 0.7f + saw * 0.3f) * gate;
    });
    // Rocket: a hiss of exhaust rising in pitch, with a thump at launch.
    lp = 0;
    ph = 0;
    render(SFX_ROCKET, 0.45f, 0.4f, [&](float t) {
        float n = noise();
        lp += onePole(900 + 2600 * t, R) * (n - lp);
        ph += kTau * (90 - 60 * t) / R;
        float attack = std::fmin(1.f, t / 0.004f);
        return attack * (lp * 2.2f * std::exp(-t / 0.2f) + std::sin(ph) * std::exp(-t / 0.05f));
    });
    // Flamer: a short roaring gust.
    lp = 0;
    lp2 = 0;
    render(SFX_FLAME, 0.4f, 0.3f, [&](float t) {
        float n = noise();
        lp += onePole(700, R) * (n - lp);
        lp2 += onePole(180, R) * (n - lp2);
        float env = std::fmin(1.f, t / 0.03f) * std::exp(-t / 0.18f);
        return (lp * 2.5f + lp2 * 4.f) * env * (0.8f + 0.2f * std::sin(kTau * 23 * t));
    });
    // Flak: a hard pop in the sky.
    lp = 0;
    render(SFX_FLAK, 0.3f, 0.35f, [&](float t) {
        float n = noise();
        lp += onePole(2200, R) * (n - lp);
        return (lp * 2.f * std::exp(-t / 0.035f) + std::sin(kTau * 140 * t) * 0.6f * std::exp(-t / 0.05f)) *
               std::fmin(1.f, t / 0.001f);
    });
    // Orbital strike: a rising whine, then a huge low blast.
    lp = 0;
    ph = 0;
    render(SFX_ORBITAL, 2.6f, 0.9f, [&](float t) {
        float s = 0;
        if (t < 0.5f) {
            ph += kTau * (800 + 2400 * t) / R;
            s += std::sin(ph) * 0.3f * (t / 0.5f);
        }
        if (t >= 0.45f) {
            float u = t - 0.45f;
            float n = noise();
            lp += onePole(60 + 900 * std::exp(-u * 2.f), R) * (n - lp);
            s += (lp * 4.f + std::sin(kTau * (30 + 25 * std::exp(-u * 4)) * u) * 1.2f) * std::exp(-u / 0.7f) *
                 std::fmin(1.f, u / 0.004f);
        }
        return s;
    });
    // Ally under attack: a lower two-note horn, so you can tell it apart.
    render(SFX_ALLY_ALERT, 1.0f, 0.34f, [&](float t) {
        float f = t < 0.45f ? 392.f : 330.f;
        float u = t < 0.45f ? t : t - 0.45f;
        float gate = std::fmin(1.f, u / 0.015f) * std::exp(-u / 0.35f) * (t < 0.42f || t > 0.45f ? 1.f : 0.f);
        return (std::tanh(1.8f * std::sin(kTau * f * t)) + 0.4f * std::sin(kTau * 2 * f * t)) * gate;
    });
    lp = 0;
    ph = 0;
    render(SFX_PLACE, 0.25f, 0.35f, [&](float t) {
        ph += kTau * (80 + 90 * std::exp(-t * 25)) / R;
        float n = noise();
        lp += onePole(900, R) * (n - lp);
        return std::sin(ph) * std::exp(-t / 0.06f) + lp * 2.f * std::exp(-t / 0.02f);
    });
    auto chordNote = [](float t, float f, float start) {
        if (t < start) return 0.f;
        float u = t - start;
        float env = (1 - std::exp(-u / 0.02f)) * std::exp(-u / 0.9f);
        return (std::sin(kTau * f * u) + 0.4f * std::sin(kTau * 2.001f * f * u) + 0.15f * std::sin(kTau * 3 * f * u)) * env;
    };
    render(SFX_VICTORY, 2.6f, 0.32f, [&](float t) {
        return chordNote(t, 261.6f, 0) + chordNote(t, 329.6f, 0.18f) + chordNote(t, 392, 0.36f) +
               chordNote(t, 523.3f, 0.54f) + 0.6f * chordNote(t, 130.8f, 0.54f);
    });
    render(SFX_DEFEAT, 2.6f, 0.32f, [&](float t) {
        return chordNote(t, 220, 0) + chordNote(t, 196, 0.3f) + chordNote(t, 174.6f, 0.6f) +
               chordNote(t, 164.8f, 0.9f) + 0.6f * chordNote(t, 82.4f, 0.9f);
    });
}

struct Voice {
    int sfx = -1;
    double pos = 0;
    float gl = 0, gr = 0, rate = 1;
};
constexpr int kVoices = 40;
Voice gVoices[kVoices];

void takeCommands() {
    uint32_t t = gTail.load(std::memory_order_relaxed);
    const uint32_t h = gHead.load(std::memory_order_acquire);
    for (; t != h; ++t) {
        const Cmd &c = gRing[t % kRing];
        if (c.sfx >= SFX_COUNT || gBuf[c.sfx].empty()) continue;
        // Cap how many copies of one sound play at once: replace the oldest copy.
        int same = 0, oldest = -1, freeV = -1;
        for (int i = 0; i < kVoices; ++i) {
            Voice &v = gVoices[i];
            if (v.sfx < 0) {
                if (freeV < 0) freeV = i;
            } else if (v.sfx == c.sfx) {
                ++same;
                if (oldest < 0 || v.pos > gVoices[oldest].pos) oldest = i;
            }
        }
        int slot = same >= kMaxSame[c.sfx] ? oldest : freeV;
        if (slot < 0) continue;
        gVoices[slot] = {c.sfx, 0, c.gl, c.gr, c.rate};
    }
    gTail.store(t, std::memory_order_release);
}

// ---------------------------------------------------------------------------------------------
// Music: a slow minor-key ambient pad that grows a pulse, drums and a quicker tempo as
// fighting heats up. Generated sample by sample.
// ---------------------------------------------------------------------------------------------

struct Pluck {
    float ph = 0, f = 0, amp = 0, decay = 1, pan = 0;
};

struct Music {
    double beat = 0;
    float bpm = 64;
    bool battle = false;   // fighting: the same song at double time
    int lastStep = -1, chord = -1;
    float padF[4] = {}, padTarget[4] = {};
    float padPh[4][2] = {};
    float padLp[2][2] = {};
    float bassF = 55, bassTarget = 55, bassPh = 0;
    Pluck plucks[8];
    int nextPluck = 0;
    std::vector<float> dl, dr;
    size_t dpos = 0;
    uint32_t rng = 0x1234567u;
    float t = 0;

    float rand01() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return (float) (rng & 0xFFFFFF) / 16777216.f;
    }
} gMusic;

// The song, in A minor: Am - F - Dm - Em, two bars each. MIDI notes for the pad and bass root.
const int kChords[4][4] = {{57, 60, 64, 69}, {57, 60, 65, 69}, {57, 62, 65, 69}, {55, 59, 64, 67}};
const int kRoots[4] = {45, 41, 38, 40};
constexpr float kCalmBpm = 64, kBattleBpm = 128;   // battle plays the same song at double time

void musicStep(Music &m, int step) {
    const int s16 = step % 16;          // 16th within the bar
    const int chord = (step / 32) % 4;  // two bars per chord
    if (chord != m.chord) {
        m.chord = chord;
        for (int i = 0; i < 4; ++i) m.padTarget[i] = midiHz((float) kChords[chord][i]);
        m.bassTarget = midiHz((float) kRoots[chord]);
        if (m.padF[0] == 0) {
            for (int i = 0; i < 4; ++i) m.padF[i] = m.padTarget[i];
            m.bassF = m.bassTarget;
        }
    }
    // Arpeggio: a sparse pluck on some eighth notes.
    if (s16 % 2 == 0 && m.rand01() < 0.16f) {
        Pluck &k = m.plucks[m.nextPluck++ % 8];
        int tone = kChords[chord][(int) (m.rand01() * 4) % 4];
        int oct = m.rand01() < 0.35f ? 24 : 12;
        k.f = midiHz((float) (tone + oct));
        k.ph = 0;
        k.amp = 0.16f;
        k.decay = 1.4f * kCalmBpm / m.bpm;   // notes ring half as long at double time
        k.pan = m.rand01() * 1.2f - 0.6f;
    }
}

void musicRender(Music &m, float *out, int frames, float vol) {
    const float R = (float) gRate;
    if (m.dl.size() != (size_t) (R * 0.46f)) {
        m.dl.assign((size_t) (R * 0.46f), 0.f);
        m.dr.assign(m.dl.size(), 0.f);
        m.dpos = 0;
    }
    // Battle switches on as soon as the game says so and off once it has calmed down; the
    // tempo eases between the two over a couple of seconds.
    float x = gIntensity.load(std::memory_order_relaxed);
    if (x > 0.5f) m.battle = true;
    else if (x < 0.35f) m.battle = false;
    float blockT = frames / R;
    float targetBpm = m.battle ? kBattleBpm : kCalmBpm;
    m.bpm += (targetBpm - m.bpm) * (1 - std::exp(-blockT / 1.2f));
    const double beatInc = m.bpm / 60.0 / R;
    const float padA = onePole(450, R), glide = onePole(1.5f * m.bpm / kCalmBpm, R);
    const float dt = 1.f / R;

    for (int i = 0; i < frames; ++i) {
        int step = (int) (m.beat * 4);
        if (step != m.lastStep) {
            m.lastStep = step;
            musicStep(m, step);
        }
        m.beat += beatInc;
        m.t += dt;
        float L = 0, Rr = 0;

        // Pad: four detuned saw pairs through a two-pole lowpass, slowly swelling.
        float swell = 0.8f + 0.2f * std::sin(kTau * 0.06f * m.t);
        float pl = 0, pr = 0;
        for (int v = 0; v < 4; ++v) {
            m.padF[v] += (m.padTarget[v] - m.padF[v]) * glide;
            for (int o = 0; o < 2; ++o) {
                float f = m.padF[v] * (o ? 1.0035f : 0.9965f);
                m.padPh[v][o] += f / R;
                if (m.padPh[v][o] >= 1) m.padPh[v][o] -= 1;
                float saw = 2 * m.padPh[v][o] - 1;
                (o ? pr : pl) += saw;
            }
        }
        for (int c = 0; c < 2; ++c) {
            float in = c ? pr : pl;
            m.padLp[c][0] += padA * (in - m.padLp[c][0]);
            m.padLp[c][1] += padA * (m.padLp[c][0] - m.padLp[c][1]);
        }
        float padG = 0.05f * swell;
        L += m.padLp[0][1] * padG;
        Rr += m.padLp[1][1] * padG;

        // Bass: a soft sustained root.
        m.bassF += (m.bassTarget - m.bassF) * glide;
        m.bassPh += m.bassF / R;
        if (m.bassPh >= 1) m.bassPh -= 1;
        float bass = (std::sin(kTau * m.bassPh) + 0.25f * std::sin(2 * kTau * m.bassPh)) * 0.09f;
        L += bass;
        Rr += bass;

        // Plucks, sent to a ping-pong delay for space.
        float sendL = 0, sendR = 0;
        for (Pluck &k: m.plucks) {
            if (k.amp < 1e-4f) continue;
            k.ph += k.f / R;
            if (k.ph >= 1) k.ph -= 1;
            float s = (std::sin(kTau * k.ph) + 0.3f * std::sin(2 * kTau * k.ph)) * k.amp;
            k.amp *= 1 - dt / k.decay;
            sendL += s * (0.5f - 0.5f * k.pan);
            sendR += s * (0.5f + 0.5f * k.pan);
        }
        float &dL = m.dl[m.dpos], &dR = m.dr[m.dpos];
        float outL = dL, outR = dR;
        dL = sendR + outR * 0.42f;   // ping-pong: each side feeds the other
        dR = sendL + outL * 0.42f;
        m.dpos = (m.dpos + 1) % m.dl.size();
        L += sendL + outL * 0.55f;
        Rr += sendR + outR * 0.55f;

        out[2 * i] += L * vol;
        out[2 * i + 1] += Rr * vol;
    }
}

aaudio_data_callback_result_t dataCallback(AAudioStream *, void *, void *data, int32_t frames) {
    float *out = static_cast<float *>(data);
    for (int i = 0; i < frames * 2; ++i) out[i] = 0;
    takeCommands();
    float mv = gMusicVol.load(std::memory_order_relaxed);
    musicRender(gMusic, out, frames, mv);
    float sv = gSfxVol.load(std::memory_order_relaxed);
    for (Voice &v: gVoices) {
        if (v.sfx < 0) continue;
        const std::vector<float> &b = gBuf[v.sfx];
        const double last = (double) b.size() - 1;
        float gl = v.gl * sv, gr = v.gr * sv;
        for (int i = 0; i < frames; ++i) {
            if (v.pos >= last) {
                v.sfx = -1;
                break;
            }
            size_t k = (size_t) v.pos;
            float f = (float) (v.pos - (double) k);
            float s = b[k] + (b[k + 1] - b[k]) * f;
            out[2 * i] += s * gl;
            out[2 * i + 1] += s * gr;
            v.pos += v.rate;
        }
    }
    for (int i = 0; i < frames * 2; ++i) out[i] = softClip(out[i]);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void errorCallback(AAudioStream *, void *, aaudio_result_t err) {
    if (err == AAUDIO_ERROR_DISCONNECTED) gDisconnected = true;
}

void closeStream() {
    if (!gStream) return;
    AAudioStream_requestStop(gStream);
    AAudioStream_close(gStream);
    gStream = nullptr;
}

bool openStream() {
    AAudioStreamBuilder *b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    // Normal buffering, not low latency: a few tens of milliseconds of delay is fine for a game
    // and keeps slower devices (and the emulator) from running dry and popping.
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_NONE);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setDataCallback(b, dataCallback, nullptr);
    AAudioStreamBuilder_setErrorCallback(b, errorCallback, nullptr);
    aaudio_result_t r = AAudioStreamBuilder_openStream(b, &gStream);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) {
        aout << "AAudio open failed: " << AAudio_convertResultToText(r) << std::endl;
        gStream = nullptr;
        return false;
    }
    int rate = AAudioStream_getSampleRate(gStream);
    if (rate != gRate) {   // the stream isn't running yet, so the buffers are safe to rebuild
        gRate = rate;
        for (Voice &v: gVoices) v.sfx = -1;
        buildSfx();
    }
    // Keep a deep buffer: about 80 ms, or as much as the stream allows.
    int32_t want = std::max(rate / 12, 2 * AAudioStream_getFramesPerBurst(gStream));
    int32_t cap = AAudioStream_getBufferCapacityInFrames(gStream);
    AAudioStream_setBufferSizeInFrames(gStream, cap > 0 ? std::min(want, cap) : want);
    if (!gPaused) AAudioStream_requestStart(gStream);
    return true;
}

}  // namespace

void init() {
    if (gStream) return;
    openStream();
}

void pause() {
    gPaused = true;
    if (gStream) AAudioStream_requestPause(gStream);
}

void resume() {
    gPaused = false;
    if (gStream) AAudioStream_requestStart(gStream);
    else openStream();
}

void poll() {
    if (gDisconnected.exchange(false)) {
        closeStream();
        openStream();
    }
}

void play(Sfx s, float vol, float pan, float pitch) {
    if (!gStream || gPaused || vol <= 0.001f) return;
    pan = std::fmin(1.f, std::fmax(-1.f, pan));
    float a = (pan + 1) * (kTau / 8);   // equal-power pan
    uint32_t h = gHead.load(std::memory_order_relaxed);
    if (h - gTail.load(std::memory_order_acquire) >= kRing) return;   // full: drop it
    gRing[h % kRing] = {(uint8_t) s, vol * std::cos(a) * 1.41f, vol * std::sin(a) * 1.41f,
                        std::fmin(2.f, std::fmax(0.5f, pitch))};
    gHead.store(h + 1, std::memory_order_release);
}

void setIntensity(float x) { gIntensity.store(std::fmin(1.f, std::fmax(0.f, x)), std::memory_order_relaxed); }

void setVolumes(int music, int sfx) {
    static const float kLevels[4] = {0, 0.35f, 0.65f, 1.f};
    gMusicVol = kLevels[std::min(3, std::max(0, music))] * 2.2f;
    gSfxVol = kLevels[std::min(3, std::max(0, sfx))];
}

}  // namespace audio

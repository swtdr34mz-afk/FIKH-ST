/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "Engine.h"
#include <cmath>
#include <cstring>
#include <algorithm>

static constexpr double PI_D = 3.14159265358979323846;

enum { C_ALGO, C_ON, C_OFF, C_BEND, C_HOLD, C_FREEZE, C_ALLOFF };

std::mutex &FikhEngine::coreLock()
{
    static std::mutex m;                 /* (one core: one instance renders at a time) */
    return m;
}

FikhEngine::FikhEngine()
{
    dl0.assign(FK_DL_N, 0); dl1.assign(FK_DL_N, 0);
    rv.assign(FK_RV_N, 0); sh.assign(FK_SH_N, 0);
    ch0.assign(FK_CH_N, 0.0f); ch1.assign(FK_CH_N, 0.0f);
    ap.assign(FK_AP_N, 0.0f);
    for (auto &c : cb) c.assign(FK_CB_N, 0.0f);
    wt.assign((size_t)FK_WT_SETS * FK_WT_WAVES * FK_WT_LEN, 0.0f);
    sn.assign(FK_SIN_N + 1, 0.0f);
    rva.assign(FK_RVA_N, 0.0f);
    state.assign(fk_state_size(), 0);
    for (int i = 0; i < FK_NP; i++) p[i] = 0.5f;
    cmds.reserve(256);
    reset();
    setSampleRate(44100.0);
}

FikhEngine::~FikhEngine() = default;

void FikhEngine::reset()
{
    fk_mem m;
    m.dl[0] = dl0.data(); m.dl[1] = dl1.data();
    m.ch[0] = ch0.data(); m.ch[1] = ch1.data();
    m.ap = ap.data();
    for (int i = 0; i < 4; i++) m.comb[i] = cb[i].data();
    m.wt = wt.data(); m.sn = sn.data();
    m.rv = rv.data(); m.rva = rva.data(); m.sh = sh.data();
    std::lock_guard<std::mutex> g(coreLock());
    fk_state_clear();
    fk_init(&m);
    fk_eco(0);
    fk_state_save(state.data());
    std::memset(ringL, 0, sizeof ringL);
    std::memset(ringR, 0, sizeof ringR);
    made = 0;
    pos = 0.0;
    pFresh = true;
    cmds.clear();
}

void FikhEngine::setSampleRate(double sr)
{
    rate = sr > 1000.0 ? sr : 44100.0;
    step = 44100.0 / rate;
    cutoff = (float)std::min(1.0, rate / 44100.0) * 0.97f;   /* (below 44.1 kHz: the top band filtered away) */
    const int RES = 256;
    kernel.assign((size_t)(TAPS * RES + 2), 0.0f);
    for (int i = 0; i <= TAPS * RES + 1; i++) {
        double x = (double)i / RES;
        double s = x == 0.0 ? 1.0 : std::sin(PI_D * cutoff * x) / (PI_D * cutoff * x);
        double w = x >= TAPS ? 0.0 : (x == 0.0 ? 1.0 : std::sin(PI_D * x / TAPS) / (PI_D * x / TAPS));
        kernel[(size_t)i] = (float)(s * w * cutoff);
    }
    pos = (double)made;
}

void FikhEngine::params(const float v[FK_NP])
{
    std::memcpy(p, v, sizeof p);
    pFresh = true;
}
void FikhEngine::algo(int a) { cmds.push_back({C_ALGO, a, 0}); }
void FikhEngine::noteOn(int n, int v) { cmds.push_back({C_ON, n, (float)v}); }
void FikhEngine::noteOff(int n) { cmds.push_back({C_OFF, n, 0}); }
void FikhEngine::bend(float s) { cmds.push_back({C_BEND, 0, s}); }
void FikhEngine::hold(bool on) { cmds.push_back({C_HOLD, on ? 1 : 0, 0}); }
void FikhEngine::freeze(bool on) { cmds.push_back({C_FREEZE, on ? 1 : 0, 0}); }
void FikhEngine::allOff() { cmds.push_back({C_ALLOFF, 0, 0}); }

void FikhEngine::apply()
{
    if (pFresh) { fk_params_f(p); pFresh = false; }
    for (auto &c : cmds) {
        switch (c.kind) {
        case C_ALGO: fk_algo(c.a); break;
        case C_ON: fk_note_on(c.a, (int)c.f); break;
        case C_OFF: fk_note_off(c.a); break;
        case C_BEND: fk_bend(c.f); break;
        case C_HOLD: fk_hold(c.a); break;
        case C_FREEZE: fk_freeze(c.a); break;
        case C_ALLOFF: fk_all_off(); break;
        }
    }
    cmds.clear();
}

void FikhEngine::transport(double bpm, double ppq, bool playing)
{
    if (bpm > 1.0) tbpm = bpm;
    if (playing) ppqNow = ppq;
    tplaying = playing;
}

void FikhEngine::tickLfos(int n)
{
    float m[FK_NP] = {};
    bool any = false;
    const double dt = (double)n / 44100.0;
    if (tplaying) ppqNow += dt * tbpm / 60.0;
    for (int k = 0; k < NLFO; k++) {
        const Lfo &L = lfos[k];
        double prev = lph[k];
        if (L.sync && tplaying && L.beats > 0.0f) {
            double ph = ppqNow / (double)L.beats;
            lph[k] = ph - std::floor(ph);
        } else {
            double hz = L.sync ? tbpm / 60.0 / std::max(0.001f, L.beats) : (double)L.hz;
            lph[k] += hz * dt;
            lph[k] -= std::floor(lph[k]);
        }
        if (lph[k] < prev) {                         /* a new cycle: the random shapes take their next value */
            lrng = lrng * 1664525u + 1013904223u;
            shv[k][0] = shv[k][1];
            shv[k][1] = (float)(lrng >> 8) / 8388608.0f - 1.0f;
        }
        const float p = (float)lph[k];
        float v;
        switch (L.shape) {
        case SINE: v = std::sin(6.2831853f * p); break;
        case TRI: v = 1.0f - 4.0f * std::abs(p + 0.25f - std::floor(p + 0.25f) - 0.5f); break;
        case SAW: v = 1.0f - 2.0f * p; break;
        case RAMP: v = 2.0f * p - 1.0f; break;
        case SQUARE: v = p < 0.5f ? 1.0f : -1.0f; break;
        case SH: v = shv[k][1]; break;
        default: { float t = 0.5f - 0.5f * std::cos(3.14159265f * p); v = shv[k][0] + (shv[k][1] - shv[k][0]) * t; } break;
        }
        lsm[k] += (v - lsm[k]) * 0.6f;               /* (the edges softened a hair: no click from a square or a step) */
        lfoOut[k] = lsm[k];
        if (L.dest >= 0 && L.dest < FK_NP && L.depth != 0.0f) {
            m[L.dest] += L.depth * lsm[k];
            any = true;
        }
    }
    for (int i = 0; i < FK_NP; i++) modNow[i] = m[i];
    if (any || modded) fk_mod(m);
    modded = any;
}

void FikhEngine::produce(int n)
{
    float l[FK_BLOCK_MAX], r[FK_BLOCK_MAX];
    while (n > 0) {
        int c = std::min(n, 64);
        tickLfos(c);
        fk_render(l, r, c);
        for (int i = 0; i < c; i++) {
            int k = (int)((made + i) & (RING - 1));
            ringL[k] = l[i];
            ringR[k] = r[i];
        }
        made += c;
        n -= c;
    }
}

void FikhEngine::render(float *l, float *r, int n)
{
    std::lock_guard<std::mutex> g(coreLock());
    fk_state_load(state.data());
    apply();
    if (std::abs(rate - 44100.0) < 0.5) {
        /* the core's own samples */
        int done = 0;
        while (done < n) {
            int c = std::min(n - done, 64);   /* (short blocks: the controls glide in finer steps) */
            tickLfos(c);
            fk_render(l + done, r + done, c);
            done += c;
        }
        made += n;
        pos = (double)made;
    } else {
        const int RES = 256;
        for (int i = 0; i < n; i++) {
            long long base = (long long)std::floor(pos);
            long long need = base + TAPS + 1;
            if (need > made) produce((int)(need - made + 31));
            double fr = pos - (double)base;
            float sl = 0.0f, sr = 0.0f;
            for (int k = -TAPS + 1; k <= TAPS; k++) {
                double x = std::abs(fr - (double)k);
                double fi = x * RES;
                int ii = (int)fi;
                if (ii >= TAPS * RES) continue;
                float t = (float)(fi - ii);
                float w = kernel[(size_t)ii] + (kernel[(size_t)ii + 1] - kernel[(size_t)ii]) * t;
                int idx = (int)((base + k) & (RING - 1));
                sl += ringL[idx] * w;
                sr += ringR[idx] * w;
            }
            l[i] = sl;
            r[i] = sr;
            pos += step;
        }
    }
    meter[0] = fk_meter(0);
    meter[1] = fk_meter(1);
    clipped = fk_clipped() != 0;
    level = fk_level();
    env = fk_env();
    note = fk_note();
    curAlgo = fk_cur_algo();
    fk_state_save(state.data());
}

/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* The engine checked without a DAW:
 *   - every algorithm sounds (a held note, 2 s), nothing runs away (no NaN, no level past the limit)
 *   - two instances side by side are independent: A rendered alone and A rendered between the blocks of a busy B give
 *     the same samples; a silent instance stays silent
 *   - at 48 kHz it sounds like at 44.1 kHz (the level about the same)
 *   - the demo sounds as WAVs (tests/out)
 *   c++ -std=c++17 -O2 -ffp-contract=off -Idsp tests/engine_test.cpp src/Engine.cpp dsp/fikh_core.c -o engine_test */
#include <algorithm>
#include "../src/Engine.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <filesystem>

static int fails = 0;
static void check(bool ok, const std::string &what)
{
    std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what.c_str());
    if (!ok) fails++;
}

static void defaults(int a, float p[FK_NP])
{
    for (int i = 0; i < FK_NPA; i++) p[i] = FK_ALGOS[a].init[i] / 127.0f;
    for (int i = 0; i < FK_NPV; i++) p[FK_NPA + i] = FK_VERB_INIT[i] / 127.0f;
}

static void wav(const std::string &name, const std::vector<float> &l, const std::vector<float> &r, int sr)
{
    FILE *f = std::fopen(name.c_str(), "wb");
    if (!f) return;
    int n = (int)l.size(), bytes = n * 4;
    auto u32 = [&](unsigned v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](unsigned short v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((unsigned)sr); u32((unsigned)sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32((unsigned)bytes);
    for (int i = 0; i < n; i++) {
        short a = (short)std::lround(std::fmax(-1.0, std::fmin(1.0, l[i])) * 32767.0);
        short b = (short)std::lround(std::fmax(-1.0, std::fmin(1.0, r[i])) * 32767.0);
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
}

/* a held note: n seconds; returns the RMS, the peak; NaN reported */
static void play(FikhEngine &e, int algo, double sr, double secs, std::vector<float> &L, std::vector<float> &R)
{
    float p[FK_NP];
    defaults(algo, p);
    e.setSampleRate(sr);
    e.params(p);
    e.algo(algo);
    e.hold(true);
    e.noteOn(43, 100);
    int n = (int)(sr * secs), bs = 128;
    L.assign((size_t)n, 0.0f); R.assign((size_t)n, 0.0f);
    for (int i = 0; i < n; i += bs) e.render(L.data() + i, R.data() + i, std::min(bs, n - i));
}

static void stats(const std::vector<float> &L, const std::vector<float> &R, double &rms, double &peak, bool &bad)
{
    double s = 0; peak = 0; bad = false;
    size_t from = L.size() / 2;          /* (the second half: past the fade-in and the algorithm's crossfade) */
    for (size_t i = from; i < L.size(); i++) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) bad = true;
        s += (double)L[i] * L[i] + (double)R[i] * R[i];
        peak = std::fmax(peak, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
    }
    rms = std::sqrt(s / (2.0 * (double)(L.size() - from)));
}

int main()
{
    std::filesystem::create_directories("tests/out");
    std::printf("no aliasing (a high note, all oscillators on it: the energy off its harmonics)\n");
    for (int a : {1, 9, 16}) {                    /* SHAPER PAIR, ZERO CARRIER, FOLD BASS */
        FikhEngine e;
        float p[FK_NP];
        defaults(a, p);
        p[P_MIX] = p[P_VMIX] = p[P_DRIFT] = 0.0f;
        p[P_FIELD] = p[P_SPAN] = p[P_FUSE] = p[P_WARP] = 0.5f;
        p[P_MORPH] = 0.6f;
        e.setSampleRate(44100.0);
        e.params(p); e.algo(a); e.hold(true); e.noteOn(79, 100);
        const int N = 32768, S = 44100;
        std::vector<float> L((size_t)(N + S)), R((size_t)(N + S));
        for (int i = 0; i < N + S; i += 128) e.render(L.data() + i, R.data() + i, std::min(128, N + S - i));
        /* (20 to 22 kHz, where the half-band filter's slope lies, does not count: notches there) */
        for (double hz : {19700.0, 20700.0, 21500.0, 22050.0}) {
            const float c = (float)(-2.0 * std::cos(6.283185307179586 * hz / 44100.0));
            for (size_t i = L.size() - 1; i >= 2; i--) L[i] += c * L[i - 1] + L[i - 2];
        }
        /* take the harmonics (of the note and its octave below, up to 20 kHz) out, one by one; what is left is aliasing */
        const double f0 = 440.0 * std::pow(2.0, (79 - 69) / 12.0) * 0.5;
        std::vector<double> x((size_t)N);
        double all = 0, rest = 0, sw = 0;
        for (int i = 0; i < N; i++) {
            double t = 6.283185307179586 * i / N, w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
            x[(size_t)i] = L[(size_t)(S + i)] * w; all += x[(size_t)i] * x[(size_t)i]; sw += w;
        }
        for (int h = 1; h * f0 < 22050.0; h++) {
            double re = 0, im = 0, om = 6.283185307179586 * h * f0 / 44100.0;
            for (int i = 0; i < N; i++) { re += x[(size_t)i] * std::cos(om * i); im += x[(size_t)i] * std::sin(om * i); }
            re *= 2.0 / sw; im *= 2.0 / sw;
            for (int i = 0; i < N; i++) {
                double t = 6.283185307179586 * i / N, w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
                x[(size_t)i] -= w * (re * std::cos(om * i) + im * std::sin(om * i));
            }
        }
        for (double v : x) rest += v * v;
        char t[120];
        std::snprintf(t, sizeof t, "%s: %.1f dB", FK_ALGOS[a].name, 10.0 * std::log10(rest / all));
        /* (naive: -37, -26 and -25 dB; FOLD BASS, the brightest, keeps a little above 17 kHz) */
        check(rest < all * (a == 16 ? 4e-4 : 1e-4), t);
    }
    std::printf("every algorithm, a held note (2 s at 48 kHz)\n");
    for (int a = 0; a < FK_NALGO; a++) {
        FikhEngine e;
        std::vector<float> L, R;
        play(e, a, 48000.0, 2.5, L, R);
        double rms, peak; bool bad;
        stats(L, R, rms, peak, bad);
        char t[160];
        std::snprintf(t, sizeof t, "%2d %-16s rms %.3f peak %.3f", a + 1, FK_ALGOS[a].name, rms, peak);
        check(!bad && rms > 0.003 && peak <= 1.25, t);
        std::string fn = "tests/out/" + std::to_string(a + 1) + "-" + FK_ALGOS[a].name + ".wav";
        for (auto &ch : fn) if (ch == ' ') ch = '_';
        wav(fn, L, R, 48000);
    }

    std::printf("two instances side by side\n");
    {
        std::vector<float> L1, R1;
        { FikhEngine a; play(a, 2, 44100.0, 1.0, L1, R1); }
        FikhEngine a, b, c;                       /* c: never played */
        float pa[FK_NP], pb[FK_NP];
        defaults(2, pa); defaults(13, pb);
        a.setSampleRate(44100.0); b.setSampleRate(44100.0); c.setSampleRate(44100.0);
        a.params(pa); a.algo(2); a.hold(true); a.noteOn(43, 100);
        b.params(pb); b.algo(13); b.hold(true); b.noteOn(60, 127);
        int n = 44100, bs = 128;
        std::vector<float> L2((size_t)n), R2((size_t)n), lb((size_t)bs), rb((size_t)bs), lc((size_t)bs), rc((size_t)bs);
        double silent = 0;
        for (int i = 0; i < n; i += bs) {
            int m = std::min(bs, n - i);
            b.render(lb.data(), rb.data(), m);
            a.render(L2.data() + i, R2.data() + i, m);
            c.render(lc.data(), rc.data(), m);
            for (int k = 0; k < m; k++) silent = std::fmax(silent, std::fabs(lc[(size_t)k]) + std::fabs(rc[(size_t)k]));
        }
        double diff = 0;
        for (int i = 0; i < n; i++) diff = std::fmax(diff, std::fabs(L1[(size_t)i] - L2[(size_t)i]) + std::fabs(R1[(size_t)i] - R2[(size_t)i]));
        char t[120];
        std::snprintf(t, sizeof t, "A alone = A beside a busy B (max diff %.2e)", diff);
        check(diff == 0.0, t);
        std::snprintf(t, sizeof t, "an instance without notes stays silent (peak %.2e)", silent);
        check(silent < 1e-6, t);
    }

    std::printf("no crackle\n");
    {
        /* the sharpest step against the sound's own (the second difference, over its neighbourhood's level) */
        auto spikes = [](const std::vector<float> &x, size_t a, size_t b) {
            std::vector<double> d(x.size(), 0.0), c(x.size() + 1, 0.0);
            for (size_t i = 2; i < x.size(); i++) d[i] = x[i] - 2 * x[i - 1] + x[i - 2];
            for (size_t i = 0; i < x.size(); i++) c[i + 1] = c[i] + d[i] * d[i];
            double m = 0;
            const size_t W = 441, G = 16;
            for (size_t i = std::max(a, W); i < b && i + W < x.size(); i++) {
                double e = (c[i + W] - c[i + G]) + (c[i - G] - c[i - W]);
                m = std::max(m, std::fabs(d[i]) / std::sqrt(e / (2.0 * (W - G)) + 1e-12));
            }
            return m;
        };
        for (int mode = 0; mode < 2; mode++) {
            FikhEngine e;
            float p[FK_NP];
            defaults(2, p);
            e.setSampleRate(44100.0);
            e.params(p); e.algo(2); e.hold(true); e.noteOn(43, 100);
            const int n = 44100 * 3, bs = 128;
            std::vector<float> L((size_t)n), R((size_t)n);
            int seed = FK_ALGOS[2].init[P_SEED], k = 0;
            const int seq[] = { 4, 12, 2, 20, 21, 2 };
            for (int i = 0; i < n; i += bs) {
                int t = i / bs;
                if (i >= 44100 && mode == 0 && t % 17 == 0) { seed = (seed + 1) % 128; p[P_SEED] = (float)seed / 127.0f; e.params(p); }
                if (i >= 44100 && mode == 1 && t % 60 == 0) { int a = seq[k++ % 6]; defaults(a, p); e.params(p); e.algo(a); }
                e.render(L.data() + i, R.data() + i, std::min(bs, n - i));
            }
            double before = spikes(L, 22050, 44100), during = spikes(L, 44100, (size_t)n);
            if (mode == 1) {                      /* each change against the sound that follows it */
                const size_t per = 60 * 128;
                during = 0; before = 3.0;
                for (size_t ev = ((44100 + per - 1) / per) * per; ev + per < (size_t)n; ev += per) {
                    double nk = spikes(L, ev, ev + 3000), rk = std::max(3.0, spikes(L, ev + 3000, ev + per));
                    if (getenv("FK_VERBOSE")) std::printf("      change at %zu: %.1f / %.1f\n", ev, nk, rk);
                    if (nk / rk > during / before) { during = nk; before = rk; }
                }
            }
            char t[160];
            std::snprintf(t, sizeof t, "%s while it sounds: sharpest step %.1f (the sound's own %.1f)",
                          mode == 0 ? "SEED turned" : "the algorithm changed", during, before);
            check(during < std::max(before, 3.0) * (mode == 0 ? 2.5 : 4.0), t);
        }
    }

    std::printf("the LFOs\n");
    {
        std::vector<float> A, B, Bl, Br;
        { FikhEngine e; play(e, 2, 44100.0, 2.0, A, Bl); }
        FikhEngine e;
        FikhEngine::Lfo L;
        L.hz = 2.0f; L.shape = FikhEngine::SINE; L.depth = 0.8f; L.dest = P_MORPH;
        e.setLfo(0, L);
        play(e, 2, 44100.0, 2.0, B, Br);
        double diff = 0, peak = 0; bool bad = false;
        for (size_t i = 0; i < A.size(); i++) { diff = std::max(diff, (double)std::fabs(A[i] - B[i])); if (!std::isfinite(B[i])) bad = true; peak = std::max(peak, (double)std::fabs(B[i])); }
        char t[120];
        std::snprintf(t, sizeof t, "LFO 1 on MORPH moves the sound (max diff %.3f), stays sane (peak %.2f)", diff, peak);
        check(diff > 0.05 && !bad && peak < 1.25, t);
        float lo = 1, hi = -1;
        for (int i = 0; i < 2000; i++) { float l[64], r[64]; e.render(l, r, 64); lo = std::min(lo, e.lfoOut[0]); hi = std::max(hi, e.lfoOut[0]); }
        std::snprintf(t, sizeof t, "it swings (%.2f .. %.2f) and shows its offset on MORPH", lo, hi);
        check(lo < -0.8f && hi > 0.8f && std::fabs(e.modNow[P_MORPH]) > 0.0f, t);
        /* synced to the host: a 1/4 LFO at 120 BPM follows the song position */
        FikhEngine s;
        FikhEngine::Lfo Q; Q.sync = true; Q.beats = 1.0f; Q.shape = FikhEngine::RAMP; Q.depth = 0.5f; Q.dest = P_FIELD;
        s.setLfo(0, Q);
        double beat = 10.0;
        float l[64], r[64];
        for (int i = 0; i < 40; i++) { s.transport(120.0, beat, true); s.render(l, r, 64); beat += 64.0 / 44100.0 * 2.0; }
        double ph = beat - std::floor(beat);
        std::snprintf(t, sizeof t, "synced: a 1/4 ramp follows the song position (%.2f, expected %.2f)", s.lfoOut[0], 2.0 * ph - 1.0);
        check(std::fabs(s.lfoOut[0] - (float)(2.0 * ph - 1.0)) < 0.12f, t);
    }

    std::printf("the sample rate\n");
    for (int a : {0, 4, 13}) {
        std::vector<float> L, R;
        double r44, r48, r96, pk; bool bad;
        { FikhEngine e; play(e, a, 44100.0, 2.0, L, R); stats(L, R, r44, pk, bad); }
        { FikhEngine e; play(e, a, 48000.0, 2.0, L, R); stats(L, R, r48, pk, bad); }
        { FikhEngine e; play(e, a, 96000.0, 2.0, L, R); stats(L, R, r96, pk, bad); }
        char t[160];
        std::snprintf(t, sizeof t, "%s: rms 44.1k %.3f, 48k %.3f, 96k %.3f", FK_ALGOS[a].name, r44, r48, r96);
        check(std::fabs(r48 / r44 - 1.0) < 0.25 && std::fabs(r96 / r44 - 1.0) < 0.25, t);
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    /* crackle and NaN check (as pluginval does): every parameter at random, all algorithms, automation; a NaN fails */
    std::printf("fuzz and clicks\n");
    {
        uint32_t seed = 0x1234567u;
        auto rnd01 = [&seed]() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; };
        int nanAt = -1;
        float L[64], R[64], p[FK_NP];
        for (int it = 0; it < 60; it++) {
            FikhEngine e;
            int a = it % FK_NALGO;
            defaults(a, p);
            if (it >= FK_NALGO)
                for (int i = 0; i < FK_NP; i++) p[i] = rnd01();
            e.setSampleRate(48000.0);
            e.params(p);
            e.algo(a);
            e.hold(true);
            e.noteOn(43, 100);
            for (int b = 0; b < 48000 / 64; b++) {
                if (b > 100 && (b % 4) == 0) { p[(int)(rnd01() * FK_NP) % FK_NP] = rnd01(); e.params(p); }
                e.render(L, R, 64);
                for (int i = 0; i < 64; i++)
                    if ((!std::isfinite(L[i]) || !std::isfinite(R[i])) && nanAt < 0) nanAt = it;
            }
        }
        check(nanAt < 0, "fuzz: no NaN or infinity with every parameter at random");
    }
    /* clicks: a knob jumped while a note sounds (MORPH, the FX MIX in and out, the VERB in and out). Measured as the
       hiss of the change (the 2nd difference's energy in 1.3 ms windows) in its first 15 ms against the sound's usual
       (the brighter of before and after, or a quarter of its loudest burst before) - a click stands out */
    {
        struct Ev { const char *what; int p; float from, to; };
        const Ev evs[] = {{"MORPH", P_MORPH, 0.0f, 1.0f}, {"FX MIX IN", P_MIX, 0.0f, 0.8f}, {"FX MIX OUT", P_MIX, 0.8f, 0.0f},
                          {"VERB IN", P_VMIX, 0.0f, 0.8f}, {"VERB OUT", P_VMIX, 0.8f, 0.0f}, {"WARP", P_WARP, 0.0f, 1.0f}};
        float worst = 0.0f;
        const char *worstWhat = "";
        for (const auto &ev : evs) {
            FikhEngine e;
            float p[FK_NP];
            defaults(0, p);
            p[ev.p] = ev.from;
            e.setSampleRate(48000.0);
            e.params(p);
            e.algo(0);
            e.hold(true);
            e.noteOn(43, 100);
            std::vector<float> L(48000), R(48000);
            const int W = 64;
            auto hf = [&](int w) { double s = 0; for (int i = w * W + 2; i < (w + 1) * W; i++) { float a = L[i] - 2 * L[i - 1] + L[i - 2], b = R[i] - 2 * R[i - 1] + R[i - 2]; s += a * a + b * b; } return s; };
            for (int k = 0; k < 24000; k += 128) e.render(L.data(), R.data(), 128);
            e.render(L.data(), R.data(), 1777);
            std::vector<double> before;
            for (int w = 0; w < 1777 / W; w++) before.push_back(hf(w));
            double bmax = *std::max_element(before.begin(), before.end());
            std::nth_element(before.begin(), before.begin() + before.size() / 2, before.end());
            p[ev.p] = ev.to;
            e.params(p);
            e.render(L.data(), R.data(), 4800);
            double burst = 0;
            for (int w = 0; w < 720 / W + 1; w++) burst = std::max(burst, hf(w));
            std::vector<double> later;
            for (int w = 1440 / W; w < 3840 / W; w++) later.push_back(hf(w));
            std::nth_element(later.begin(), later.begin() + later.size() / 2, later.end());
            double usual = std::max({later[later.size() / 2], before[before.size() / 2], bmax / 4}) + 1e-9;
            float ratio = (float)(burst / usual);
            std::printf("  click %-12s %.1f x\n", ev.what, ratio);
            if (ratio > worst) { worst = ratio; worstWhat = ev.what; }
        }
        char t[160];
        std::snprintf(t, sizeof t, "no click: worst %s %.1f x the sound's usual hiss", worstWhat, worst);
        check(worst < 20.0f, t);
    }
    return fails ? 1 : 0;
}

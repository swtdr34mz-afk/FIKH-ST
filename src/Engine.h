/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* The FIKH-S sound core (dsp/, the same code as the FM-1 mod) for one plugin instance.
 *
 * The core was written for a device: one state, at 44.1 kHz. Here every instance keeps its own state and its own
 * buffers; while it renders, its state is brought in (one instance at a time, a short lock), then put away. At any
 * other sample rate the 44.1 kHz output is resampled (a windowed sinc); at 44.1 kHz it is the core's own samples. */
#pragma once
#include <vector>
#include <mutex>
#include "fikh_core.h"

class FikhEngine
{
public:
    FikhEngine();
    ~FikhEngine();

    void setSampleRate(double sr);
    void reset();                                    /* silence: the buffers emptied, the notes off */

    /* between blocks (the audio thread) */
    void params(const float p[FK_NP]);              /* 0..1 each */
    void algo(int a);                                /* 0..21 */
    void noteOn(int note, int vel);
    void noteOff(int note);
    void bend(float semis);
    void hold(bool on);
    void freeze(bool on);
    void allOff();

    /* the four LFOs (each a value per parameter added after the engine's smoothing, so fast ones arrive): their
       settings, the host's tempo for the synced ones */
    static constexpr int NLFO = 4;
    enum Shape { SINE, TRI, SAW, RAMP, SQUARE, SH, DRIFT, NSHAPE };
    struct Lfo {
        float hz = 1.0f;                 /* free running */
        float beats = 1.0f;              /* synced: one cycle in beats */
        bool sync = false;
        int shape = SINE;
        float depth = 0.0f;              /* -1..1: of the parameter's whole range */
        int dest = -1;                   /* the parameter (FK_PARAMS index), -1 none */
    };
    void setLfo(int k, const Lfo &l) { lfos[k] = l; }
    void transport(double bpm, double ppq, bool playing);
    float lfoOut[NLFO] = {};             /* (the panel: each LFO's value, -1..1) */
    float modNow[FK_NP] = {};            /* (the panel: the offset on each parameter) */

    /* n samples at the host's rate; the commands above, given before, are applied first */
    void render(float *l, float *r, int n);

    /* for the panel, taken while rendering */
    float meter[2] = {0, 0};
    bool clipped = false;
    float level = 0, env = 0;
    int note = -1;
    int curAlgo = 0;

private:
    struct Cmd { int kind; int a; float f; };
    std::vector<Cmd> cmds;
    std::vector<unsigned char> state;
    std::vector<int16_t> dl0, dl1, rv, sh;
    std::vector<float> ch0, ch1, ap, cb[4], wt, sn, rva;
    float p[FK_NP];
    bool pFresh = false;

    double rate = 44100.0, step = 1.0, pos = 0.0;  /* the read position in the core's samples */
    static constexpr int TAPS = 8;                   /* (each side) */
    static constexpr int RING = 512;
    float ringL[RING] = {}, ringR[RING] = {};
    long long made = 0;                              /* core samples made so far */
    std::vector<float> kernel;                       /* the sinc, tabulated */
    float cutoff = 1.0f;

    void produce(int n);                             /* (state loaded) n core samples into the ring */
    void tickLfos(int n);                            /* (state loaded) the LFOs on by n core samples, into the core */
    Lfo lfos[NLFO];
    double lph[NLFO] = {}, ppqNow = 0.0, tbpm = 120.0;
    bool tplaying = false, modded = false;
    float shv[NLFO][2] = {}, lsm[NLFO] = {};
    unsigned int lrng = 0x1234567u;
    void apply();                                    /* (state loaded) the commands */
    static std::mutex &coreLock();
};

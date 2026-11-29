/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* Changing the algorithm while it sounds, as in a DAW: the audio runs on its own thread, the panel's thread flips the
 * algorithm (and turns SEED) in between. No crackle: no spike at a change above the sounds' own.
 *   fkst_race_test                                                                                              */
#include "../../src/PluginProcessor.h"
#include <cstdio>
#include <thread>
#include <atomic>
#include <cmath>
#include <mutex>

static size_t spikeAt = 0;
static double spikes(const std::vector<float> &x, size_t a, size_t b)
{
    std::vector<double> d(x.size(), 0.0), c(x.size() + 1, 0.0);
    for (size_t i = 2; i < x.size(); i++) d[i] = x[i] - 2 * x[i - 1] + x[i - 2];
    for (size_t i = 0; i < x.size(); i++) c[i + 1] = c[i] + d[i] * d[i];
    double m = 0;
    const size_t W = 441, G = 16;
    for (size_t i = std::max(a, W); i < b && i + W < x.size(); i++) {
        double e = (c[i + W] - c[i + G]) + (c[i - G] - c[i - W]);
        double v = std::fabs(d[i]) / std::sqrt(e / (2.0 * (W - G)) + 1e-12);
        if (v > m) { m = v; spikeAt = i; }
    }
    return m;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    int fails = 0;
    for (int run = 0; run < 2; run++) {
        FkProcessor proc;
        proc.prepareToPlay(44100.0, 128);
        proc.param(FkProcessor::X_HOLD)->setValueNotifyingHost(1.0f);
        proc.selectAlgo(2);                     /* (smooth ones: a crackle would stand out of them) */
        std::vector<float> out;
        std::mutex om;
        std::atomic<bool> stop{ false };
        std::vector<size_t> events;
        std::thread audio([&] {
            juce::AudioBuffer<float> buf(2, 128);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 43, (juce::uint8)100), 0);
            while (!stop) {
                proc.processBlock(buf, midi);
                midi.clear();
                { std::lock_guard<std::mutex> l(om); out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + 128); }
                std::this_thread::sleep_for(std::chrono::microseconds(700));
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        size_t steadyEnd;
        { std::lock_guard<std::mutex> l(om); steadyEnd = out.size(); }
        const int seq[] = { 4, 12, 2, 20, 6, 21, 4, 2 };
        for (int k = 0; k < 8; k++) {
            { std::lock_guard<std::mutex> l(om); events.push_back(out.size()); }
            if (run == 0) proc.selectAlgo(seq[k]);
            else proc.setNorm(P_SEED, (float)((k * 37) % 128) / 127.0f);
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
        }
        stop = true;
        audio.join();
        /* each change: the sharpest step right after it, against the sharpest of the sound that follows it (a crackle
           stood 10 to 70 times above it; a clean change is about level) */
        double near = 0, rest = 0, worst = 0;
        (void)steadyEnd;
        for (size_t k = 0; k < events.size(); k++) {
            size_t e = events[k], next = k + 1 < events.size() ? events[k + 1] : out.size();
            double nk = spikes(out, e, std::min(next, e + 3000));
            size_t at = spikeAt;
            double rk = next > e + 3000 ? spikes(out, e + 3000, next) : 3.0;
            if (getenv("FK_VERBOSE")) std::printf("    event %zu: near %.1f (at +%zu, |x| %.3f) rest %.1f\n", k, nk, at - e, std::fabs(out[at]), rk);
            if (nk / std::max(rk, 3.0) > worst) { worst = nk / std::max(rk, 3.0); near = nk; rest = rk; }
        }
        bool ok = worst < 3.0;
        std::printf("  [%s] %s: at the changes %.1f, the sounds themselves %.1f\n", ok ? " ok " : "FAIL",
                    run == 0 ? "flipping the algorithm while it sounds" : "turning SEED while it sounds", near, rest);
        if (!ok) fails++;
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}

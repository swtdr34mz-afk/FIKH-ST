/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* FIKH-ST as a plugin (VST3; AU on the Mac; LV2 on Linux) and a standalone app: the FIKH-S engine (the FM-1 mod's
 * own sound core), its controls as the host's parameters, each algorithm keeping its own knob positions (as on the
 * FM-1), eight snapshots, DICE and INIT, MIDI in. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "SwtdRemote.h"

class FkProcessor : public juce::AudioProcessor, private juce::AsyncUpdater, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    FkProcessor();
    ~FkProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FIKH-ST"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    /* the host's programs: the 22 algorithms as they start */
    int getNumPrograms() override { return FK_NALGO; }
    int getCurrentProgram() override { return shownAlgo; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the parameters: the engine's FK_NP (index i: WARP .. STRETCH), then ALGO, HOLD, FREEZE, TIME GLOBAL */
    enum { X_ALGO = FK_NP, X_HOLD, X_FREEZE, X_TGLOBAL, X_LFO, NPARAMS = X_LFO + 4 * 5 };
    /* the four LFOs: per LFO its RATE, DEPTH, SHAPE, DEST, SYNC */
    enum { L_RATE, L_DEPTH, L_SHAPE, L_DEST, L_SYNC, L_N };
    static int lfoParam(int k, int what) { return X_LFO + k * L_N + what; }
    static const juce::StringArray &shapeNames();
    static const juce::StringArray &destNames();    /* OFF, then the targets */
    static int destParam(int choice);                /* the target's parameter, -1 OFF */
    static const juce::StringArray &syncNames();
    static float syncBeats(int choice);
    juce::String paramText(int i) const;             /* a parameter's value as the panel shows it */
    std::atomic<float> lfoNow[4]{};                  /* (the panel: each LFO's value) */
    std::atomic<float> modNow[FK_NP]{};              /* (the panel: the LFOs' offset on each parameter) */
    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i);
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float norm(int i) const { return params[(size_t)i]->getValue(); }          /* 0..1 */
    void setNorm(int i, float v);                                              /* (message thread) as a gesture */
    int algo() const;                                                          /* 0..21 */
    static juce::String valueText(int i, float norm, int algo);

    /* the panel's actions (message thread) */
    void selectAlgo(int a);                  /* its own knob positions come with it */
    void dice(bool deep);                    /* new SEED and SCAN (deep: MORPH, FUSE, FORM, TIME too) */
    void factory();                          /* the algorithm back to how it starts */
    static constexpr int NSNAP = 8;
    void storeSnap(int s);
    void recallSnap(int s);
    bool snapUsed(int s) const { return snaps[(size_t)s].used; }
    int lastSnap = -1;
    std::atomic<int> panicRequest{0};

    std::atomic<float> uiScale{-1.0f};       /* the window's size, saved with the project; -1: never set */
    static float lastScale();
    static void rememberScale(float s);
    juce::MidiKeyboardState keyboardState;

    /* for the panel (written each block) */
    std::atomic<float> meterL{0}, meterR{0}, level{0}, env{0};
    std::atomic<int> note{-1}, clip{0}, soundingAlgo{0};
    std::atomic<float> cc1{0}, cc74{0};      /* the mod wheel on MORPH, CC 74 on FIELD: around the knob */
    static constexpr int SCOPE = 2048;
    float scope[SCOPE] = {};
    std::atomic<int> scopeW{0};

private:
    FikhEngine engine;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[FK_NP];
    int sentAlgo = -1, sentHold = -1, sentFreeze = -1;
    float sentCc1 = -1, sentCc74 = -1;
    std::atomic<int> shownAlgo{0};           /* the algorithm whose knob positions the parameters hold */
    std::array<std::array<float, FK_NPA>, FK_NALGO> slots{};
    struct Snap { bool used = false; int algo = 0; std::array<float, FK_NP> v{}; };
    std::array<Snap, NSNAP> snaps{};
    juce::CriticalSection lock;
    bool restoring = false;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void handleAsyncUpdate() override;       /* the algorithm changed (automation, a program): its knobs */
    void loadSlot(int a);
    void saveSlot(int a);
    float engineValue(int i) const;          /* the parameter as the engine takes it (0..1) */
    float withMidi(int i, float v) const;    /* the mod wheel on MORPH, CC 74 on FIELD */

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"FIKH-ST", juce::Colour(0xffff2a2a), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FkProcessor)
};

/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "PluginEditor.h"
#include <cmath>
#include "SwtdFolder.h"

/* ------------------------------------------------------------------------------- parameters --- */
juce::String FkProcessor::paramId(int i)
{
    static const char *const IDS[X_LFO] = {
        "warp", "span", "morph", "fuse", "mix", "feed", "form", "time", "field", "cell", "attack", "release",
        "glide", "drift", "width", "level", "seed", "scan",
        "vmix", "vdecay", "vx", "vfilter", "vmode", "vdepth", "vrate", "vstretch",
        "algo", "hold", "freeze", "timeglobal" };
    if (i >= X_LFO) {
        static const char *const W[L_N] = { "rate", "depth", "shape", "dest", "sync" };
        return "lfo" + juce::String((i - X_LFO) / L_N + 1) + W[(i - X_LFO) % L_N];
    }
    return IDS[i];
}

static float initNorm(int a, int i)
{
    return i < FK_NPA ? (float)FK_ALGOS[a].init[i] / 127.0f : (float)FK_VERB_INIT[i - FK_NPA] / 127.0f;
}

/* the value as the panel and the host show it */
juce::String FkProcessor::valueText(int i, float u, int algo)
{
    if (i == X_ALGO) {
        int a = juce::jlimit(0, FK_NALGO - 1, (int)std::lround(u * (FK_NALGO - 1)));
        return juce::String(a + 1) + " " + FK_ALGOS[a].name;
    }
    if (i >= FK_NP) return u > 0.5f ? "ON" : "OFF";
    if (i == P_SEED) return "#" + juce::String((int)std::lround(u * 127.0f)).paddedLeft('0', 3);
    if (i == P_VMODE) return FK_VMODE_NAME[juce::jlimit(0, 4, (int)std::lround(u * 4.0f))];
    char t[40];
    fk_value_text_a(i, juce::jlimit(0, 127, (int)std::lround(u * 127.0f)), algo, t);
    if (t[0] == 0) return juce::String((int)std::lround(u * 100.0f)) + "%";
    return t;
}

/* ------------------------------------------------------------------------------------ LFOs --- */
const juce::StringArray &FkProcessor::shapeNames()
{
    static const juce::StringArray n{ "SINE", "TRIANGLE", "SAW", "RAMP", "SQUARE", "S&H", "DRIFT" };
    return n;
}
static std::vector<int> &destList()
{
    static std::vector<int> v = [] {
        std::vector<int> d;
        for (int i = 0; i < FK_NP; i++)
            if (i != P_VMODE) d.push_back(i);
        return d;
    }();
    return v;
}
const juce::StringArray &FkProcessor::destNames()
{
    static const juce::StringArray n = [] {
        juce::StringArray a{ "OFF" };
        for (int i : destList()) a.add(i >= FK_NPA ? "VERB " + juce::String(FK_PARAMS[i].name) : juce::String(FK_PARAMS[i].name));
        return a;
    }();
    return n;
}
int FkProcessor::destParam(int c) { return c <= 0 || c > (int)destList().size() ? -1 : destList()[(size_t)c - 1]; }
const juce::StringArray &FkProcessor::syncNames()
{
    static const juce::StringArray n{ "16 BARS", "8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/32" };
    return n;
}
float FkProcessor::syncBeats(int c)
{
    static const float b[] = { 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 0.125f };
    return b[juce::jlimit(0, 11, c)];
}
static float lfoHz(float u) { return 0.02f * std::pow(2.0f, u * 10.0f); }   /* 0.02 .. 20 Hz */
static juce::String hzText(float hz)
{
    return hz < 1.0f ? juce::String(hz, 2) + " HZ" : hz < 10.0f ? juce::String(hz, 1) + " HZ" : juce::String((int)std::lround(hz)) + " HZ";
}

juce::String FkProcessor::paramText(int i) const
{
    if (i >= X_LFO) {
        int k = (i - X_LFO) / L_N, w = (i - X_LFO) % L_N;
        float u = norm(i);
        if (w == L_RATE) {
            if (norm(lfoParam(k, L_SYNC)) > 0.5f) return syncNames()[juce::jlimit(0, 11, (int)std::lround(u * 11.0f))];
            return hzText(lfoHz(u));
        }
        if (w == L_DEPTH) { int d = (int)std::lround((u * 2.0f - 1.0f) * 100.0f); return (d > 0 ? "+" : "") + juce::String(d) + "%"; }
        return param(i)->getCurrentValueAsText().toUpperCase();
    }
    return valueText(i, norm(i), algo());
}

juce::AudioProcessorValueTreeState::ParameterLayout FkProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < FK_NP; i++) {
        juce::ParameterID id{ paramId(i), 1 };
        juce::String name = FK_PARAMS[i].name;
        if (i >= FK_NPA) name = "VERB " + name;
        if (i == P_SEED)
            layout.add(std::make_unique<juce::AudioParameterInt>(id, name, 0, 127, (int)FK_ALGOS[0].init[P_SEED],
                juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return "#" + juce::String(v).paddedLeft('0', 3); })));
        else if (i == P_VMODE)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray{ "DREAM", "DARK", "RISE", "LIGHT", "RAIN" }, fk_vmode_of(FK_VERB_INIT[P_VMODE - FK_NPA])));
        else
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, name, juce::NormalisableRange<float>(0.0f, 1.0f), initNorm(0, i),
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return valueText(i, v, 0); })));
    }
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "algo", 1 }, "ALGO", 1, FK_NALGO, 1,
        juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) {
            return juce::String(v) + " " + FK_ALGOS[juce::jlimit(1, FK_NALGO, v) - 1].name; })));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "hold", 1 }, "HOLD", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "freeze", 1 }, "FREEZE", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "timeglobal", 1 }, "TIME GLOBAL", false));
    for (int k = 0; k < 4; k++) {
        juce::String n = "LFO " + juce::String(k + 1) + " ";
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ paramId(lfoParam(k, L_RATE)), 1 }, n + "RATE",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.55f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return hzText(lfoHz(v)); })));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ paramId(lfoParam(k, L_DEPTH)), 1 }, n + "DEPTH",
            juce::NormalisableRange<float>(0.0f, 1.0f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) {
                int d = (int)std::lround((v * 2.0f - 1.0f) * 100.0f); return (d > 0 ? "+" : "") + juce::String(d) + "%"; })));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ paramId(lfoParam(k, L_SHAPE)), 1 }, n + "SHAPE", shapeNames(), 0));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ paramId(lfoParam(k, L_DEST)), 1 }, n + "DEST", destNames(), 0));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ paramId(lfoParam(k, L_SYNC)), 1 }, n + "SYNC", false));
    }
    return layout;
}

FkProcessor::FkProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "FIKHST", createLayout())
{
    for (int i = 0; i < NPARAMS; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    }
    for (int i = 0; i < FK_NP; i++) sent[i] = -1.0f;
    for (int a = 0; a < FK_NALGO; a++)
        for (int i = 0; i < FK_NPA; i++) slots[(size_t)a][(size_t)i] = initNorm(a, i);
    uiScale.store(lastScale());
    setupRemote();
}

/* the phone remote: the sixteen knobs of HOME, FX, FIELD and EDIT, the reverb, HOLD and FREEZE, ALL OFF and the
 * algorithms (< >: the host's programs) */
void FkProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label] : {std::pair{"warp", "Warp"}, {"span", "Span"}, {"morph", "Morph"}, {"fuse", "Fuse"}})
        remote.addParam(id, label, "HOME");
    for (auto [id, label] : {std::pair{"mix", "Mix"}, {"feed", "Feed"}, {"form", "Form"}, {"time", "Time"}})
        remote.addParam(id, label, "FX");
    for (auto [id, label] : {std::pair{"field", "Field"}, {"cell", "Cell"}, {"attack", "Attack"}, {"release", "Release"}})
        remote.addParam(id, label, "FIELD");
    for (auto [id, label] : {std::pair{"glide", "Glide"}, {"drift", "Drift"}, {"width", "Width"}, {"level", "Level"}})
        remote.addParam(id, label, "EDIT");
    for (auto [id, label] : {std::pair{"vmix", "Verb Mix"}, {"vdecay", "Decay"}, {"vx", "X"}, {"vfilter", "Filter"}})
        remote.addParam(id, label, "VERB");
    remote.addParam("hold", "Hold", "VERB", K::toggle);
    remote.addParam("freeze", "Freeze", "VERB", K::toggle);
    remote.addAction("alloff", "All Off", "VERB", [this] { panicRequest = 1; }, K::pad);
    remote.start();
}


FkProcessor::~FkProcessor() { cancelPendingUpdate(); }

static juce::File settingsFile()
{
    return swtd::folder::of("FIKH-ST").getChildFile("settings.xml");
}
float FkProcessor::lastScale()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        if (xml->hasAttribute("uiScale"))
            return (float)juce::jlimit(0.4, 1.5, xml->getDoubleAttribute("uiScale"));
    return -1.0f;                        /* (never set: the editor makes it as large as the screen allows) */
}
void FkProcessor::rememberScale(float s)
{
    juce::XmlElement xml("FKSTSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("uiScale", (double)juce::jlimit(0.4f, 1.5f, s));
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

bool FkProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() ||
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

int FkProcessor::algo() const
{
    return juce::jlimit(0, FK_NALGO - 1, (int)std::lround(raw[(size_t)X_ALGO]->load()) - 1);
}

float FkProcessor::engineValue(int i) const
{
    float v = raw[(size_t)i]->load();
    if (i == P_SEED) return juce::jlimit(0.0f, 127.0f, v) / 127.0f;
    if (i == P_VMODE) return (float)((int)v * 128 / 5 + 12) / 127.0f;     /* (the middle of the mode's range) */
    return withMidi(i, v);
}

float FkProcessor::withMidi(int i, float v) const
{
    if (i == P_MORPH) v += cc1.load() * (1.0f - v);                       /* the mod wheel: up from the knob */
    if (i == P_FIELD) v += cc74.load() * 0.5f;                            /* CC 74: around the knob */
    return juce::jlimit(0.0f, 1.0f, v);
}

void FkProcessor::prepareToPlay(double sampleRate, int)
{
    engine.setSampleRate(sampleRate);
    for (int i = 0; i < FK_NP; i++) sent[i] = -1.0f;
    sentAlgo = sentHold = sentFreeze = -1;
    keyboardState.reset();
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void FkProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, false))
        return;
    if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), juce::jmax(1, (int)m.getVelocity()));
    else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
    else if (m.isPitchWheel()) engine.bend((float)(m.getPitchWheelValue() - 8192) * (2.0f / 8192.0f));
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) cc1.store((float)v / 127.0f);
        else if (cc == 74) cc74.store(juce::jlimit(-1.0f, 1.0f, (float)(v - 64) / 63.0f));
        else if (cc == 120 || cc == 123) engine.allOff();
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allOff();
}

void FkProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    auto sendAll = [this]() {
        float p[FK_NP];
        bool ch = false;
        /* the algorithm changed by the host (automation, a program) and its knobs not yet on the panel: its own knob
           positions go to the engine at once, with the change (never the old algorithm's to the new one, or the new
           one's to the old: a SEED of the wrong algorithm crackled) */
        const int a0 = algo(), shown = shownAlgo.load();
        const bool tglobal = raw[(size_t)X_TGLOBAL]->load() > 0.5f;
        for (int i = 0; i < FK_NP; i++) {
            p[i] = (a0 != shown && i < FK_NPA && !(i == P_TIME && tglobal)) ? withMidi(i, slots[(size_t)a0][(size_t)i]) : engineValue(i);
            if (p[i] != sent[i]) { sent[i] = p[i]; ch = true; }
        }
        if (ch) engine.params(p);
        int a = algo();
        if (a != sentAlgo) {
            engine.algo(a);
            sentAlgo = a;
            if (a != shownAlgo) triggerAsyncUpdate();
        }
        int h = raw[(size_t)X_HOLD]->load() > 0.5f ? 1 : 0, f = raw[(size_t)X_FREEZE]->load() > 0.5f ? 1 : 0;
        if (h != sentHold) { engine.hold(h != 0); sentHold = h; }
        if (f != sentFreeze) { engine.freeze(f != 0); sentFreeze = f; }
    };
    sendAll();
    if (panicRequest.exchange(0)) engine.allOff();
    for (int k = 0; k < 4; k++) {
        FikhEngine::Lfo L;
        float ru = raw[(size_t)lfoParam(k, L_RATE)]->load();
        L.sync = raw[(size_t)lfoParam(k, L_SYNC)]->load() > 0.5f;
        L.hz = lfoHz(ru);
        L.beats = syncBeats((int)std::lround(ru * 11.0f));
        L.shape = juce::jlimit(0, (int)FikhEngine::NSHAPE - 1, (int)std::lround(raw[(size_t)lfoParam(k, L_SHAPE)]->load()));
        float d = raw[(size_t)lfoParam(k, L_DEPTH)]->load() * 2.0f - 1.0f;
        L.depth = std::abs(d) < 0.01f ? 0.0f : d;
        L.dest = destParam((int)std::lround(raw[(size_t)lfoParam(k, L_DEST)]->load()));
        engine.setLfo(k, L);
    }
    {
        double bpm = 0.0, ppq = 0.0;
        bool playing = false;
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
        engine.transport(bpm, ppq, playing);
    }

    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    std::vector<float> tmp;
    if (!r) { tmp.resize((size_t)n); r = tmp.data(); }
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { engine.render(l + pos, r + pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
        sendAll();                                   /* (the wheel and CC 74 move MORPH and FIELD at once) */
    }
    if (pos < n) engine.render(l + pos, r + pos, n - pos);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);

    meterL.store(engine.meter[0]);
    meterR.store(engine.meter[1]);
    if (engine.clipped) clip.store(1);
    level.store(engine.level);
    env.store(engine.env);
    note.store(engine.note);
    soundingAlgo.store(engine.curAlgo);
    for (int k = 0; k < 4; k++) lfoNow[k].store(engine.lfoOut[k]);
    for (int i = 0; i < FK_NP; i++) modNow[i].store(engine.modNow[i]);
    int w = scopeW.load();
    for (int i = 0; i < n; i++) { scope[w] = 0.5f * (l[i] + r[i]); w = (w + 1) & (SCOPE - 1); }
    scopeW.store(w);
}

/* ------------------------------------------------------------------- the panel's actions --- */
void FkProcessor::setNorm(int i, float v)
{
    auto *p = params[(size_t)i];
    swtd::gestureBegin(p);
    p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v));
    swtd::gestureEnd(p);
}

void FkProcessor::saveSlot(int a)
{
    for (int i = 0; i < FK_NPA; i++) slots[(size_t)a][(size_t)i] = norm(i);
}

void FkProcessor::loadSlot(int a)
{
    bool tglobal = raw[(size_t)X_TGLOBAL]->load() > 0.5f;
    for (int i = 0; i < FK_NPA; i++) {
        if (i == P_TIME && tglobal) continue;        /* TIME GLOBAL: one TIME for all, as BASIS/TIME on the module */
        setNorm(i, slots[(size_t)a][(size_t)i]);
    }
}

void FkProcessor::selectAlgo(int a)
{
    a = juce::jlimit(0, FK_NALGO - 1, a);
    if (a == shownAlgo) {
        setNorm(X_ALGO, params[(size_t)X_ALGO]->convertTo0to1((float)(a + 1)));
        return;
    }
    /* the algorithm first, then its knobs: the engine fades the old one out and takes the new knobs with the new one
       (the knobs first reached the old algorithm for a moment: its SEED changed under it and it crackled) */
    saveSlot(shownAlgo);
    setNorm(X_ALGO, params[(size_t)X_ALGO]->convertTo0to1((float)(a + 1)));   /* (the audio takes slots[a] meanwhile) */
    loadSlot(a);
    shownAlgo = a;
}

void FkProcessor::handleAsyncUpdate()
{
    int a = algo();
    if (a == shownAlgo) return;
    saveSlot(shownAlgo);
    loadSlot(a);                             /* (the audio took slots[a] since the change; now the knobs show them) */
    shownAlgo = a;
}

void FkProcessor::dice(bool deep)
{
    auto &rng = juce::Random::getSystemRandom();
    setNorm(P_SEED, (float)rng.nextInt(128) / 127.0f);
    setNorm(P_SCAN, (float)rng.nextInt(128) / 127.0f);
    if (deep) {
        setNorm(P_MORPH, (float)rng.nextInt(128) / 127.0f);
        setNorm(P_FUSE, (float)(24 + rng.nextInt(80)) / 127.0f);
        setNorm(P_FORM, (float)(30 + rng.nextInt(98)) / 127.0f);
        setNorm(P_TIME, (float)(30 + rng.nextInt(90)) / 127.0f);
    }
}

void FkProcessor::factory()
{
    int a = algo();
    for (int i = 0; i < FK_NPA; i++) setNorm(i, initNorm(a, i));
}

void FkProcessor::storeSnap(int s)
{
    if (s < 0 || s >= NSNAP) return;
    auto &sn = snaps[(size_t)s];
    sn.used = true;
    sn.algo = algo();
    for (int i = 0; i < FK_NP; i++) sn.v[(size_t)i] = norm(i);
    lastSnap = s;
}

void FkProcessor::recallSnap(int s)
{
    if (s < 0 || s >= NSNAP || !snaps[(size_t)s].used) return;
    const auto &sn = snaps[(size_t)s];
    if (sn.algo != shownAlgo) saveSlot(shownAlgo);
    for (int i = 0; i < FK_NPA; i++) slots[(size_t)sn.algo][(size_t)i] = sn.v[(size_t)i];
    setNorm(X_ALGO, params[(size_t)X_ALGO]->convertTo0to1((float)(sn.algo + 1)));   /* (the algorithm first, as above) */
    for (int i = 0; i < FK_NP; i++) setNorm(i, sn.v[(size_t)i]);
    shownAlgo = sn.algo;
    lastSnap = s;
}

/* -------------------------------------------------------------------------------- programs --- */
void FkProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= FK_NALGO) return;
    selectAlgo(index);
    factory();
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String FkProcessor::getProgramName(int index)
{
    if (index < 0 || index >= FK_NALGO) return {};
    return juce::String(index + 1).paddedLeft('0', 2) + " " + FK_ALGOS[index].name;
}

/* ----------------------------------------------------------------------------------- state --- */
static juce::String floatsToString(const float *v, int n)
{
    juce::StringArray s;
    for (int i = 0; i < n; i++) s.add(juce::String(v[i], 5));
    return s.joinIntoString(",");
}
static void stringToFloats(const juce::String &t, float *v, int n)
{
    auto s = juce::StringArray::fromTokens(t, ",", "");
    for (int i = 0; i < n && i < s.size(); i++) v[i] = juce::jlimit(0.0f, 1.0f, s[i].getFloatValue());
}

void FkProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("lastSnap", lastSnap);
    saveSlot(shownAlgo);
    auto *sl = xml->createNewChildElement("SLOTS");
    for (int a = 0; a < FK_NALGO; a++)
        sl->createNewChildElement("A")->setAttribute("v", floatsToString(slots[(size_t)a].data(), FK_NPA));
    auto *sn = xml->createNewChildElement("SNAPS");
    for (int s = 0; s < NSNAP; s++) {
        auto *e = sn->createNewChildElement("S");
        e->setAttribute("used", snaps[(size_t)s].used ? 1 : 0);
        e->setAttribute("algo", snaps[(size_t)s].algo);
        e->setAttribute("v", floatsToString(snaps[(size_t)s].v.data(), FK_NP));
    }
    copyXmlToBinary(*xml, dest);
}

void FkProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    {
        double v = xml->getDoubleAttribute("uiScale", (double)lastScale());
        uiScale.store(v > 0.0 ? (float)juce::jlimit(0.4, 1.5, v) : -1.0f);   /* (-1: never set) */
    }
    lastSnap = xml->getIntAttribute("lastSnap", -1);
    if (auto *sl = xml->getChildByName("SLOTS")) {
        int a = 0;
        for (auto *e : sl->getChildIterator())
            if (a < FK_NALGO) stringToFloats(e->getStringAttribute("v"), slots[(size_t)a++].data(), FK_NPA);
    }
    if (auto *sn = xml->getChildByName("SNAPS")) {
        int s = 0;
        for (auto *e : sn->getChildIterator()) {
            if (s >= NSNAP) break;
            auto &x = snaps[(size_t)s++];
            x.used = e->getIntAttribute("used", 0) != 0;
            x.algo = juce::jlimit(0, FK_NALGO - 1, e->getIntAttribute("algo", 0));
            stringToFloats(e->getStringAttribute("v"), x.v.data(), FK_NP);
        }
    }
    xml->deleteAllChildElementsWithTagName("SLOTS");
    xml->deleteAllChildElementsWithTagName("SNAPS");
    auto mlState = juce::ValueTree::fromXml(*xml);
    midiLearn.load(mlState, *this);
    apvts.replaceState(mlState);
    shownAlgo = algo();
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<fk_ui::UiResources> r0;
};

} // namespace

juce::AudioProcessorEditor *FkProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new FkEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new FkProcessor(); }

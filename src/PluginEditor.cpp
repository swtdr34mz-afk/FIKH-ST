/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>

using namespace fk_ui;
using juce::Colour;

const Colour Panel::RED(0xffff2a14), Panel::AMBER(0xffffae1f), Panel::CHROME(0xffdfe3e8), Panel::LABEL(0xffc3c8ce);

namespace {
constexpr float PI = 3.14159265f;
const Colour C_DIM(0xff7d8288), C_ICE(0xff7fe0ff), C_WHITE(0xfff1f2f2);

/* the algorithm and the toggles: BANK 1 and 2 nine each (up/up = 1 .. down/down = 9), BANK 3 on 5, 6, 8, 9 */
const int B3POS[4] = { 4, 5, 7, 8 };
int bankOf(int a) { return a < 9 ? 0 : a < 18 ? 1 : 2; }
int posOf(int a) { return a < 18 ? a % 9 : B3POS[juce::jlimit(0, 3, a - 18)]; }
int algoAt(int bank, int pos)
{
    if (bank < 2) return bank * 9 + pos;
    int best = 0;
    for (int i = 0; i < 4; i++)
        if (std::abs(B3POS[i] - pos) < std::abs(B3POS[best] - pos)) best = i;
    return 18 + best;
}
const char *const PROC_NAME[3] = { "DUNGEON", "REFLEKTA", "DISPERSOR" };
juce::String noteName(int n)
{
    static const char *const N[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (n < 0) return "--";
    return juce::String(N[n % 12]) + juce::String(n / 12 - 1);
}
float initOf(int param, int algo)
{
    if (param < FK_NPA) return (float)FK_ALGOS[algo].init[param] / 127.0f;
    if (param < FK_NP) return (float)FK_VERB_INIT[param - FK_NPA] / 127.0f;
    return 0.0f;
}
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources() { Fonts::release(); fk_art::releaseCaches(); }
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)).withExtraKerningFactor(0.08f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h)).withExtraKerningFactor(0.28f); }
juce::Font Fonts::mono_(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)).withExtraKerningFactor(0.06f); }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, int pr, juce::String l) : label(std::move(l)), param(pr), panel(p) {}
float Control::value() const { return panel.proc.norm(param); }
void Control::setValue(float v)
{
    panel.proc.param(param)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v));
    panel.touched(param);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto menu = host->getContextMenuForParameter(panel.proc.param(param)))
                menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
void Control::begin() { panel.proc.param(param)->beginChangeGesture(); panel.touched(param); }
void Control::end() { panel.proc.param(param)->endChangeGesture(); }
bool Control::changed()
{
    float v = value();
    if (v == drawn) return false;
    drawn = v;
    return true;
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int pr, juce::String l, Size s) : Control(p, pr, std::move(l)), size(s)
{
    bipolar = pr < FK_NP && FK_PARAMS[pr].bip;
    stepped = pr == P_SEED;
    steps = stepped ? 128 : 0;
}

float Knob::diameter() const
{
    switch (size) {
    case SMALL: return 54.0f;
    case MEDIUM: return 80.0f;
    case LARGE: return 122.0f;
    default: return 116.0f;
    }
}

void Knob::paint(juce::Graphics &g)
{
    const float d = diameter(), R = d * 0.5f;
    const float cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f - 2.0f;
    const float v = value();
    const float a = -0.75f * PI + 1.5f * PI * v;
    /* the lamp ring */
    if (size != ENCODER) {
        const int N = size == SMALL ? 15 : size == MEDIUM ? 21 : 27;
        const float rr = R + (size == SMALL ? 8.0f : 10.0f), ds = size == SMALL ? 2.3f : 3.0f;
        for (int i = 0; i < N; i++) {
            float t = (float)i / (float)(N - 1), aa = -0.75f * PI + 1.5f * PI * t;
            bool on = bipolar ? (v >= 0.5f ? (t >= 0.5f - 0.5f / (N - 1) && t <= v + 0.5f / (N - 1))
                                           : (t <= 0.5f + 0.5f / (N - 1) && t >= v - 0.5f / (N - 1)))
                              : t <= v + 0.5f / (N - 1);
            if (bipolar && std::abs(v - 0.5f) < 0.012f) on = i == N / 2;
            float x = cx + std::sin(aa) * rr, y = cy - std::cos(aa) * rr;
            if (on) {
                g.setColour(Panel::RED.withAlpha(0.16f)); g.fillEllipse(x - ds * 2.2f, y - ds * 2.2f, ds * 4.4f, ds * 4.4f);
                g.setColour(Panel::RED); g.fillEllipse(x - ds, y - ds, ds * 2, ds * 2);
                g.setColour(Colour(0xffffd0b8).withAlpha(0.8f)); g.fillEllipse(x - ds * 0.4f, y - ds * 0.5f, ds * 0.8f, ds * 0.7f);
            } else {
                g.setColour(Colour(0xff000000).withAlpha(0.6f)); g.fillEllipse(x - ds - 0.5f, y - ds - 0.5f, ds * 2 + 1, ds * 2 + 1);
                g.setColour(Colour(0xff2a0705)); g.fillEllipse(x - ds, y - ds, ds * 2, ds * 2);
                g.setColour(Colour(0x30ffffff)); g.fillEllipse(x - ds * 0.45f, y - ds * 0.6f, ds * 0.6f, ds * 0.45f);
            }
        }
    }
    /* the pointer: a lit red line on the black cap */
    const float rc = R * 0.76f - std::max(1.4f, d * 0.022f);
    const float sx = std::sin(a), sy = -std::cos(a);
    const float r0 = size == ENCODER ? rc * 0.62f : rc * 0.3f, r1 = rc * 0.9f;
    float w = size == SMALL ? 2.2f : size == MEDIUM ? 3.0f : 3.6f;
    g.setColour(Panel::RED.withAlpha(0.22f));
    g.drawLine(cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1, w * 3.2f);
    g.setColour(Panel::RED);
    g.drawLine(cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1, w);
    g.setColour(Colour(0xffffc9b4).withAlpha(0.85f));
    g.drawLine(cx + sx * (r0 + 1), cy + sy * (r0 + 1), cx + sx * (r1 - 1), cy + sy * (r1 - 1), w * 0.35f);
}

void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float sens = e.mods.isShiftDown() ? 1000.0f : 240.0f;
    if (stepped) sens = e.mods.isShiftDown() ? 128.0f * 8.0f : 128.0f * 3.0f;
    float v = startV - (float)e.getDistanceFromDragStartY() / sens;
    if (stepped) v = std::round(v * (float)(steps - 1)) / (float)(steps - 1);
    setValue(v);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    begin(); setValue(initOf(param, panel.proc.algo())); end();      /* the algorithm's own starting value */
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY == 0) return;
    begin();
    if (stepped) setValue(value() + (wd.deltaY > 0 ? 1.0f : -1.0f) / (float)(steps - 1));
    else setValue(value() + wd.deltaY * 0.05f);
    end();
}

/* ----------------------------------------------------------------------------------- toggle --- */
Toggle::Toggle(Panel &p, bool r) : Control(p, FkProcessor::X_ALGO, r ? "R" : "L"), right(r) {}
int Toggle::position() const
{
    int pos = posOf(panel.proc.algo());
    return right ? pos % 3 : pos / 3;
}
void Toggle::setPosition(int sp)
{
    sp = juce::jlimit(0, 2, sp);
    int a = panel.proc.algo(), pos = posOf(a);
    int l = pos / 3, r = pos % 3;
    if (right) r = sp; else l = sp;
    panel.proc.selectAlgo(algoAt(bankOf(a), l * 3 + r));
    panel.touched(FkProcessor::X_ALGO);
}
void Toggle::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    float t = (float)e.y / (float)getHeight();
    setPosition(t < 0.38f ? 0 : t > 0.62f ? 2 : 1);
}
void Toggle::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY != 0) setPosition(position() + (wd.deltaY > 0 ? -1 : 1));
}

void Toggle::paint(juce::Graphics &g)
{
    const float cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f;
    g.addTransform(juce::AffineTransform::scale((float)getHeight() / 96.0f, (float)getHeight() / 96.0f, cx, cy));
    /* the position marks */
    g.setColour(Colour(0x40ffffff));
    for (int i = 0; i < 3; i++) g.fillRect(cx + 20.0f, cy - 26.0f + 26.0f * (float)i - 0.6f, 6.0f, 1.2f);
    /* the hex nut and the round bushing */
    juce::Path hex;
    for (int i = 0; i < 6; i++) {
        float a = PI / 6.0f + (float)i * PI / 3.0f, x = cx + std::cos(a) * 16.0f, y = cy + std::sin(a) * 16.0f;
        if (i == 0) hex.startNewSubPath(x, y); else hex.lineTo(x, y);
    }
    hex.closeSubPath();
    juce::DropShadow(Colour(0xc0000000), 6, { 0, 3 }).drawForPath(g, hex);
    juce::ColourGradient nut(Colour(0xffe9ecef), cx - 14, cy - 14, Colour(0xff3a3d41), cx + 14, cy + 14, false);
    nut.addColour(0.5, Colour(0xff9aa0a6));
    g.setGradientFill(nut); g.fillPath(hex);
    g.setColour(Colour(0xaa000000)); g.strokePath(hex, juce::PathStrokeType(0.8f));
    juce::ColourGradient bu(Colour(0xff2a2c30), cx - 9, cy - 9, Colour(0xffd0d4d8), cx + 9, cy + 9, false);
    g.setGradientFill(bu); g.fillEllipse(cx - 10, cy - 10, 20, 20);
    g.setColour(Colour(0xff0a0a0b)); g.fillEllipse(cx - 6.5f, cy - 6.5f, 13, 13);
    /* the bat: up, centre (end on) or down */
    int p = position();
    if (p == 1) {
        juce::ColourGradient tip(Colour(0xffffffff), cx - 4, cy - 5, Colour(0xff5b6066), cx + 5, cy + 5, true);
        g.setGradientFill(tip); g.fillEllipse(cx - 7.5f, cy - 7.5f, 15, 15);
        g.setColour(Colour(0x80000000)); g.drawEllipse(cx - 7.5f, cy - 7.5f, 15, 15, 0.8f);
    } else {
        float dir = p == 0 ? -1.0f : 1.0f, len = 34.0f;
        juce::Path bat;
        bat.startNewSubPath(cx - 4.2f, cy);
        bat.lineTo(cx - 6.5f, cy + dir * (len - 6.0f));
        bat.quadraticTo(cx, cy + dir * (len + 2.0f), cx + 6.5f, cy + dir * (len - 6.0f));
        bat.lineTo(cx + 4.2f, cy);
        bat.closeSubPath();
        juce::DropShadow(Colour(0xb0000000), 5, { 2, 4 }).drawForPath(g, bat);
        juce::ColourGradient m(Colour(0xff4b5056), cx - 6, 0, Colour(0xff2b2e32), cx + 6, 0, false);
        m.addColour(0.28, Colour(0xfffafbfc));
        m.addColour(0.5, Colour(0xffa9aeb4));
        m.addColour(0.75, Colour(0xff6c7177));
        g.setGradientFill(m); g.fillPath(bat);
        g.setColour(Colour(0x90000000)); g.strokePath(bat, juce::PathStrokeType(0.7f));
        g.setColour(Colour(0xccffffff));
        g.fillEllipse(cx - 2.5f, cy + dir * (len - 4.5f) - 1.5f, 3.0f, 3.0f);
    }
}

/* ------------------------------------------------------------------------------------ banks --- */
Banks::Banks(Panel &p) : Control(p, FkProcessor::X_ALGO, "BANK") {}
void Banks::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int b = juce::jlimit(0, 2, (int)((float)e.y / (float)getHeight() * 3.0f));
    int a = panel.proc.algo();
    panel.proc.selectAlgo(algoAt(b, posOf(a)));
    panel.touched(FkProcessor::X_ALGO);
}
void Banks::paint(juce::Graphics &g)
{
    int b = bankOf(panel.proc.algo());
    const float cx = (float)getWidth() * 0.5f;
    for (int i = 0; i < 3; i++) {
        float cy = ((float)i + 0.5f) * (float)getHeight() / 3.0f, r = 5.0f;
        g.setColour(Colour(0xff000000)); g.fillEllipse(cx - r - 1.5f, cy - r - 1.5f, 2 * r + 3, 2 * r + 3);
        if (i == b) {
            g.setColour(Panel::RED.withAlpha(0.22f)); g.fillEllipse(cx - r * 2.6f, cy - r * 2.6f, r * 5.2f, r * 5.2f);
            juce::ColourGradient lit(Colour(0xffffd2c0), cx - 1.5f, cy - 2, Panel::RED, cx + r, cy + r, true);
            g.setGradientFill(lit);
        } else {
            juce::ColourGradient off(Colour(0xff5a1210), cx - 1.5f, cy - 2, Colour(0xff1c0302), cx + r, cy + r, true);
            g.setGradientFill(off);
        }
        g.fillEllipse(cx - r, cy - r, 2 * r, 2 * r);
        g.setColour(Colour(0x50ffffff)); g.fillEllipse(cx - 2.2f, cy - 3.4f, 2.6f, 1.8f);
    }
}

/* ----------------------------------------------------------------------------------- button --- */
Button::Button(Panel &p, Kind k, int pr, juce::String l, Colour c, int rv)
    : Control(p, pr, std::move(l)), kind(k), lamp(c), radioValue(rv) {}

bool Button::isLit() const
{
    switch (kind) {
    case SWITCH: return value() > 0.5f;
    case RADIO: return (int)std::lround(panel.proc.param(param)->convertFrom0to1(value())) == radioValue;
    default: return lit && lit();
    }
}

void Button::mouseDown(const juce::MouseEvent &e)
{
    if (kind == ACTION) {
        if (onPress) onPress(e.mods);
        repaint();
        return;
    }
    if (hostMenu(e)) return;
    begin();
    if (kind == SWITCH) setValue(value() > 0.5f ? 0.0f : 1.0f);
    else setValue(panel.proc.param(param)->convertTo0to1((float)radioValue));
    end();
    if (onPress) onPress(e.mods);
}

void Button::paint(juce::Graphics &g)
{
    bool on = isLit();
    if (blink && blink()) on = (panel.frame / 8) % 2 == 0;
    const float subH = sub.isEmpty() ? 0.0f : 13.0f;
    auto b = getLocalBounds().toFloat().reduced(3.0f).withTrimmedBottom(subH);
    const float rad = 4.0f;
    /* the bezel: chrome lip, the black well */
    g.setColour(Colour(0x90000000)); g.fillRoundedRectangle(b.expanded(2.5f).translated(0, 1.5f), rad + 2);
    juce::ColourGradient lip(Colour(0xffc9cdd2), 0, b.getY() - 2, Colour(0xff2f3236), 0, b.getBottom() + 2, false);
    g.setGradientFill(lip); g.fillRoundedRectangle(b.expanded(2.0f), rad + 1.5f);
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(b.expanded(0.6f), rad + 0.5f);
    /* the cap: tinted glass; lit, the lamp behind it */
    if (on) {
        g.setColour(lamp.withAlpha(0.20f)); g.fillRoundedRectangle(b.expanded(7.0f), rad + 6);
        juce::ColourGradient glow(lamp.brighter(0.45f), b.getCentreX(), b.getCentreY(), lamp.darker(0.35f), b.getX(), b.getY(), true);
        g.setGradientFill(glow); g.fillRoundedRectangle(b, rad);
    } else {
        juce::ColourGradient dark(lamp.withMultipliedBrightness(0.20f), b.getCentreX(), b.getY(), lamp.withMultipliedBrightness(0.07f), b.getCentreX(), b.getBottom(), false);
        g.setGradientFill(dark); g.fillRoundedRectangle(b, rad);
    }
    juce::ColourGradient shine(Colour(0x40ffffff), 0, b.getY(), Colour(0x00ffffff), 0, b.getCentreY(), false);
    g.setGradientFill(shine); g.fillRoundedRectangle(b.withHeight(b.getHeight() * 0.5f).reduced(1.5f, 0.8f), rad - 1);
    g.setColour(Colour(0x80000000)); g.drawRoundedRectangle(b, rad, 0.8f);
    auto &F = Fonts::get();
    g.setFont(F.label(small ? 12.5f : 15.0f));
    if (on) {
        g.setColour(Colour(0xff150403).withAlpha(0.85f));
        fk_art::italicText(g, label, b.translated(0, 0.5f), juce::Justification::centred, 0.18f);
    } else {
        fk_art::glowText(g, label, b, lamp.withMultipliedBrightness(0.75f), juce::Justification::centred, 0.0f, 0.18f);
    }
    if (subH > 0) {
        g.setFont(F.heading(9.5f));
        g.setColour(C_DIM);
        g.drawText(sub, getLocalBounds().toFloat().removeFromBottom(subH + 1), juce::Justification::centredBottom, false);
    }
}

/* ---------------------------------------------------------------------------------- display --- */
void Display::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    auto r = getLocalBounds().toFloat();
    fk_art::redGlass(g, r, 5.0f);
    auto &P = panel.proc;
    const int a = P.algo();
    const Colour lit = Panel::RED, ghost = Colour(0xff3a0806);
    auto txt = r.reduced(18.0f, 9.0f).withTrimmedRight(140.0f);
    juce::String l1, l2, l3;
    bool touch = panel.lastTouched >= 0 && juce::Time::getMillisecondCounter() - panel.touchedAt < 1600u;
    if (touch) {
        int p = panel.lastTouched;
        l1 = p == FkProcessor::X_ALGO ? juce::String("ALGO") : p >= FK_NPA && p < FK_NP ? "VERB " + juce::String(FK_PARAMS[p].name)
                                                                    : p < FK_NP ? juce::String(FK_PARAMS[p].name) : P.param(p)->getName(20);
        l2 = FkProcessor::valueText(p, P.norm(p), a);
        if (p == FkProcessor::X_ALGO) l2 = FK_ALGOS[a].name;
        l3 = FK_ALGOS[a].name;
    } else {
        l1 = juce::String(a + 1).paddedLeft('0', 2) + "  " + FK_ALGOS[a].name;
        l2 = juce::String(FK_ALGOS[a].sub) + "  /  " + PROC_NAME[FK_ALGOS[a].proc];
        int n = P.note.load();
        l3 = "BANK " + juce::String(bankOf(a) + 1) + "   NOTE " + noteName(n)
             + (P.norm(FkProcessor::X_HOLD) > 0.5f ? "   HOLD" : "") + (P.norm(FkProcessor::X_FREEZE) > 0.5f ? "   FREEZE" : "");
    }
    (void)ghost;
    g.setFont(F.mono_(30.0f));
    fk_art::glowText(g, l1, txt.withHeight(36), lit, juce::Justification::left, 1.0f);
    g.setFont(F.mono_(16.0f));
    fk_art::glowText(g, l2, txt.withY(txt.getY() + 44).withHeight(20), lit.withAlpha(0.92f), juce::Justification::left, 0.7f);
    g.setFont(F.mono_(13.0f));
    fk_art::glowText(g, l3, txt.withY(txt.getY() + 68).withHeight(18), Colour(0xffff6a4a).withAlpha(0.8f), juce::Justification::left, 0.4f);
    /* the trace */
    auto sc = r.removeFromRight(132.0f).reduced(10.0f, 14.0f);
    g.setColour(Colour(0x30ff2a14)); g.drawVerticalLine((int)sc.getX() - 8, r.getY() + 10, r.getBottom() - 10);
    g.setColour(Colour(0x22ff2a14));
    g.drawHorizontalLine((int)sc.getCentreY(), sc.getX(), sc.getRight());
    for (int i = 1; i < 4; i++) g.drawVerticalLine((int)(sc.getX() + sc.getWidth() * (float)i / 4.0f), sc.getY(), sc.getBottom());
    {
        const int Nn = 300;
        int w = P.scopeW.load();
        /* (a stable trace: start at a rising zero crossing) */
        int start = (w - Nn - 600) & (FkProcessor::SCOPE - 1);
        for (int k = 0; k < 600; k++) {
            int i0 = (start + k) & (FkProcessor::SCOPE - 1), i1 = (i0 + 1) & (FkProcessor::SCOPE - 1);
            if (P.scope[i0] <= 0.0f && P.scope[i1] > 0.0f) { start = i1; break; }
        }
        juce::Path tr;
        for (int k = 0; k < Nn; k++) {
            float v = juce::jlimit(-1.0f, 1.0f, P.scope[(start + k) & (FkProcessor::SCOPE - 1)] * 1.6f);
            float x = sc.getX() + sc.getWidth() * (float)k / (float)(Nn - 1), y = sc.getCentreY() - v * sc.getHeight() * 0.5f;
            if (k == 0) tr.startNewSubPath(x, y); else tr.lineTo(x, y);
        }
        g.setColour(lit.withAlpha(0.25f)); g.strokePath(tr, juce::PathStrokeType(3.5f));
        g.setColour(lit); g.strokePath(tr, juce::PathStrokeType(1.2f));
    }
    /* the dot matrix: the gaps between the lamps */
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip; clip.addRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
        g.reduceClipRegion(clip);
        g.setColour(Colour(0x55000000));
        for (float y = 0.0f; y < (float)getHeight(); y += 2.6f) g.fillRect(0.0f, y, (float)getWidth(), 0.8f);
        for (float x = 0.0f; x < (float)getWidth(); x += 2.6f) g.fillRect(x, 0.0f, 0.8f, (float)getHeight());
    }
    fk_art::glassShine(g, getLocalBounds().toFloat(), 5.0f);
}

void Display::mouseDown(const juce::MouseEvent &)
{
    juce::PopupMenu m;
    int cur = panel.proc.algo();
    for (int b = 0; b < 3; b++) {
        juce::PopupMenu sub;
        int from = b * 9, to = b < 2 ? from + 9 : FK_NALGO;
        for (int a = from; a < to; a++)
            sub.addItem(a + 1, juce::String(a + 1).paddedLeft('0', 2) + "  " + FK_ALGOS[a].name + "   (" + FK_ALGOS[a].sub + ")", true, a == cur);
        m.addSubMenu("BANK " + juce::String(b + 1), sub, true, nullptr, bankOf(cur) == b);
    }
    juce::Component::SafePointer<Display> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
        if (self != nullptr && r > 0) { self->panel.proc.selectAlgo(r - 1); self->panel.touched(FkProcessor::X_ALGO); }
    });
}

void Display::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY == 0) return;
    int a = panel.proc.algo() + (wd.deltaY > 0 ? -1 : 1);
    panel.proc.selectAlgo((a + FK_NALGO) % FK_NALGO);
    panel.touched(FkProcessor::X_ALGO);
}

/* ---------------------------------------------------------------------------------- scanner --- */
void Scanner::advance(float dt, float level, bool sounding)
{
    const float speed = sounding ? 13.0f + 10.0f * juce::jlimit(0.0f, 1.0f, level * 2.0f) : 4.0f;
    pos += dir * speed * dt;
    if (pos > (float)(N - 1)) { pos = (float)(N - 1) * 2.0f - pos; dir = -1.0f; }
    if (pos < 0.0f) { pos = -pos; dir = 1.0f; }
    const float hi = sounding ? juce::jlimit(0.55f, 1.0f, 0.55f + level * 2.5f) : 0.09f;
    const float decay = std::exp(-dt * (sounding ? 7.0f : 3.0f));
    for (int i = 0; i < N; i++) {
        lamp[i] *= decay;
        float d = std::abs((float)i - pos);
        if (d < 1.0f) lamp[i] = std::max(lamp[i], hi * (1.0f - d * 0.6f));
    }
}

void Scanner::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    fk_art::chromeFrame(g, r, 12.0f, 5.0f);
    auto in = r.reduced(6.0f);
    fk_art::redGlass(g, in, 7.0f);
    const float gap = 5.0f, lw = (in.getWidth() - 20.0f - gap * (float)(N - 1)) / (float)N;
    for (int i = 0; i < N; i++) {
        juce::Rectangle<float> l(in.getX() + 10.0f + (float)i * (lw + gap), in.getY() + 9.0f, lw, in.getHeight() - 18.0f);
        float v = juce::jlimit(0.0f, 1.0f, lamp[i]);
        juce::ColourGradient off(Colour(0xff2a0504), l.getCentreX(), l.getY(), Colour(0xff120202), l.getCentreX(), l.getBottom(), false);
        g.setGradientFill(off); g.fillRoundedRectangle(l, 2.5f);
        if (v > 0.01f) {
            g.setColour(Panel::RED.withAlpha(0.18f * v)); g.fillRoundedRectangle(l.expanded(9.0f, 7.0f), 8.0f);
            g.setColour(Panel::RED.withAlpha(0.3f * v)); g.fillRoundedRectangle(l.expanded(3.5f, 3.0f), 4.0f);
            juce::ColourGradient on(Colour(0xffffe0d0).withAlpha(v), l.getCentreX(), l.getCentreY(), Panel::RED.withAlpha(v), l.getRight(), l.getBottom(), true);
            g.setGradientFill(on); g.fillRoundedRectangle(l, 2.5f);
        }
        g.setColour(Colour(0x26ffffff));                                  /* the reflector's ribs */
        for (float y = l.getY() + 3.0f; y < l.getBottom() - 1.0f; y += 4.0f) g.drawHorizontalLine((int)y, l.getX() + 2, l.getRight() - 2);
    }
    fk_art::glassShine(g, in, 7.0f);
}

/* ---------------------------------------------------------------------------------- windows --- */
void Window::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0x60ffffff)); g.drawRoundedRectangle(r.expanded(2.0f), 4.0f, 1.0f);
    g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(r.expanded(1.0f), 4.0f);
    fk_art::redGlass(g, r, 3.0f);
    float v = panel.proc.norm(param);
    if (param == P_SEED) {
        auto &F = Fonts::get();
        g.setFont(F.mono_(r.getHeight() * 0.78f));
        g.setColour(Colour(0xff3a0806));
        g.drawText("#888", r, juce::Justification::centred, false);
        fk_art::glowText(g, "#" + juce::String((int)std::lround(v * 127.0f)).paddedLeft('0', 3), r, Panel::RED, juce::Justification::centred, 1.0f);
    } else {
        const int N = 14;
        float bw = (r.getWidth() - 12.0f) / (float)N;
        for (int i = 0; i < N; i++) {
            juce::Rectangle<float> b(r.getX() + 6.0f + (float)i * bw + 1.0f, r.getY() + 6.0f, bw - 2.0f, r.getHeight() - 12.0f);
            bool on = (float)i < v * (float)N + 0.5f && v > 0.004f;
            g.setColour(on ? Panel::RED : Colour(0xff2c0605)); g.fillRect(b);
            if (on) { g.setColour(Panel::RED.withAlpha(0.18f)); g.fillRect(b.expanded(2.0f)); }
        }
    }
    fk_art::glassShine(g, r, 3.0f);
}

/* ----------------------------------------------------------------------------------- meters --- */
void Meters::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    auto box = getLocalBounds().toFloat();
    const int N = 22;
    g.setFont(F.heading(10.0f));
    for (int c = 0; c < 2; c++) {
        float y = box.getY() + 4.0f + (float)c * 17.0f;
        g.setColour(C_DIM);
        g.drawText(c == 0 ? "L" : "R", juce::Rectangle<float>(box.getX(), y - 1.0f, 12.0f, 12.0f), juce::Justification::centred, false);
        float lv = c == 0 ? l : r;
        float db = lv > 1e-5f ? 20.0f * std::log10(lv) : -100.0f;
        float lw = (box.getWidth() - 20.0f) / (float)N;
        for (int i = 0; i < N; i++) {
            float th = -42.0f + 42.0f * (float)i / (float)(N - 1);
            bool on = db >= th;
            if (i == N - 1) on = clipHold > 0.0f;
            juce::Rectangle<float> b(box.getX() + 18.0f + (float)i * lw, y, lw - 2.0f, 10.0f);
            Colour col = i == N - 1 ? Colour(0xffffffff) : i >= N - 5 ? Panel::AMBER : Panel::RED;
            g.setColour(on ? col : col.withMultipliedBrightness(0.14f)); g.fillRoundedRectangle(b, 1.5f);
            if (on) { g.setColour(col.withAlpha(0.2f)); g.fillRoundedRectangle(b.expanded(2.0f), 2.5f); }
        }
    }
}

void Grime::paint(juce::Graphics &g)
{
    if (img.isValid()) g.drawImage(img, getLocalBounds().toFloat());
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(FkProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    face = fk_art::lacquer(W, H);
    console = fk_art::dashboard(1556, 306);
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    grime.img = fk_art::grime(W, H, 1.5f, 0x5EED5u);
    grime.setBounds(0, 0, W, H);
    addAndMakeVisible(grime);
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz(40);
}

Knob *Panel::knob(int param, const char *label, Knob::Size s, int x, int y)
{
    auto k = std::make_unique<Knob>(*this, param, label, s);
    int side = (int)k->diameter() + 36;
    k->setBounds(x - side / 2, y - side / 2, side, side);
    auto *kp = k.get();
    addAndMakeVisible(*k);
    knobs.push_back(kp);
    controls.push_back(std::move(k));
    return kp;
}

Button *Panel::button(Button::Kind k, int param, const char *label, Colour lamp, juce::Rectangle<int> r, int radio)
{
    auto b = std::make_unique<Button>(*this, k, param, label, lamp, radio);
    b->setBounds(r);
    auto *bp = b.get();
    addAndMakeVisible(*b);
    controls.push_back(std::move(b));
    return bp;
}

void Panel::build()
{
    using K = Knob;
    /* the generator */
    knob(P_WARP, "WARP", K::MEDIUM, 165, 250);
    knob(P_SPAN, "SPAN", K::MEDIUM, 345, 250);
    knob(P_MORPH, "MORPH", K::LARGE, 255, 440);
    knob(P_FUSE, "FUSE", K::MEDIUM, 165, 628);
    knob(P_DRIFT, "DRIFT", K::MEDIUM, 345, 628);
    /* the processor */
    knob(P_MIX, "MIX", K::MEDIUM, 1255, 250);
    knob(P_FEED, "FEED", K::MEDIUM, 1435, 250);
    knob(P_FORM, "FORM", K::LARGE, 1345, 440);
    knob(P_TIME, "TIME", K::MEDIUM, 1255, 628);
    knob(P_CELL, "CELL", K::MEDIUM, 1435, 628);
    /* the middle */
    knob(P_SEED, "SEED", K::ENCODER, 640, 512);
    knob(P_SCAN, "SCAN", K::ENCODER, 960, 512);
    knob(P_FIELD, "FIELD", K::LARGE, 800, 628);
    {
        auto t = std::make_unique<Toggle>(*this, false); t->setBounds(694, 158, 76, 116); addAndMakeVisible(*t); controls.push_back(std::move(t));
        auto u = std::make_unique<Toggle>(*this, true); u->setBounds(830, 158, 76, 116); addAndMakeVisible(*u); controls.push_back(std::move(u));
        auto b = std::make_unique<Banks>(*this); b->setBounds(785, 180, 30, 72); addAndMakeVisible(*b); controls.push_back(std::move(b));
    }
    seedWin.setBounds(574, 186, 112, 46); addAndMakeVisible(seedWin);
    scanWin.setBounds(914, 186, 112, 46); addAndMakeVisible(scanWin);
    display.setBounds(536, 290, 528, 112); addAndMakeVisible(display);
    scanner.setBounds(540, 40, 520, 64); addAndMakeVisible(scanner);
    /* the console: the VCA and motion */
    int x0 = 95;
    for (auto [prm, name] : std::vector<std::pair<int, const char *>>{ { P_ATK, "ATTACK" }, { P_REL, "RELEASE" }, { P_GLIDE, "GLIDE" }, { P_WIDTH, "WIDTH" }, { P_LEVEL, "LEVEL" } }) {
        knob(prm, name, K::SMALL, x0, 872);
        x0 += 100;
    }
    /* perform */
    auto *hold = button(Button::SWITCH, FkProcessor::X_HOLD, "HOLD", AMBER, { 586, 800, 104, 58 });
    hold->sub = "DRONE";
    auto *frz = button(Button::SWITCH, FkProcessor::X_FREEZE, "FREEZE", C_ICE, { 696, 800, 104, 58 });
    frz->sub = "ENDLESS";
    auto *dice = button(Button::ACTION, FkProcessor::X_HOLD, "DICE", RED, { 806, 800, 104, 58 });
    dice->sub = "SHIFT: DEEP";
    dice->onPress = [this](const juce::ModifierKeys &m) { proc.dice(m.isShiftDown() || m.isPopupMenu()); touched(P_SEED); };
    auto *init = button(Button::ACTION, FkProcessor::X_HOLD, "INIT", C_WHITE, { 916, 800, 104, 58 });
    init->sub = "FACTORY";
    init->onPress = [this](const juce::ModifierKeys &) { proc.factory(); touched(FkProcessor::X_ALGO); };
    for (int s = 0; s < FkProcessor::NSNAP; s++) {
        auto *b = button(Button::ACTION, FkProcessor::X_HOLD, juce::String(s + 1).toRawUTF8(), AMBER, { 586 + s * 48, 896, 44, 40 });
        b->small = true;
        b->lit = [this, s] { return proc.snapUsed(s); };
        b->blink = [this, s] { return proc.lastSnap == s && proc.snapUsed(s); };
        b->onPress = [this, s](const juce::ModifierKeys &m) {
            if (storeArmed || m.isShiftDown()) { proc.storeSnap(s); storeArmed = false; }
            else proc.recallSnap(s);
            touched(FkProcessor::X_ALGO);
            for (auto &c : controls) c->repaint();
        };
    }
    auto *store = button(Button::ACTION, FkProcessor::X_HOLD, "STORE", RED, { 970, 896, 54, 40 });
    store->small = true;
    store->lit = [this] { return storeArmed; };
    store->blink = [this] { return storeArmed; };
    store->onPress = [this](const juce::ModifierKeys &) { storeArmed = !storeArmed; };
    auto *tg = button(Button::SWITCH, FkProcessor::X_TGLOBAL, "TIME GLOBAL", AMBER, { 586, 966, 124, 40 });
    tg->small = true;
    meters.setBounds(724, 966, 300, 40); addAndMakeVisible(meters);
    /* the reverb */
    for (int m = 0; m < 5; m++)
        button(Button::RADIO, P_VMODE, FK_VMODE_NAME[m], RED, { 1072 + m * 96, 800, 90, 46 }, m)->small = true;
    int vx = 1104;
    for (auto [prm, name] : std::vector<std::pair<int, const char *>>{ { P_VMIX, "MIX" }, { P_VDECAY, "DECAY" }, { P_VX, "X" }, { P_VFILT, "FILTER" },
                                                                      { P_VDEPTH, "DEPTH" }, { P_VRATE, "RATE" }, { P_VSTRETCH, "STRETCH" } }) {
        knob(prm, name, K::SMALL, vx, 930);
        vx += 70;
    }
}

void Panel::touched(int param)
{
    lastTouched = param;
    touchedAt = juce::Time::getMillisecondCounter();
}

void Panel::paintLabel(juce::Graphics &g, const juce::String &t, juce::Point<float> c, bool boxed, float size)
{
    auto &F = Fonts::get();
    auto f = F.label(size);
    g.setFont(f);
    float w = juce::GlyphArrangement::getStringWidth(f, t) + 20.0f, h = size + 9.0f;
    juce::Rectangle<float> r(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
    if (boxed) {
        g.setColour(Colour(0x90000000)); g.fillRect(r);
        g.setColour(Colour(0x70c8ccd2)); g.drawRect(r, 1.0f);
        g.setColour(RED.withAlpha(0.85f)); g.fillRect(r.getX() + 4.0f, r.getBottom() - 2.5f, r.getWidth() - 8.0f, 1.2f);
    }
    g.setColour(Colour(0xc0000000));
    fk_art::italicText(g, t, r.translated(0.0f, 1.0f), juce::Justification::centred, 0.2f);
    g.setColour(CHROME);
    fk_art::italicText(g, t, r, juce::Justification::centred, 0.2f);
}

void Panel::paintKnobs(juce::Graphics &g)
{
    for (auto *k : knobs) {
        auto c = k->centre();
        float d = k->diameter();
        auto img = fk_art::knob(d, (juce::uint32)(k->param * 7919 + 13));
        float s = d + 30.0f;
        g.drawImage(img, juce::Rectangle<float>(c.x - s * 0.5f, c.y - s * 0.5f, s, s));
        float below = d * 0.5f + (k->size == Knob::SMALL ? 22.0f : k->size == Knob::ENCODER ? 22.0f : 30.0f);
        paintLabel(g, k->label, { c.x, c.y + below }, k->size != Knob::SMALL, k->size == Knob::SMALL ? 12.5f : k->size == Knob::MEDIUM ? 16.0f : 19.0f);
    }
}

void Panel::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    g.drawImage(face, getLocalBounds().toFloat());
    /* the console */
    juce::Rectangle<float> con(22.0f, 752.0f, 1556.0f, 306.0f);
    g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(con.expanded(3.0f), 10.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path cp; cp.addRoundedRectangle(con, 8.0f);
        g.reduceClipRegion(cp);
        g.drawImage(console, con);
        juce::ColourGradient sh(Colour(0xc0000000), 0, con.getY(), Colour(0x00000000), 0, con.getY() + 22.0f, false);
        g.setGradientFill(sh); g.fillRect(con);
    }
    fk_art::chrome(g, { 22.0f, 744.0f, 1556.0f, 6.0f }, 2.0f);
    for (float x : { 555.0f, 1046.0f }) {
        g.setColour(Colour(0xff000000)); g.fillRect(x - 1.5f, con.getY() + 18.0f, 3.0f, con.getHeight() - 36.0f);
        g.setColour(Colour(0x30ffffff)); g.fillRect(x + 1.5f, con.getY() + 18.0f, 1.0f, con.getHeight() - 36.0f);
    }
    auto title = [&](const juce::String &t, float x, float y, float w) {
        g.setFont(F.heading(12.5f));
        g.setColour(RED);
        fk_art::italicText(g, t, { x, y, w, 16.0f }, juce::Justification::left, 0.2f);
        float tw = juce::GlyphArrangement::getStringWidth(F.heading(12.5f), t) + 12.0f;
        g.setColour(RED.withAlpha(0.6f)); g.fillRect(x + tw, y + 8.0f, w - tw, 1.0f);
    };
    title("VCA  /  MOTION", 44.0f, 768.0f, 490.0f);
    title("PERFORM", 586.0f, 768.0f, 438.0f);
    g.setFont(F.heading(10.0f));
    g.setColour(C_DIM);
    g.drawText("SNAPSHOTS   (STORE, THEN A NUMBER  /  SHIFT + NUMBER)", 586, 878, 440, 14, juce::Justification::left);
    title("VERB", 1072.0f, 768.0f, 472.0f);
    g.setFont(F.heading(9.5f));
    g.setColour(Colour(0xff5c6066));
    g.drawText(juce::String::fromUTF8("VST3  \xc2\xb7  AU  \xc2\xb7  LV2  \xc2\xb7  STANDALONE"), 44, 1030, 300, 14, juce::Justification::left);
    g.drawText(juce::String::fromUTF8("THE FM-1 MOD FIKH-S, ITS OWN SOUND CORE"), 1250, 1030, 296, 14, juce::Justification::right);

    /* the top: the name in chrome, the line under it */
    {
        auto f = F.label(76.0f).withExtraKerningFactor(0.04f);
        auto p = fk_art::textPath(f, "FIKH-ST", 56.0f, 102.0f, 0.24f);
        auto b = p.getBounds();
        juce::DropShadow(Colour(0xd0000000), 8, { 0, 4 }).drawForPath(g, p);
        juce::ColourGradient cg(Colour(0xfff7f9fb), 0, b.getY(), Colour(0xff7b8087), 0, b.getBottom(), false);
        cg.addColour(0.40, Colour(0xffc4c9ce));
        cg.addColour(0.52, Colour(0xff3b3f44));
        cg.addColour(0.60, Colour(0xff8f959b));
        cg.addColour(0.85, Colour(0xffe6e9ec));
        g.setGradientFill(cg); g.fillPath(p);
        g.setColour(Colour(0xcc000000)); g.strokePath(p, juce::PathStrokeType(1.0f));
        g.setColour(Colour(0x55ffffff)); g.strokePath(p, juce::PathStrokeType(0.5f), juce::AffineTransform::translation(0, -0.6f));
        juce::Path sw;                                                    /* a swoosh under it */
        sw.startNewSubPath(54.0f, 114.0f);
        sw.lineTo(b.getRight() + 30.0f, 112.0f);
        sw.lineTo(b.getRight() + 8.0f, 117.0f);
        sw.lineTo(48.0f, 118.0f);
        sw.closeSubPath();
        g.setColour(RED.withAlpha(0.22f)); g.fillPath(sw, juce::AffineTransform::translation(0, 0.5f).scaled(1.0f, 1.0f));
        g.setColour(RED); g.fillPath(sw);
    }
    g.setFont(F.heading(11.0f));
    g.setColour(LABEL);
    fk_art::italicText(g, "STEREO SYNTHESIS VOICE  +  PROCESSOR", { 58.0f, 122.0f, 400.0f, 14.0f }, juce::Justification::left, 0.2f);
    if (tag.isValid()) {
        float tw = 230.0f, th = tw * (float)tag.getHeight() / (float)tag.getWidth();
        g.drawImage(tag, juce::Rectangle<float>(1318.0f, 58.0f, tw, th), juce::RectanglePlacement::centred);
    }
    g.setFont(F.heading(10.5f));
    g.setColour(C_DIM);
    g.drawText("22 ALGORITHMS  /  3 BANKS", 1318, 98, 230, 14, juce::Justification::right);
    fk_art::chrome(g, { 22.0f, 146.0f, 1556.0f, 4.0f }, 1.5f);

    /* the pinstripes: as the module's lines, from the knobs to the middle */
    {
        g.setColour(Colour(0x2cffffff));
        auto line = [&](std::initializer_list<juce::Point<float>> pts, bool dashed) {
            juce::Path p;
            bool first = true;
            for (auto q : pts) { if (first) p.startNewSubPath(q); else p.lineTo(q); first = false; }
            if (dashed) {
                juce::Path d;
                const float dl[] = { 5.0f, 4.0f };
                juce::PathStrokeType(1.0f).createDashedStroke(d, p, dl, 2);
                g.fillPath(d);
            } else {
                g.strokePath(p, juce::PathStrokeType(1.0f));
            }
        };
        line({ { 60, 168 }, { 470, 168 }, { 470, 730 } }, false);
        line({ { 1540, 168 }, { 1130, 168 }, { 1130, 730 } }, false);
        line({ { 60, 340 }, { 60, 720 } }, false);
        line({ { 1540, 340 }, { 1540, 720 } }, false);
        line({ { 330, 530 }, { 430, 530 }, { 430, 700 }, { 740, 700 } }, true);
        line({ { 1270, 530 }, { 1170, 530 }, { 1170, 700 }, { 860, 700 } }, true);
        line({ { 640, 420 }, { 640, 440 } }, false);
        line({ { 960, 420 }, { 960, 440 } }, false);
        g.setColour(RED.withAlpha(0.7f));
        for (auto q : { juce::Point<float>(470, 168), { 1130, 168 }, { 430, 530 }, { 1170, 530 } })
            g.fillEllipse(q.x - 2.5f, q.y - 2.5f, 5, 5);
    }
    /* the labels in the middle */
    g.setFont(F.heading(10.5f));
    g.setColour(C_DIM);
    g.drawText("BANK", 770, 160, 60, 14, juce::Justification::centred);
    g.drawText("ALGORITHM", 690, 268, 220, 14, juce::Justification::centred);
    paintLabel(g, "SEED", { 630.0f, 172.0f }, false, 13.0f);
    paintLabel(g, "SCAN", { 970.0f, 172.0f }, false, 13.0f);
    g.setFont(F.heading(9.5f));
    g.setColour(Colour(0xff6a6f75));
    g.drawText("CLICK OR SCROLL: ALGORITHM", 536, 408, 528, 12, juce::Justification::centred);
    paintKnobs(g);
    /* the frame and its screws */
    fk_art::chromeFrame(g, getLocalBounds().toFloat(), 18.0f, 9.0f);
    for (auto q : { juce::Point<float>(30, 30), { (float)W - 30, 30 }, { 30, (float)H - 30 }, { (float)W - 30, (float)H - 30 } })
        fk_art::screw(g, q, 6.5f, q.x * 0.013f + q.y * 0.02f);
}

void Panel::timerCallback()
{
    double now = juce::Time::getMillisecondCounterHiRes();
    float dt = (float)juce::jlimit(0.0, 0.1, (now - lastTime) / 1000.0);
    lastTime = now;
    tick(dt);
}

void Panel::tick(float dt)
{
    frame++;
    float lv = proc.level.load();
    bool sounding = proc.note.load() >= 0 || lv > 0.004f;
    scanner.advance(dt, lv, sounding);
    scanner.repaint();
    float ml = proc.meterL.load(), mr = proc.meterR.load();
    meters.l = std::max(ml, meters.l * std::exp(-dt * 6.0f));
    meters.r = std::max(mr, meters.r * std::exp(-dt * 6.0f));
    if (proc.clip.exchange(0)) meters.clipHold = 1.2f;
    meters.clipHold = std::max(0.0f, meters.clipHold - dt);
    meters.repaint();
    for (auto &c : controls) {
        auto *b = dynamic_cast<Button *>(c.get());
        bool toggleish = dynamic_cast<Toggle *>(c.get()) || dynamic_cast<Banks *>(c.get());
        if (c->changed() || toggleish || (b && (b->blink || b->lit || b->kind == Button::RADIO))) c->repaint();
    }
    seedWin.repaint();
    scanWin.repaint();
    display.repaint();
}

/* ----------------------------------------------------------------------------------- editor --- */
FkEditor::FkEditor(FkProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    const float s = juce::jlimit(0.4f, 1.5f, proc.uiScale.load());
    addAndMakeVisible(panel);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)Panel::W / Panel::H);
    setResizeLimits(Panel::W * 2 / 5, Panel::H * 2 / 5, Panel::W * 3 / 2, Panel::H * 3 / 2);
    ready = true;
    setSize((int)std::lround(Panel::W * s), (int)std::lround(Panel::H * s));
}

FkEditor::~FkEditor() { FkProcessor::rememberScale(proc.uiScale.load()); }

void FkEditor::resized()
{
    float s = (float)getWidth() / (float)Panel::W;
    panel.setTransform(juce::AffineTransform::scale(s));
    if (ready) proc.uiScale.store(s);
}

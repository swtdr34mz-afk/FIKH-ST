/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "BinaryData.h"
#include "Art.h"
#include "Render3D.h"
#include <cmath>
#include "../common/SwtdPicture.h"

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
UiResources::~UiResources() { Fonts::release(); fk_art::releaseCaches(); fk_3d::releaseCaches(); }
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)).withExtraKerningFactor(0.08f); }
/* (the small headings taller, their letters a little closer, so they keep their width) */
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h < 14.0f ? h * headingScale : h)).withExtraKerningFactor(h < 14.0f && headingScale > 1.2f ? 0.18f : 0.28f); }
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
    swtd::MidiLearn::showMenuFor(*this, panel.proc.param(param));   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}
void Control::begin() { swtd::gestureBegin(panel.proc.param(param)); panel.touched(param); }
void Control::end() { swtd::gestureEnd(panel.proc.param(param)); }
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
    const float cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f;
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
    /* the LFOs at work: where the value is now, an amber lamp on the ring and the way to it */
    if (param < FK_NP && size != ENCODER) {
        float m = panel.proc.modNow[param].load();
        if (std::abs(m) > 0.002f) {
            const float rr = R + (size == SMALL ? 8.0f : 10.0f), vm = juce::jlimit(0.0f, 1.0f, v + m);
            const float a0 = -0.75f * PI + 1.5f * PI * v, a1 = -0.75f * PI + 1.5f * PI * vm;
            juce::Path arc;
            arc.addCentredArc(cx, cy, rr, rr, 0.0f, std::min(a0, a1), std::max(a0, a1), true);
            g.setColour(Panel::AMBER.withAlpha(0.35f)); g.strokePath(arc, juce::PathStrokeType(size == SMALL ? 1.6f : 2.0f));
            float x = cx + std::sin(a1) * rr, y = cy - std::cos(a1) * rr, ds = size == SMALL ? 2.6f : 3.4f;
            g.setColour(Panel::AMBER.withAlpha(0.25f)); g.fillEllipse(x - ds * 2.4f, y - ds * 2.4f, ds * 4.8f, ds * 4.8f);
            g.setColour(Panel::AMBER); g.fillEllipse(x - ds, y - ds, ds * 2, ds * 2);
            g.setColour(Colour(0xfffff0d0)); g.fillEllipse(x - ds * 0.45f, y - ds * 0.5f, ds * 0.9f, ds * 0.8f);
        }
    }
    /* the pointer: a lit red line on the black cap */
    const float rc = fk_3d::KNOB_CAP * d, ccy = cy + fk_3d::KNOB_DROP * d;   /* the cap, as it shows */
    const float sx = std::sin(a), sy = -std::cos(a);
    const float r0 = size == ENCODER ? rc * 0.62f : rc * 0.3f, r1 = rc * 0.9f;
    float w = size == SMALL ? 2.2f : size == MEDIUM ? 3.0f : 3.6f;
    g.setColour(Panel::RED.withAlpha(0.22f));
    g.drawLine(cx + sx * r0, ccy + sy * r0, cx + sx * r1, ccy + sy * r1, w * 3.2f);
    g.setColour(Panel::RED);
    g.drawLine(cx + sx * r0, ccy + sy * r0, cx + sx * r1, ccy + sy * r1, w);
    g.setColour(Colour(0xffffc9b4).withAlpha(0.85f));
    g.drawLine(cx + sx * (r0 + 1), ccy + sy * (r0 + 1), cx + sx * (r1 - 1), ccy + sy * (r1 - 1), w * 0.35f);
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
    if (param >= FK_NP) { begin(); setValue(panel.proc.param(param)->getDefaultValue()); end(); return; }
    begin(); setValue(initOf(param, panel.proc.algo())); end();      /* the algorithm's own starting value */
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY == 0) return;
    begin();
    if (stepped) setValue(value() + ((float) swtd::wheelSteps(this, wd)) / (float)(steps - 1));
    else setValue(value() + wd.deltaY * 0.05f);
    end();
}

/* --------------------------------------------------------------------------------- selector --- */
namespace {
int positionsOf(int bank, int *out)
{
    if (bank < 2) { for (int i = 0; i < 9; i++) out[i] = i; return 9; }
    for (int i = 0; i < 4; i++) out[i] = B3POS[i];
    return 4;
}
}
Selector::Selector(Panel &p) : Knob(p, FkProcessor::X_ALGO, "SELECT", Knob::LARGE) { use = 0.85f; }
float Selector::angleOf(int pos) { return -0.75f * PI + 1.5f * PI * (float)pos / 8.0f; }
int Selector::position() const { return posOf(panel.proc.algo()); }
void Selector::step(int by)
{
    int a = panel.proc.algo(), bank = bankOf(a), list[9], n = positionsOf(bank, list), at = 0;
    for (int i = 0; i < n; i++) if (list[i] == posOf(a)) at = i;
    int to = juce::jlimit(0, n - 1, at + by);
    if (to == at) return;
    panel.proc.selectAlgo(algoAt(bank, list[to]));
    panel.touched(FkProcessor::X_ALGO);
}
void Selector::clickAt(juce::Point<float> p)
{
    const float cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f, rr = diameter() * 0.5f + 22.0f;
    int a = panel.proc.algo(), bank = bankOf(a), list[9], n = positionsOf(bank, list);
    for (int i = 0; i < n; i++) {
        float an = angleOf(list[i]);
        if (p.getDistanceFrom({ cx + std::sin(an) * rr, cy - std::cos(an) * rr }) < 14.0f) {
            if (list[i] != posOf(a)) { panel.proc.selectAlgo(algoAt(bank, list[i])); panel.touched(FkProcessor::X_ALGO); }
            return;
        }
    }
}
void Selector::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    dragFrom = 0; dragSteps = 0; dragged = false;
}
void Selector::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    int s = -e.getDistanceFromDragStartY() / 28;     /* a detent each 28 px: up turns it right */
    if (std::abs(e.getDistanceFromDragStartY()) > 6) dragged = true;
    if (s != dragSteps) { step(s - dragSteps); dragSteps = s; }
}
void Selector::mouseUp(const juce::MouseEvent &e)
{
    if (menuClick) { menuClick = false; return; }
    if (!dragged) clickAt(e.position);
}
void Selector::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY != 0) step(swtd::wheelSteps(this, wd));
}
void Selector::paint(juce::Graphics &g)
{
    const float d = diameter(), cx = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f;
    const int a = panel.proc.algo(), bank = bankOf(a), pos = posOf(a);
    int list[9], n = positionsOf(bank, list);
    auto has = [&](int p) { for (int i = 0; i < n; i++) if (list[i] == p) return true; return false; };
    /* the engraved numbers, and a lamp at the one it stands on */
    const float rr = d * 0.5f + 22.0f;
    auto f = Fonts::get().heading(13.0f * std::min(1.2f, Fonts::printScale));
    g.setFont(f);
    for (int p = 0; p < 9; p++) {
        float an = angleOf(p), x = cx + std::sin(an) * rr, y = cy - std::cos(an) * rr;
        float tx = cx + std::sin(an) * (d * 0.5f + 9.0f), ty = cy - std::cos(an) * (d * 0.5f + 9.0f);
        g.setColour(Colour(0xff000000)); g.fillEllipse(tx - 1.8f, ty - 1.8f, 3.6f, 3.6f);
        juce::Rectangle<float> r(x - 12.0f, y - 9.0f, 24.0f, 18.0f);
        if (p == pos) {
            g.setColour(Panel::RED.withAlpha(0.13f)); g.fillEllipse(r.reduced(1.0f, -1.0f));
            g.setColour(Colour(0xc0000000)); g.drawText(juce::String(p + 1), r.translated(0, 1), juce::Justification::centred);
            g.setColour(Colour(0xffffb8a0)); g.drawText(juce::String(p + 1), r, juce::Justification::centred);
            g.setColour(Panel::RED); g.fillEllipse(tx - 2.6f, ty - 2.6f, 5.2f, 5.2f);
        } else {
            g.setColour(Colour(0xc0000000)); g.drawText(juce::String(p + 1), r.translated(0, 1), juce::Justification::centred);
            g.setColour(has(p) ? Panel::LABEL : Colour(0xff3c4045));
            g.drawText(juce::String(p + 1), r, juce::Justification::centred);
        }
    }
    /* the pointer: a chrome-edged red bar on the cap, as a rotary switch's */
    const float an = angleOf(pos), rc = fk_3d::KNOB_CAP * d, ccy = cy + fk_3d::KNOB_DROP * d;
    const float sx = std::sin(an), sy = -std::cos(an), r0 = rc * 0.15f, r1 = rc * 0.92f;
    g.setColour(Panel::RED.withAlpha(0.22f));
    g.drawLine(cx + sx * r0, ccy + sy * r0, cx + sx * r1, ccy + sy * r1, 11.0f);
    g.setColour(Panel::RED);
    g.drawLine(cx + sx * r0, ccy + sy * r0, cx + sx * r1, ccy + sy * r1, 4.0f);
    g.setColour(Colour(0xffffc9b4).withAlpha(0.85f));
    g.drawLine(cx + sx * (r0 + 1), ccy + sy * (r0 + 1), cx + sx * (r1 - 1), ccy + sy * (r1 - 1), 1.3f);
}

/* ----------------------------------------------------------------------------------- button --- */
Button::Button(Panel &p, Kind k, int pr, juce::String l, Colour c, int rv)
    : Control(p, pr, std::move(l)), kind(k), lamp(c), radioValue(rv) {}

bool Button::isLit() const
{
    switch (kind) {
    case SWITCH: return value() > 0.5f;
    case RADIO: return (int)std::lround(panel.proc.param(param)->convertFrom0to1(value())) == radioValue;
    case CYCLE: return false;
    default: return lit && lit();
    }
}

juce::String Button::look() const
{
    const bool on = blink && blink() ? (panel.frame / 8) % 2 == 0 : isLit();
    return (on ? "1" : "0") + (kind == CYCLE ? panel.proc.param(param)->getCurrentValueAsText() : juce::String());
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
    if (kind == CYCLE) {                     /* the next choice (shift: the one before), round */
        auto *ch = dynamic_cast<juce::AudioParameterChoice *>(panel.proc.param(param));
        int n = ch ? ch->choices.size() : 2, c = ch ? ch->getIndex() : 0;
        c = (c + (e.mods.isShiftDown() ? n - 1 : 1)) % n;
        setValue(panel.proc.param(param)->convertTo0to1((float)c));
    } else if (kind == SWITCH) setValue(value() > 0.5f ? 0.0f : 1.0f);
    else setValue(panel.proc.param(param)->convertTo0to1((float)radioValue));
    end();
    if (onPress) onPress(e.mods);
}

void Button::paint(juce::Graphics &g)
{
    bool on = isLit();
    if (blink && blink()) on = (panel.frame / 8) % 2 == 0;
    const float subH = 0.0f;   /* (the second line sits on the lens, as on the car: NORMAL / CRUISE) */
    auto b = getLocalBounds().toFloat().reduced(PAD + 4.0f).withTrimmedBottom(subH);
    g.setOpacity(1.0f);
    fk_art::keyCap(g, b, lamp, on, label.hashCode() + param * 17, square);
    /* the label, printed on the cap */
    auto cap = b.reduced(2.0f);
    const juce::String label = kind == CYCLE ? panel.proc.param(param)->getCurrentValueAsText().toUpperCase() : this->label;
    auto &F = Fonts::get();
    {   /* (larger on the desktop panel, but always inside the cap) */
        float sz = (small ? 12.5f : 15.0f) * juce::jmin(1.25f, Fonts::printScale);
        const float room = cap.getWidth() - 8.0f, w = juce::GlyphArrangement::getStringWidth(F.label(sz), label);
        if (w > room && w > 0.0f) sz = juce::jmax(small ? 12.5f : 15.0f, sz * room / w);
        g.setFont(F.label(sz));
    }
    if (on) {
        g.setColour(Colour(0xff140403).withAlpha(0.78f));
        fk_art::italicText(g, label, (sub.isEmpty() ? cap : cap.withTrimmedBottom(cap.getHeight() * 0.36f)).translated(0, 0.6f), juce::Justification::centred, 0.18f);
    } else {
        g.setColour(Colour(0xff0c0303).withAlpha(0.72f));   /* (printed black on the lens, lit or not) */
        fk_art::italicText(g, label, (sub.isEmpty() ? cap : cap.withTrimmedBottom(cap.getHeight() * 0.36f)).translated(0, 0.6f), juce::Justification::centred, 0.18f);
    }
    if (use > 0.05f) {
        /* where the thumb lands: the print rubbed thin in places, the cap polished (a little off the middle) */
        juce::uint32 sd = (juce::uint32)label.hashCode() * 2654435761u + 7u;
        auto rnd = [&sd]() { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return (float)(sd >> 8) / 16777216.0f; };
        Colour capCol = on ? juce::Colours::white.interpolatedWith(lamp, 0.45f) : lamp.withMultipliedBrightness(0.36f);
        float tw = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), label);
        for (int i = 0, n = (int)(use * 26.0f); i < n; i++) {
            float x = cap.getCentreX() + (rnd() - 0.5f) * tw * 0.8f + 2.0f, y = cap.getCentreY() + (rnd() - 0.5f) * 8.0f;
            float sz = 0.35f + rnd() * 0.9f * use;
            g.setColour(capCol.withAlpha(0.55f + 0.35f * rnd()));
            g.fillEllipse(x - sz, y - sz * 0.7f, 2 * sz, 1.4f * sz);
        }
        float px = cap.getCentreX() + 3.0f, py = cap.getCentreY() + 2.0f, pr = std::min(cap.getWidth(), cap.getHeight()) * 0.45f;
        juce::ColourGradient pol(Colour(0xffffffff).withAlpha(0.06f * use), px, py, Colour(0x00ffffff), px + pr, py, true);
        g.setGradientFill(pol); g.fillEllipse(px - pr, py - pr * 0.75f, 2 * pr, 1.5f * pr);
    }
    if (sub.isNotEmpty()) {
        g.setFont(F.heading(10.5f));
        g.setColour(Colour(0xff0c0303).withAlpha(on ? 0.7f : 0.6f));
        g.drawText(sub, cap.withTrimmedTop(cap.getHeight() * 0.58f).translated(0, -1.0f), juce::Justification::centred, false);
    }
}

/* ---------------------------------------------------------------------------------- display --- */
/* a dot-matrix of red lamps: what content draws (white, in the component's units) lights the lamps under it */
static void dotMatrix(juce::Graphics &g, juce::Rectangle<float> area, float pitch, Colour col, juce::Image &grid,
                      const std::function<void(juce::Graphics &)> &content)
{
    const int cols = (int)(area.getWidth() / pitch), rows = (int)(area.getHeight() / pitch);
    if (cols <= 0 || rows <= 0) return;
    const float ox = area.getX() + (area.getWidth() - (float)cols * pitch) * 0.5f, oy = area.getY() + (area.getHeight() - (float)rows * pitch) * 0.5f;
    const float span = pitch * 3.0f;
    if (!grid.isValid() || grid.getWidth() != (int)(area.getWidth() * 2.0f)) {
        grid = swtd::picture(juce::Image::ARGB, (int)(area.getWidth() * 2.0f), (int)(area.getHeight() * 2.0f), true);
        juce::Graphics gg(grid);
        gg.addTransform(juce::AffineTransform::scale(2.0f));
        auto off = fk_3d::ledDot(pitch, false, col, 2.0f);
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++) {
                float cx = ox - area.getX() + ((float)c + 0.5f) * pitch, cy = oy - area.getY() + ((float)r + 0.5f) * pitch;
                gg.drawImage(off, juce::Rectangle<float>(cx - span * 0.5f, cy - span * 0.5f, span, span));
            }
    }
    g.setOpacity(1.0f);
    g.drawImage(grid, area);
    juce::Image mask = swtd::picture(juce::Image::ARGB, cols, rows, true);
    {
        juce::Graphics mg(mask);
        mg.addTransform(juce::AffineTransform::translation(-ox, -oy).scaled(1.0f / pitch));
        content(mg);
    }
    auto on = fk_3d::ledDot(pitch, true, col, 2.0f);
    juce::Image::BitmapData bd(mask, juce::Image::BitmapData::readOnly);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            float a = (float)bd.getPixelColour(c, r).getAlpha() / 255.0f;
            if (a < 0.22f) continue;
            float cx = ox + ((float)c + 0.5f) * pitch, cy = oy + ((float)r + 0.5f) * pitch;
            g.setOpacity(std::min(1.0f, a * 1.3f));
            g.drawImage(on, juce::Rectangle<float>(cx - span * 0.5f, cy - span * 0.5f, span, span));
        }
    g.setOpacity(1.0f);
}

void Display::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    auto r = getLocalBounds().toFloat();
    /* the well: a chrome lip, the black lens */
    g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(r, 6.0f);
    fk_art::redGlass(g, r.reduced(2.0f), 5.0f);
    auto &P = panel.proc;
    const int a = P.algo();
    juce::String l1, l2, l3;
    bool touch = panel.lastTouched >= 0 && juce::Time::getMillisecondCounter() - panel.touchedAt < 1600u;
    if (touch) {
        int p = panel.lastTouched;
        l1 = p == FkProcessor::X_ALGO ? juce::String("ALGO") : p >= FK_NPA && p < FK_NP ? "VERB " + juce::String(FK_PARAMS[p].name)
                                                                    : p < FK_NP ? juce::String(FK_PARAMS[p].name) : P.param(p)->getName(20);
        l2 = P.paramText(p);
        if (p == FkProcessor::X_ALGO) l2 = juce::String(a + 1).paddedLeft('0', 2) + " " + FK_ALGOS[a].name;
        l3 = FK_ALGOS[a].name;
    } else {
        l1 = juce::String(a + 1).paddedLeft('0', 2) + " " + FK_ALGOS[a].name;
        l2 = juce::String(FK_ALGOS[a].sub) + " / " + PROC_NAME[FK_ALGOS[a].proc];
        int n = P.note.load();
        l3 = "BANK " + juce::String(bankOf(a) + 1) + "  NOTE " + noteName(n)
             + (P.norm(FkProcessor::X_HOLD) > 0.5f ? "  HOLD" : "") + (P.norm(FkProcessor::X_FREEZE) > 0.5f ? "  FREEZE" : "");
    }
    auto txt = r.reduced(14.0f, 8.0f);       /* (the trace beside the first line only: the second line has the width) */
    const float w1 = juce::GlyphArrangement::getStringWidth(F.mono_(29.0f), l1);
    const float scw = juce::jlimit(70.0f, 140.0f, txt.getWidth() - w1 - 4.0f);   /* (shorter beside a long name) */
    auto sc = r.withTrimmedLeft(r.getWidth() - scw).withHeight(50.0f).reduced(12.0f, 9.0f);
    /* the trace: from a rising zero crossing, so it stands */
    juce::Path tr;
    {
        const int Nn = 200;
        int w = P.scopeW.load();
        int start = (w - Nn - 600) & (FkProcessor::SCOPE - 1);
        for (int k = 0; k < 600; k++) {
            int i0 = (start + k) & (FkProcessor::SCOPE - 1), i1 = (i0 + 1) & (FkProcessor::SCOPE - 1);
            if (P.scope[i0] <= 0.0f && P.scope[i1] > 0.0f) { start = i1; break; }
        }
        for (int k = 0; k < Nn; k++) {
            float v = juce::jlimit(-1.0f, 1.0f, P.scope[(start + k) & (FkProcessor::SCOPE - 1)] * 1.6f);
            float x = sc.getX() + sc.getWidth() * (float)k / (float)(Nn - 1), y = sc.getCentreY() - v * sc.getHeight() * 0.5f;
            if (k == 0) tr.startNewSubPath(x, y); else tr.lineTo(x, y);
        }
    }
    dotMatrix(g, r.reduced(6.0f, 5.0f), 1.9f, Panel::RED, grid, [&](juce::Graphics &m) {
        m.setColour(juce::Colours::white);
        m.setFont(F.mono_(29.0f));
        m.drawFittedText(l1, txt.withTrimmedRight(scw - 4.0f).withHeight(34.0f).toNearestInt(), juce::Justification::left, 1, 0.85f);
        m.setFont(F.mono_(19.0f));
        m.setColour(juce::Colours::white.withAlpha(0.95f));
        m.drawText(l2, txt.withY(txt.getY() + 40.0f).withHeight(22.0f), juce::Justification::left, false);
        m.setFont(F.mono_(17.0f));
        m.setColour(juce::Colours::white.withAlpha(0.8f));
        m.drawText(l3, txt.withY(txt.getY() + 66.0f).withHeight(20.0f), juce::Justification::left, false);
        m.setColour(juce::Colours::white.withAlpha(0.35f));
        m.drawHorizontalLine((int)sc.getCentreY(), sc.getX(), sc.getRight());
        m.setColour(juce::Colours::white);
        m.strokePath(tr, juce::PathStrokeType(2.0f));
    });
    fk_art::glassShine(g, r.reduced(2.0f), 5.0f, getPosition().toFloat());
    fk_art::dustSpecks(g, r.reduced(6.0f), 9, 0xD15Du);
    g.setColour(Colour(0x60c8ccd2)); g.drawRoundedRectangle(r.expanded(1.5f), 7.0f, 1.0f);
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
    int a = panel.proc.algo() + ((-swtd::wheelSteps(this, wd)));
    panel.proc.selectAlgo((a + FK_NALGO) % FK_NALGO);
    panel.touched(FkProcessor::X_ALGO);
}

/* ---------------------------------------------------------------------------------- scanner --- */
void Scanner::advance(float dt, float level, bool sounding)
{
    if (kitt) {                                    /* the car scanner: one sweep a second, back and forth, a fading tail */
        pos += dir * (float)(n - 1) / 0.95f * dt;
        if (pos > (float)(n - 1)) { pos = (float)(n - 1) * 2.0f - pos; dir = -1.0f; }
        if (pos < 0.0f) { pos = -pos; dir = 1.0f; }
        const float decay = std::exp(-dt * 4.5f);
        for (int i = 0; i < n; i++) {
            lamp[i] *= decay;
            float d = std::abs((float)i - pos);
            if (d < 1.0f) lamp[i] = std::max(lamp[i], 1.0f - d * 0.6f);
        }
        return;
    }
    const float speed = sounding ? 13.0f + 10.0f * juce::jlimit(0.0f, 1.0f, level * 2.0f) : 4.0f;
    pos += dir * speed * dt;
    if (pos > (float)(n - 1)) { pos = (float)(n - 1) * 2.0f - pos; dir = -1.0f; }
    if (pos < 0.0f) { pos = -pos; dir = 1.0f; }
    const float hi = sounding ? juce::jlimit(0.55f, 1.0f, 0.55f + level * 2.5f) : 0.09f;
    const float decay = std::exp(-dt * (sounding ? 7.0f : 3.0f));
    for (int i = 0; i < n; i++) {
        lamp[i] *= decay;
        float d = std::abs((float)i - pos);
        if (d < 1.0f) lamp[i] = std::max(lamp[i], hi * (1.0f - d * 0.6f));
    }
}

void Scanner::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    /* the housing: a chrome frame, a black box, the lens over the lamps */
    auto in = r.reduced(6.0f);
    housing.draw(g, r, [&](juce::Graphics &q) {
        fk_art::chromeFrame(q, r, 12.0f, 5.0f);
        q.setColour(Colour(0xff050101)); q.fillRoundedRectangle(in, 7.0f);
    });
    const float gap = 4.0f, lw = (in.getWidth() - 16.0f - gap * (float)(n - 1)) / (float)n;
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path lensShape; lensShape.addRoundedRectangle(in, 7.0f);
    g.reduceClipRegion(lensShape);
    /* the reflectors: each lamp in its own cell, a little silver dish lit by its bulb */
    for (int i = 0; i < n; i++) {
        juce::Rectangle<float> l(in.getX() + 8.0f + (float)i * (lw + gap), in.getY() + 7.0f, lw, in.getHeight() - 14.0f);
        float v = juce::jlimit(0.0f, 1.0f, lamp[i]);
        juce::ColourGradient dish(Colour(0xff3a0d0a).interpolatedWith(Colour(0xffff6040), v * 0.6f), l.getCentreX(), l.getCentreY(),
                                  Colour(0xff0d0202), l.getRight(), l.getBottom(), true);
        g.setGradientFill(dish); g.fillRoundedRectangle(l, 3.0f);
        if (v > 0.01f) {
            juce::ColourGradient bulb(Colour(0xffffe8d8).withAlpha(v), l.getCentreX(), l.getCentreY(),
                                      Panel::RED.withAlpha(v * 0.9f), l.getCentreX() + l.getWidth() * 0.75f, l.getCentreY(), true);
            g.setGradientFill(bulb); g.fillRoundedRectangle(l, 3.0f);
        }
    }
    /* the light through the red lens: a bloom that runs into the neighbours */
    for (int i = 0; i < n; i++) {
        float v = juce::jlimit(0.0f, 1.0f, lamp[i]);
        if (v < 0.02f) continue;
        float cx = in.getX() + 8.0f + (float)i * (lw + gap) + lw * 0.5f;
        juce::ColourGradient bl(Panel::RED.withAlpha(0.45f * v), cx, in.getCentreY(), Panel::RED.withAlpha(0.0f), cx + lw * 1.6f, in.getCentreY(), true);
        g.setGradientFill(bl); g.fillRect(juce::Rectangle<float>(cx - lw * 1.6f, in.getY(), lw * 3.2f, in.getHeight()));
    }
    lens.draw(g, r, [&](juce::Graphics &q) {
        q.reduceClipRegion(lensShape);
        /* the lens: tinted, ribbed (a fresnel), curved: its highlight along the top */
        q.setColour(Colour(0x30200000)); q.fillRect(in);
        for (float x = in.getX() + 1.0f; x < in.getRight(); x += 2.6f) {
            q.setColour(Colour(0x12ffffff)); q.fillRect(x, in.getY(), 0.7f, in.getHeight());
            q.setColour(Colour(0x22000000)); q.fillRect(x + 1.2f, in.getY(), 0.9f, in.getHeight());
        }
        juce::ColourGradient top(Colour(0x40ffffff), 0, in.getY() + 2.0f, Colour(0x00ffffff), 0, in.getY() + in.getHeight() * 0.42f, false);
        q.setGradientFill(top); q.fillRect(in.withHeight(in.getHeight() * 0.42f));
        juce::ColourGradient bot(Colour(0x00000000), 0, in.getCentreY(), Colour(0x90000000), 0, in.getBottom(), false);
        q.setGradientFill(bot); q.fillRect(in.withTrimmedTop(in.getHeight() * 0.5f));
        q.setColour(Colour(0x55ffffff)); q.drawHorizontalLine((int)in.getY() + 2, in.getX() + 8.0f, in.getRight() - 8.0f);
        fk_art::dustSpecks(q, in.reduced(4.0f), 7, 0x5CA7u);
    });
}

/* ---------------------------------------------------------------------------------- windows --- */
/* a red seven-segment digit, slanted as on the car's speedo; the unlit segments show faintly (all "8") */
static void seg7(juce::Graphics &g, juce::Rectangle<float> r, int digit, Colour col)
{
    static const unsigned char M[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const unsigned char m = digit >= 0 && digit <= 9 ? M[digit] : 0;
    const float w = r.getWidth(), h = r.getHeight(), t = w * 0.17f, sl = 0.12f;
    auto P = [&](float x, float y) { return juce::Point<float>(r.getX() + x + (h - y) * sl, r.getY() + y); };
    auto bar = [&](juce::Point<float> a, juce::Point<float> b, bool on) {
        juce::Path p;
        auto d = (b - a); float L = d.getDistanceFromOrigin(); auto u = d / L, n = juce::Point<float>(-u.y, u.x) * (t * 0.5f);
        p.startNewSubPath(a + u * (t * 0.1f)); p.lineTo(a + u * (t * 0.6f) + n); p.lineTo(b - u * (t * 0.6f) + n);
        p.lineTo(b - u * (t * 0.1f)); p.lineTo(b - u * (t * 0.6f) - n); p.lineTo(a + u * (t * 0.6f) - n); p.closeSubPath();
        if (on) {
            g.setColour(col.withAlpha(0.25f)); g.strokePath(p, juce::PathStrokeType(t * 0.7f));
            g.setColour(col.interpolatedWith(juce::Colours::white, 0.25f)); g.fillPath(p);
        } else { g.setColour(col.withMultipliedBrightness(0.16f)); g.fillPath(p); }
    };
    const float x0 = t * 0.5f, x1 = w - t * 0.5f - h * sl, y0 = t * 0.5f, y1 = h * 0.5f, y2 = h - t * 0.5f;
    bar(P(x0, y0), P(x1, y0), m & 1); bar(P(x1, y0), P(x1, y1), m & 2); bar(P(x1, y1), P(x1, y2), m & 4);
    bar(P(x0, y2), P(x1, y2), m & 8); bar(P(x0, y1), P(x0, y2), m & 16); bar(P(x0, y0), P(x0, y1), m & 32);
    bar(P(x0, y1), P(x1, y1), m & 64);
}

void Window::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0x60c8ccd2)); g.drawRoundedRectangle(r.expanded(2.0f), 4.0f, 1.0f);
    g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(r.expanded(1.0f), 4.0f);
    fk_art::redGlass(g, r, 3.0f);
    float v = panel.proc.norm(param);
    if (param == P_SEED) {                       /* the throw's number in red seven-segment digits, as on the speedo */
        const int n = (int)std::lround(v * 127.0f);
        const float dh = r.getHeight() - 14.0f, dw = dh * 0.58f, gap = dw * 0.32f, tw = 3.0f * dw + 2.0f * gap;
        for (int i = 0; i < 3; i++) {
            int dig = i == 0 ? n / 100 : i == 1 ? (n / 10) % 10 : n % 10;
            seg7(g, { r.getCentreX() - tw * 0.5f + (float)i * (dw + gap), r.getY() + 7.0f, dw, dh }, dig, Panel::RED);
        }
    } else {                                     /* the voice box: three columns of red lamps, pulsing with the sound */
        const float lv = juce::jlimit(0.0f, 1.0f, panel.proc.level.load() * 3.0f);
        const int rows = 11;
        const float cw = r.getWidth() * 0.2f, gapx = r.getWidth() * 0.08f, rh = (r.getHeight() - 14.0f) / (float)rows;
        const float t = (float)juce::Time::getMillisecondCounter() * 0.001f;
        for (int c = 0; c < 3; c++) {
            float cx = r.getCentreX() + (float)(c - 1) * (cw + gapx);
            float amp = c == 1 ? lv : lv * (0.62f + 0.12f * std::sin(t * 9.0f + (float)c * 2.1f));
            int lit = (int)std::lround(amp * (float)(rows / 2 + 1));
            for (int k = 0; k < rows; k++) {
                int dist = std::abs(k - rows / 2);
                bool on = lv > 0.02f && dist < lit;
                juce::Rectangle<float> b(cx - cw * 0.5f, r.getY() + 7.0f + (float)k * rh + 0.9f, cw, rh - 1.8f);
                if (on) {
                    g.setColour(Panel::RED.withAlpha(0.22f)); g.fillRoundedRectangle(b.expanded(1.5f), 1.5f);
                    g.setGradientFill(juce::ColourGradient(Colour(0xffffd2c0), b.getCentreX(), b.getCentreY(), Panel::RED, b.getRight(), b.getBottom(), true));
                } else g.setColour(Colour(0xff2a0605));
                g.fillRoundedRectangle(b, 1.0f);
            }
        }
    }
    fk_art::glassShine(g, r, 3.0f, getPosition().toFloat());
    fk_art::dustSpecks(g, r.reduced(3.0f), 2, (juce::uint32)param * 77u + 5u);
}

/* ------------------------------------------------------------------------------------- LFOs --- */
static float shapeAt(int shape, float p)
{
    switch (shape) {
    case 0: return std::sin(6.2831853f * p);
    case 1: return 1.0f - 4.0f * std::abs(p + 0.25f - std::floor(p + 0.25f) - 0.5f);
    case 2: return 1.0f - 2.0f * p;
    case 3: return 2.0f * p - 1.0f;
    case 4: return p < 0.5f ? 0.85f : -0.85f;
    case 5: { static const float v[] = { 0.6f, -0.3f, 0.9f, -0.8f, 0.1f, 0.5f, -0.6f, 0.3f }; return v[(int)(p * 8.0f) & 7]; }
    default: { float x = p * 4.0f; return 0.7f * std::sin(x * 2.1f) * std::cos(x * 0.7f + 1.0f); }
    }
}

juce::String LfoView::look() const
{
    auto &P = panel.proc;
    auto at = [&](int what) { return P.norm(FkProcessor::lfoParam(lfo, what)); };
    return juce::String((int)std::lround(P.lfoNow[lfo].load() * 40.0f)) + "|" + juce::String(at(FkProcessor::L_SHAPE), 3) + "|" + juce::String(at(FkProcessor::L_DEST), 4)
           + (std::abs(at(FkProcessor::L_DEPTH) * 2.0f - 1.0f) > 0.01f ? "|1" : "|0");
}

void LfoView::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    auto r = getLocalBounds().toFloat();
    /* the bezel cut as the car's monitors: an octagon */
    auto oct = [](juce::Rectangle<float> q, float c) {
        juce::Path p;
        p.startNewSubPath(q.getX() + c, q.getY()); p.lineTo(q.getRight() - c, q.getY()); p.lineTo(q.getRight(), q.getY() + c);
        p.lineTo(q.getRight(), q.getBottom() - c); p.lineTo(q.getRight() - c, q.getBottom()); p.lineTo(q.getX() + c, q.getBottom());
        p.lineTo(q.getX(), q.getBottom() - c); p.lineTo(q.getX(), q.getY() + c); p.closeSubPath();
        return p;
    };
    g.setColour(Colour(0xff26272a)); g.fillPath(oct(r, 12.0f));
    g.setColour(Colour(0x50c8ccd2)); g.strokePath(oct(r.reduced(0.5f), 12.0f), juce::PathStrokeType(1.0f));
    g.setColour(Colour(0xff000000)); g.fillPath(oct(r.reduced(4.0f), 9.0f));
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(oct(r.reduced(5.0f), 8.0f));
        fk_art::redGlass(g, r.reduced(5.0f), 0.0f);
    }
    auto &P = panel.proc;
    const int shape = (int)std::lround(P.param(FkProcessor::lfoParam(lfo, FkProcessor::L_SHAPE))->convertFrom0to1(P.norm(FkProcessor::lfoParam(lfo, FkProcessor::L_SHAPE))));
    const int destC = (int)std::lround(P.param(FkProcessor::lfoParam(lfo, FkProcessor::L_DEST))->convertFrom0to1(P.norm(FkProcessor::lfoParam(lfo, FkProcessor::L_DEST))));
    const float now = P.lfoNow[lfo].load();
    const bool on = destC > 0 && std::abs(P.norm(FkProcessor::lfoParam(lfo, FkProcessor::L_DEPTH)) * 2.0f - 1.0f) > 0.01f;
    auto wave = r.reduced(8.0f, 6.0f).withHeight(r.getHeight() * 0.52f).withTrimmedRight(26.0f);
    juce::Path wp;
    for (int i = 0; i <= 60; i++) {
        float p = (float)i / 60.0f, x = wave.getX() + wave.getWidth() * p, y = wave.getCentreY() - shapeAt(shape, p) * wave.getHeight() * 0.45f;
        if (i == 0) wp.startNewSubPath(x, y); else wp.lineTo(x, y);
    }
    juce::String dest = destC > 0 ? ">" + FkProcessor::destNames()[destC] : "> OFF";
    dotMatrix(g, r.reduced(4.0f, 3.0f), 2.0f, Panel::RED, grid, [&](juce::Graphics &m) {
        m.setColour(juce::Colours::white.withAlpha(on ? 1.0f : 0.55f));
        m.strokePath(wp, juce::PathStrokeType(1.8f));
        /* where it is now: a lamp column at the right */
        float x = r.getRight() - 18.0f, y = wave.getCentreY() - now * wave.getHeight() * 0.45f;
        m.setColour(juce::Colours::white.withAlpha(0.3f));
        m.fillRect(x - 1.0f, wave.getY(), 2.0f, wave.getHeight());
        m.setColour(juce::Colours::white);
        m.fillEllipse(x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        m.setFont(F.mono_(15.5f));
        m.setColour(juce::Colours::white.withAlpha(on ? 1.0f : 0.6f));
        m.drawText(dest, r.reduced(10.0f, 4.0f).withTrimmedTop(r.getHeight() * 0.56f), juce::Justification::left, false);
    });
    fk_art::glassShine(g, r.reduced(1.5f), 4.0f, getPosition().toFloat());
}

void LfoView::mouseDown(const juce::MouseEvent &e)
{
    const int prm = FkProcessor::lfoParam(lfo, FkProcessor::L_DEST);
    auto *par = panel.proc.param(prm);
    if (e.mods.isPopupMenu()) {
        if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto *host = ed->getHostContext())
                if (auto menu = host->getContextMenuForParameter(par)) menu->showNativeMenu(ed->getMouseXYRelative());
        return;
    }
    juce::PopupMenu m, gen, proc, vca, verb;
    int cur = (int)std::lround(par->convertFrom0to1(par->getValue()));
    auto &names = FkProcessor::destNames();
    for (int c = 1; c < names.size(); c++) {
        int pi = FkProcessor::destParam(c);
        auto &sub = pi >= FK_NPA ? verb : (pi == P_MIX || pi == P_FEED || pi == P_FORM || pi == P_TIME || pi == P_CELL) ? proc
                   : (pi == P_ATK || pi == P_REL || pi == P_GLIDE || pi == P_WIDTH || pi == P_LEVEL) ? vca : gen;
        sub.addItem(c + 1, names[c], true, c == cur);
    }
    m.addItem(1, "OFF", true, cur == 0);
    m.addSeparator();
    m.addSubMenu("GENERATOR", gen);
    m.addSubMenu("PROCESSOR", proc);
    m.addSubMenu("VCA / MOTION", vca);
    m.addSubMenu("VERB", verb);
    juce::Component::SafePointer<LfoView> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, prm](int res) {
        if (self == nullptr || res <= 0) return;
        auto &P = self->panel.proc;
        P.setNorm(prm, P.param(prm)->convertTo0to1((float)(res - 1)));
        self->panel.touched(prm);
    });
}

void LfoView::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wd)
{
    if (wd.deltaY == 0) return;
    const int prm = FkProcessor::lfoParam(lfo, FkProcessor::L_DEST);
    auto *par = panel.proc.param(prm);
    int n = FkProcessor::destNames().size(), c = (int)std::lround(par->convertFrom0to1(par->getValue()));
    c = (c + (wd.deltaY > 0 ? n - 1 : 1)) % n;
    panel.proc.setNorm(prm, par->convertTo0to1((float)c));
    panel.touched(prm);
}

/* ------------------------------------------------------------------------------- proc lamps --- */
void ProcLamps::paint(juce::Graphics &g)
{
    auto &F = Fonts::get();
    const int cur = FK_ALGOS[panel.proc.algo()].proc;
    static const char *const N[3] = { "DUNGEON", "REFLEKTA", "DISPERSOR" };
    for (int i = 0; i < 3; i++) {
        float cy = 18.0f + (float)i * 36.0f, cx = 14.0f, r = 5.5f;
        g.setColour(Colour(0xff000000)); g.fillEllipse(cx - r - 1.5f, cy - r - 1.5f, 2 * r + 3, 2 * r + 3);
        if (i == cur) {
            g.setColour(Panel::RED.withAlpha(0.22f)); g.fillEllipse(cx - r * 2.6f, cy - r * 2.6f, r * 5.2f, r * 5.2f);
            juce::ColourGradient lit(Colour(0xffffd2c0), cx - 1.5f, cy - 2, Panel::RED, cx + r, cy + r, true);
            g.setGradientFill(lit);
        } else {
            juce::ColourGradient off(Colour(0xff5a1210), cx - 1.5f, cy - 2, Colour(0xff1c0302), cx + r, cy + r, true);
            g.setGradientFill(off);
        }
        g.fillEllipse(cx - r, cy - r, 2 * r, 2 * r);
        g.setColour(Colour(0x50ffffff)); g.fillEllipse(cx - 2.4f, cy - 3.6f, 2.8f, 1.9f);
        g.setFont(F.label(13.0f * Fonts::printScale));
        g.setColour(i == cur ? Panel::CHROME : C_DIM);
        fk_art::italicText(g, N[i], { cx + 14.0f, cy - 9.0f, (float)getWidth() - cx - 14.0f, 18.0f }, juce::Justification::left, 0.2f);
    }
}

/* ----------------------------------------------------------------------------------- meters --- */
void Meters::paint(juce::Graphics &g)
{
    /* the output as the car's bar graphs: green, then yellow, then red; a cream scale printed under them */
    auto &F = Fonts::get();
    auto box = getLocalBounds().toFloat();
    const int N = 22;
    const Colour CREAM(0xffe8dcb0), GREEN(0xff39ff6e), YEL(0xffffd23a);
    const float lw = (box.getWidth() - 20.0f) / (float)N;
    g.setFont(F.heading(10.0f));
    for (int c = 0; c < 2; c++) {
        float y = box.getY() + 2.0f + (float)c * 13.0f;
        g.setColour(CREAM.withAlpha(0.8f));
        g.drawText(c == 0 ? "L" : "R", juce::Rectangle<float>(box.getX(), y - 2.0f, 12.0f, 12.0f), juce::Justification::centred, false);
        float lv = c == 0 ? l : r;
        float db = lv > 1e-5f ? 20.0f * std::log10(lv) : -100.0f;
        for (int i = 0; i < N; i++) {
            float th = -42.0f + 42.0f * (float)i / (float)(N - 1);
            bool on = db >= th;
            if (i == N - 1) on = clipHold > 0.0f;
            juce::Rectangle<float> b(box.getX() + 18.0f + (float)i * lw, y, lw - 2.0f, 8.0f);
            Colour col = i >= N - 4 ? Panel::RED : i >= N - 9 ? YEL : GREEN;
            g.setColour(on ? col : col.withMultipliedBrightness(0.13f)); g.fillRect(b);
            if (on) { g.setColour(col.withAlpha(0.18f)); g.fillRect(b.expanded(1.5f)); }
        }
    }
    float sy = box.getY() + 27.0f;
    g.setColour(CREAM.withAlpha(0.55f));
    g.drawHorizontalLine((int)sy, box.getX() + 18.0f, box.getX() + 18.0f + lw * (float)N - 2.0f);
    g.setFont(F.heading(8.5f));
    for (int i = 0; i <= N; i += 3) {
        float x = box.getX() + 18.0f + (float)i * lw - 1.0f;
        g.fillRect(x, sy, 1.0f, i % 6 == 0 ? 4.0f : 2.5f);
    }
    for (auto [i, t] : std::vector<std::pair<int, const char *>>{ { 0, "-42" }, { 11, "-21" }, { 18, "-8" }, { 22, "0" } }) {
        float x = box.getX() + 18.0f + (float)i * lw - 1.0f;
        g.drawText(t, juce::Rectangle<float>(x - 12.0f, sy + 3.0f, 24.0f, 10.0f), juce::Justification::centred, false);
    }
}

void Grime::paint(juce::Graphics &g)
{
    paintFitted(g, *this, img, fit, settle);
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(FkProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    /* PHONE: the phone remote's QR code, in the header between the scanner bar and the plaque */
    phone = proc.remote.makeButton(juce::Colour(0xffdcdcdc), juce::Colour(0xff19191b));
    phone->setBounds(1135, 58, 108, 28);              /* in the middle between the bar and the plaque, level with both */
    addAndMakeVisible(*phone);
    face = fk_art::lacquer(W, H);
    console = fk_art::dashboard(1556, 306);
    tag = swtd::soft(juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    std::vector<fk_art::UseSpot> spots;
    for (auto *k : knobs) spots.push_back({ k->centre(), k->diameter() * 0.5f, k->use, false });
    grime.img = fk_art::grime(W, H, 1.5f, 0x5EED5u, spots);
    light.img = fk_art::light(W, H, 1.0f);
    light.setBounds(0, 0, W, H);
    addAndMakeVisible(light);                 /* (the light falls on everything: over the hardware too) */
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz(40);
}

static float useOf(int p)
{
    switch (p) {
    case P_MORPH: case P_FIELD: return 1.0f;
    case P_SEED: return 0.9f;
    case P_SCAN: return 0.8f;
    case P_FEED: return 0.7f;
    case P_WARP: case P_FORM: case P_TIME: return 0.6f;
    case P_MIX: case P_CELL: case P_VMIX: return 0.5f;
    case P_SPAN: case P_FUSE: case P_REL: case P_VDECAY: return 0.4f;
    case P_DRIFT: case P_ATK: case P_LEVEL: case P_VX: case P_VFILT: return 0.3f;
    case P_WIDTH: case P_VDEPTH: return 0.15f;
    default: return 0.1f;
    }
}

Knob *Panel::knob(int param, const char *label, Knob::Size s, int x, int y)
{
    auto k = std::make_unique<Knob>(*this, param, label, s);
    k->use = useOf(param);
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
    b->setBounds(r.expanded((int)Button::PAD));
    auto *bp = b.get();
    addAndMakeVisible(*b);
    controls.push_back(std::move(b));
    return bp;
}

void Panel::build()
{
    using K = Knob;
    /* FIKH-ST's own layout (not the module's): three bays left to right, as an instrument cluster.
       GENERATOR: the sound and its filter, two rows, the big knob first */
    knob(P_MORPH, "MORPH", K::LARGE, 140, 300);
    knob(P_WARP, "WARP", K::MEDIUM, 310, 300);
    knob(P_SPAN, "SPAN", K::MEDIUM, 450, 300);
    knob(P_FIELD, "FIELD", K::LARGE, 140, 560);
    knob(P_FUSE, "FUSE", K::MEDIUM, 310, 560);
    knob(P_DRIFT, "DRIFT", K::MEDIUM, 450, 560);
    /* PROCESSOR: the delay, the big knobs at the far ends */
    knob(P_MIX, "MIX", K::MEDIUM, 1150, 300);
    knob(P_FEED, "FEED", K::MEDIUM, 1290, 300);
    knob(P_TIME, "TIME", K::LARGE, 1460, 300);
    knob(P_FORM, "FORM", K::LARGE, 1180, 560);
    knob(P_CELL, "CELL", K::MEDIUM, 1350, 560);
    procLamps.setBounds(1418, 500, 140, 120); addAndMakeVisible(procLamps);
    /* ALGORITHM: the display on top, under it the selector (a rotary switch, the bank buttons) and the windows of SEED and
       SCAN, at the bottom their two encoders */
    display.setBounds(566, 196, 478, 112); addAndMakeVisible(display);
    {
        auto s = std::make_unique<Selector>(*this);
        int side = (int)s->diameter() + 86;
        s->setBounds(668 - side / 2, 428 - side / 2, side, side);
        knobs.push_back(s.get());
        addAndMakeVisible(*s);
        controls.push_back(std::move(s));
        for (int b = 0; b < 3; b++) {
            auto *bb = button(Button::ACTION, FkProcessor::X_ALGO, juce::String(b + 1).toRawUTF8(), RED, { 800, 370 + b * 44, 54, 36 });
            bb->small = true;
            bb->use = b == 0 ? 0.7f : b == 1 ? 0.45f : 0.25f;
            bb->lit = [this, b] { return bankOf(proc.algo()) == b; };
            bb->onPress = [this, b](const juce::ModifierKeys &) {
                int a = proc.algo();
                if (bankOf(a) != b) { proc.selectAlgo(algoAt(b, posOf(a))); touched(FkProcessor::X_ALGO); }
            };
        }
    }
    seedWin.setBounds(912, 360, 112, 44); addAndMakeVisible(seedWin);
    scanWin.setBounds(906, 432, 124, 92);   /* (the voice box: room to breathe) */ addAndMakeVisible(scanWin);
    knob(P_SEED, "SEED", K::ENCODER, 700, 600);
    knob(P_SCAN, "SCAN", K::ENCODER, 910, 600);
    scanner.setBounds(540, 40, 520, 64); addAndMakeVisible(scanner);
    /* the console: the VCA and motion */
    int x0 = 78;                    /* the five in the middle of their bay, up and down too */
    for (auto [prm, name] : std::vector<std::pair<int, const char *>>{ { P_ATK, "ATTACK" }, { P_REL, "RELEASE" }, { P_GLIDE, "GLIDE" }, { P_WIDTH, "WIDTH" }, { P_LEVEL, "LEVEL" } }) {
        knob(prm, name, K::SMALL, x0, 900);
        x0 += 105;
    }
    /* perform */
    auto *hold = button(Button::SWITCH, FkProcessor::X_HOLD, "HOLD", AMBER, { 586, 800, 104, 58 });
    hold->sub = "DRONE";
    hold->use = 1.0f;
    auto *frz = button(Button::SWITCH, FkProcessor::X_FREEZE, "FREEZE", AMBER, { 696, 800, 104, 58 });
    frz->sub = "ENDLESS";
    frz->use = 0.6f;
    auto *dice = button(Button::ACTION, FkProcessor::X_HOLD, "DICE", AMBER, { 806, 800, 104, 58 });
    dice->sub = "SHIFT: DEEP";
    dice->use = 0.9f;
    dice->onPress = [this](const juce::ModifierKeys &m) { proc.dice(m.isShiftDown() || m.isPopupMenu()); touched(P_SEED); };
    auto *init = button(Button::ACTION, FkProcessor::X_HOLD, "INIT", AMBER, { 916, 800, 104, 58 });
    init->sub = "FACTORY";
    init->use = 0.3f;
    init->onPress = [this](const juce::ModifierKeys &) { proc.factory(); touched(FkProcessor::X_ALGO); };
    for (int s = 0; s < FkProcessor::NSNAP; s++) {
        static const Colour KEYPAD[4] = { RED, Colour(0xff39e06a), AMBER, Colour(0xffff7a1a) };   /* (red, green, yellow, orange: the console keypad) */
        auto *b = button(Button::ACTION, FkProcessor::X_HOLD, juce::String(s + 1).toRawUTF8(), KEYPAD[s % 4], { 586 + s * 48, 896, 44, 40 });
        b->small = true;
        b->square = true;                                              /* (square, as the console keypad) */
        b->use = s < 4 ? 0.55f - 0.08f * (float)s : 0.2f;            /* the first ones used most */
        b->lit = [this, s] { return proc.snapUsed(s); };
        b->blink = [this, s] { return proc.lastSnap == s && proc.snapUsed(s); };
        b->onPress = [this, s](const juce::ModifierKeys &m) {
            if (storeArmed || m.isShiftDown()) { proc.storeSnap(s); storeArmed = false; }
            else proc.recallSnap(s);
            touched(FkProcessor::X_ALGO);
            for (auto &c : controls) c->repaint();
        };
    }
    auto *store = button(Button::ACTION, FkProcessor::X_HOLD, "STORE", C_WHITE, { 970, 896, 54, 40 });
    store->small = true;
    store->square = true;
    store->use = 0.45f;
    store->lit = [this] { return storeArmed; };
    store->blink = [this] { return storeArmed; };
    store->onPress = [this](const juce::ModifierKeys &) { storeArmed = !storeArmed; };
    auto *tg = button(Button::SWITCH, FkProcessor::X_TGLOBAL, "TIME GLOBAL", AMBER, { 586, 966, 124, 40 });
    tg->small = true;
    meters.setBounds(724, 962, 300, 44); addAndMakeVisible(meters);
    /* the LFO band: four LFOs, each RATE, DEPTH, its wave and target, SHAPE, SYNC */
    for (int k = 0; k < 4; k++) {
        const int x0 = 22 + k * 389, y0 = (int)MOD_Y;
        auto v = std::make_unique<LfoView>(*this, k);
        v->setBounds(x0 + 20, y0 + 40, 208, 74);
        addAndMakeVisible(*v);
        lfoViews.push_back(std::move(v));
        auto *sh = button(Button::CYCLE, FkProcessor::lfoParam(k, FkProcessor::L_SHAPE), "SHAPE", RED, { x0 + 18, y0 + 128, 118, 44 });
        sh->small = true;
        sh->use = 0.25f;
        auto *sy = button(Button::SWITCH, FkProcessor::lfoParam(k, FkProcessor::L_SYNC), "SYNC", AMBER, { x0 + 142, y0 + 128, 88, 44 });
        sy->small = true;
        sy->use = 0.15f;
        knob(FkProcessor::lfoParam(k, FkProcessor::L_RATE), "RATE", K::SMALL, x0 + 272, y0 + 84);
        knob(FkProcessor::lfoParam(k, FkProcessor::L_DEPTH), "DEPTH", K::SMALL, x0 + 348, y0 + 84)->bipolar = true;
    }
    /* the reverb */
    for (int m = 0; m < 5; m++)
    {
        auto *mb = button(Button::RADIO, P_VMODE, FK_VMODE_NAME[m], RED, { 1072 + m * 96, 800, 90, 46 }, m);
        mb->small = true;
        mb->use = m == 0 ? 0.7f : m == 1 ? 0.5f : 0.3f;
    }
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
    if (size < 17.0f) size = juce::jmin(17.0f, size * juce::jmax(1.32f, Fonts::printScale));   /* (the small names larger: readable at 100 %) */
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
        float s = d + 30.0f;
        juce::Rectangle<float> box(c.x - s * 0.5f, c.y - s * 0.5f, s, s);
        g.setOpacity(1.0f);
        g.drawImage(fk_3d::knob(d, 2.0f), box);
        g.drawImage(fk_art::knobWear(d, (juce::uint32)(k->param * 7919 + 13), k->use), box);
        if (k->size == Knob::LARGE && dynamic_cast<Selector *>(k) == nullptr) {   /* a cream scale printed round it, as on the car's dash */
            const Colour CREAM(0xffe8dcb0);
            const float r0 = d * 0.5f + 21.0f;
            g.setColour(CREAM.withAlpha(0.5f));
            for (int i = 0; i <= 10; i++) {
                float aa = -0.75f * PI + 1.5f * PI * (float)i / 10.0f, l = i % 5 == 0 ? 6.0f : 3.5f;
                g.drawLine(c.x + std::sin(aa) * r0, c.y - std::cos(aa) * r0, c.x + std::sin(aa) * (r0 + l), c.y - std::cos(aa) * (r0 + l), 1.0f);
            }
            g.setFont(Fonts::get().heading(10.0f));
            for (int i : { 0, 5, 10 }) {
                float aa = -0.75f * PI + 1.5f * PI * (float)i / 10.0f, rr = r0 + 14.0f;
                g.drawText(juce::String(i), juce::Rectangle<float>(c.x + std::sin(aa) * rr - 10.0f, c.y - std::cos(aa) * rr - 6.0f, 20.0f, 12.0f), juce::Justification::centred, false);
            }
        }
        float below = d * 0.5f + (k->size == Knob::SMALL ? 22.0f : k->size == Knob::ENCODER ? 22.0f : 30.0f);
        paintLabel(g, k->label, { c.x, c.y + below }, k->size != Knob::SMALL, k->size == Knob::SMALL ? 12.5f : k->size == Knob::MEDIUM ? 16.0f : 19.0f);
    }
}

/* the panel's picture, kept at the window's size: a repaint only copies its spot. Only stretched while the size is still
 * changing (the window dragged, a section coming up) */
void Panel::paint(juce::Graphics &g)
{
    const float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    const bool big = sc > 2.5f;                         /* (a section under the zoom on a dense screen: too large to keep) */
    const auto now = juce::Time::getMillisecondCounter();
    if (std::abs(sc - keptWant) > 0.0005f) { keptWant = sc; keptSince = now; }
    if (!big && (kept.isNull() || std::abs(sc - keptScale) > 0.0005f)) {
        if (!kept.isNull() && now - keptSince < 200) {
            g.drawImageTransformed(kept, juce::AffineTransform::scale(1.0f / keptScale));
            juce::Component::SafePointer<Panel> self(this);
            juce::Timer::callAfterDelay(220, [self] { if (self != nullptr) self->repaint(); });
            return;
        }
        kept = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil((float)getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)getHeight() * sc)), true);
        keptScale = sc;
        juce::Graphics q(kept);
        q.addTransform(juce::AffineTransform::scale(sc));
        paintAll(q);
    }
    if (big) { paintAll(g); return; }
    g.drawImageTransformed(kept, juce::AffineTransform::scale(1.0f / sc));
}

void Panel::paintAll(juce::Graphics &g)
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
    /* the LFO band under it: the same matte dashboard, four bays */
    {
        juce::Rectangle<float> mb(22.0f, MOD_Y, 1556.0f, MOD_H);
        g.setColour(Colour(0xff000000)); g.fillRoundedRectangle(mb.expanded(3.0f), 10.0f);
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path cp; cp.addRoundedRectangle(mb, 8.0f);
            g.reduceClipRegion(cp);
            g.drawImage(console, mb, juce::RectanglePlacement::fillDestination);
            juce::ColourGradient sh(Colour(0xc0000000), 0, mb.getY(), Colour(0x00000000), 0, mb.getY() + 22.0f, false);
            g.setGradientFill(sh); g.fillRect(mb);
        }
        fk_art::chrome(g, { 22.0f, MOD_Y - 8.0f, 1556.0f, 4.0f }, 1.5f);
        for (int k = 1; k < 4; k++) {
            float x = 22.0f + (float)k * 389.0f;
            g.setColour(Colour(0xff000000)); g.fillRect(x - 1.5f, MOD_Y + 16.0f, 3.0f, MOD_H - 32.0f);
            g.setColour(Colour(0x30ffffff)); g.fillRect(x + 1.5f, MOD_Y + 16.0f, 1.0f, MOD_H - 32.0f);
        }
    }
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
    for (int k = 0; k < 4; k++)
        title("LFO " + juce::String(k + 1), 22.0f + (float)k * 389.0f + 20.0f, MOD_Y + 14.0f, 350.0f);
    g.setFont(F.heading(9.5f));
    g.setColour(Colour(0xff5c6066));

    /* the top: the name in chrome, the line under it */
    {
        auto f = F.label(76.0f).withExtraKerningFactor(0.04f);
        auto p = fk_art::textPath(f, "FIKH-ST", 56.0f, 88.0f, 0.24f);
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
        sw.startNewSubPath(54.0f, 100.0f);
        sw.lineTo(b.getRight() + 30.0f, 98.0f);
        sw.lineTo(b.getRight() + 8.0f, 103.0f);
        sw.lineTo(48.0f, 104.0f);
        sw.closeSubPath();
        g.setColour(RED.withAlpha(0.22f)); g.fillPath(sw, juce::AffineTransform::translation(0, 0.5f).scaled(1.0f, 1.0f));
        g.setColour(RED); g.fillPath(sw);
    }
    g.setFont(F.heading(11.0f));
    g.setColour(LABEL);
    fk_art::italicText(g, "STEREO SYNTHESIS VOICE  +  PROCESSOR", { 58.0f, 108.0f, 400.0f, 14.0f }, juce::Justification::left, 0.2f);
    if (tag.isValid()) {
        float tw = 230.0f, th = tw * (float)tag.getHeight() / (float)tag.getWidth();
        g.drawImage(tag, juce::Rectangle<float>(1318.0f, 58.0f, tw, th), juce::RectanglePlacement::centred);
    }
    g.setFont(F.heading(10.5f));
    g.setColour(C_DIM);
    g.drawText("22 ALGORITHMS  /  3 BANKS", 1318, 98, 230, 14, juce::Justification::right);
    fk_art::chrome(g, { 22.0f, 146.0f, 1556.0f, 4.0f }, 1.5f);

    /* the three bays: their names, engraved dividers between them */
    title("GENERATOR", 44.0f, 166.0f, 480.0f);
    title("ALGORITHM", 566.0f, 166.0f, 478.0f);
    title("PROCESSOR", 1086.0f, 166.0f, 470.0f);
    for (float x : { 545.0f, 1065.0f }) {
        g.setColour(Colour(0xff000000)); g.fillRect(x - 1.0f, 186.0f, 2.0f, 540.0f);
        g.setColour(Colour(0x26ffffff)); g.fillRect(x + 1.0f, 186.0f, 1.0f, 540.0f);
        g.setColour(RED.withAlpha(0.7f)); g.fillEllipse(x - 2.5f, 181.0f, 5.0f, 5.0f);
    }
    /* the labels of the selector */
    g.setFont(F.heading(10.5f * Fonts::printScale));
    g.setColour(C_DIM);
    g.drawText("BANK", 797, 344, 60, 16, juce::Justification::centred);
    paintLabel(g, "SEED", { 968.0f, 346.0f }, false, 13.0f);
    paintLabel(g, "SCAN", { 968.0f, 418.0f }, false, 13.0f);
    g.setFont(F.heading(9.5f * Fonts::printScale));
    g.setColour(Colour(0xff6a6f75));
    g.drawText("CLICK OR SCROLL: ALGORITHM", 566, 312, 478, 14, juce::Justification::centred);
    /* the life on the surface: on the lacquer and the console, under the knobs and the hardware (never over them) */
    g.setOpacity(1.0f);
    g.drawImage(grime.img, getLocalBounds().toFloat());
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
    /* everything else only when it would look different */
    auto news = [this](int i, const juce::String &now) { while (seen.size() <= i) seen.add({}); if (seen[i] == now) return false; seen.set(i, now); return true; };
    auto lamps = [](float x) { return juce::String(x > 1e-5f ? (int)std::floor((20.0f * std::log10(x) + 42.0f) * 0.5f) : -99); };
    if (news(0, lamps(meters.l) + "|" + lamps(meters.r) + (meters.clipHold > 0.0f ? "c" : ""))) meters.repaint();
    const int algo = proc.algo();
    for (auto &c : controls) {
        auto *b = dynamic_cast<Button *>(c.get());
        auto *sel = dynamic_cast<Selector *>(c.get());
        const int p = std::min(c->param, (int)FK_NP);
        const float m = c->param < FK_NP ? proc.modNow[c->param].load() : 0.0f;
        bool again = c->changed() || (!b && std::abs(m - modSeen[p]) > 0.002f);
        if (sel && sel->shown != algo) { sel->shown = algo; again = true; }
        if (b) if (auto l = b->look(); l != b->shown) { b->shown = l; again = true; }
        if (again) c->repaint();
    }
    for (int i = 0; i < FK_NP; i++) { const float m = proc.modNow[i].load(); if (std::abs(m - modSeen[i]) > 0.002f) modSeen[i] = m; }
    int k = 1;
    for (auto &v : lfoViews) if (news(k++, v->look())) v->repaint();
    if (news(k++, juce::String((int)std::lround(proc.norm(P_SEED) * 127.0f)))) seedWin.repaint();
    const bool heard = lv * 3.0f > 0.02f;
    if (news(k++, heard ? "1" : "0") || heard) scanWin.repaint();
    if (news(k++, juce::String(algo))) procLamps.repaint();
    const bool touch = lastTouched >= 0 && juce::Time::getMillisecondCounter() - touchedAt < 1600u;
    float most = 0.0f;
    for (int i = 0; i < FkProcessor::SCOPE; i += 7) most = std::max(most, std::abs(proc.scope[i]));
    const bool moves = most > 0.004f;                                              /* (less than a dot of the trace) */
    juce::String text = juce::String(algo) + "|" + juce::String(proc.note.load()) + (proc.norm(FkProcessor::X_HOLD) > 0.5f ? "h" : "") + (proc.norm(FkProcessor::X_FREEZE) > 0.5f ? "f" : "") + (moves ? "m" : "");
    if (touch) text << "|" << lastTouched << "|" << proc.paramText(lastTouched);
    if (news(k++, text) || moves) display.repaint();
}

/* ----------------------------------------------------------------------------------- editor --- */
FkEditor::FkEditor(FkProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    Fonts::printScale = 1.3f;            /* (the desktop panel's print larger: readable on a 1080p screen, the window at ~69 %) */
    Fonts::headingScale = 1.3f;
    /* (never set: 70 % of the screen at most - a DAW puts its own frame round it - and never over the panel's own size) */
    float s = proc.uiScale.load();
    if (s <= 0.0f) {
        auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
        if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            area = d->userArea;
        s = juce::jmin(0.7f * (float)area.getWidth() / (float)Panel::W, 0.7f * (float)area.getHeight() / (float)Panel::H, 1.0f);
    }
    s = juce::jlimit(0.4f, 1.5f, s);
    addAndMakeVisible(panel);
    zoom.setSections(Panel::zoomSections());   /* (the section zoom: a click on a part's name) */
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)Panel::W / Panel::H);
    setResizeLimits(Panel::W * 2 / 5, Panel::H * 2 / 5, Panel::W * 3 / 2, Panel::H * 3 / 2);
    ready = true;
    setSize((int)std::lround(Panel::W * s), (int)std::lround(Panel::H * s));
    help.withManual(kManual, juce::String::fromUTF8("FIKH-ST"));
    addAndMakeVisible(help);
    help.place(0.7898f, 0.0558f, 0.014f);   /* ? + Ko-fi level with PHONE, centred between PHONE and the logo */
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<fk_ui::Control *>(&c)) { int i = k->param; if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); f.label = k->label; if (dynamic_cast<fk_ui::Button *>(&c) && k->param == FkProcessor::X_ALGO) f.label = "BANK"; }
        return f;
    });
}

FkEditor::~FkEditor() { FkProcessor::rememberScale(proc.uiScale.load()); }

void FkEditor::resized()
{
    help.place(0.7898f, 0.0558f, 0.014f);   /* ? + Ko-fi level with PHONE, centred between PHONE and the logo */
    float s = (float)getWidth() / (float)Panel::W;
    zoom.resized();                          /* (the panel's scale, or the zoomed part's) */
    if (ready) proc.uiScale.store(s);
}

/* the section zoom's sections: the console's three parts (paint: their names, red, over a line) */
std::vector<szoom::Section> Panel::zoomSections()
{
    struct S {
        const char *t;
        float x, x0, x1;
    };
    const S secs[] = {{"VCA  /  MOTION", 44.0f, 22.0f, 555.0f}, {"PERFORM", 586.0f, 555.0f, 1046.0f}, {"VERB", 1072.0f, 1046.0f, 1578.0f}};
    std::vector<szoom::Section> v;
    auto f = Fonts::get().heading(12.5f);
    for (auto &s : secs) {
        float tw = juce::GlyphArrangement::getStringWidth(f, s.t) + 6.0f;
        v.push_back({{s.x0, 752.0f, s.x1 - s.x0, 306.0f}, {s.x - 2.0f, 768.0f, tw + 16.0f, 16.0f}});
    }
    for (int k = 0; k < 4; k++) {                /* the LFO band: each LFO's bay */
        float x0 = 22.0f + (float)k * 389.0f, tw = juce::GlyphArrangement::getStringWidth(f, "LFO 1") + 6.0f;
        v.push_back({{x0, MOD_Y, 389.0f, MOD_H}, {x0 + 18.0f, MOD_Y + 14.0f, tw + 16.0f, 16.0f}});
    }
    {                                            /* the three bays at the top (after the others: the manual's pictures count them so) */
        const S top[] = {{"GENERATOR", 44.0f, 22.0f, 545.0f}, {"ALGORITHM", 566.0f, 545.0f, 1065.0f}, {"PROCESSOR", 1086.0f, 1065.0f, 1578.0f}};
        for (auto &s : top) {
            float tw = juce::GlyphArrangement::getStringWidth(f, s.t) + 6.0f;
            v.push_back({{s.x0, 156.0f, s.x1 - s.x0, 584.0f}, {s.x - 2.0f, 166.0f, tw + 16.0f, 16.0f}});
        }
    }
    return v;
}

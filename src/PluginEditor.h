/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* FIKH-ST's panel: an 80s night-drive dashboard. Deep black lacquer with chrome trim, a red scanner sweeping across
 * the top while it sounds, knobs ringed with red lamps, a dot-matrix display, a detented rotary selector and bank buttons for the
 * algorithm, backlit buttons in the matte console below. Its own layout, three bays as an instrument cluster: the
 * GENERATOR on the left (MORPH, WARP, SPAN, FIELD, FUSE, DRIFT), the ALGORITHM in the middle (the display, the selector
 * and the bank buttons, SEED and SCAN), the PROCESSOR on the right (MIX, FEED, TIME, FORM, CELL and its lamps); below
 * them the console with what the FM-1 hides in its pages: the VCA and motion, HOLD, FREEZE, DICE, INIT,
 * eight snapshots, the VOL meters, and the reverb. Drawn at 1600 x 1080 and scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "../common/SwtdPicture.h"

namespace fk_ui {

struct Fonts {
    juce::Typeface::Ptr semi, bold, mono;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heading(float h) const;
    juce::Font mono_(float h) const;
    /* the print's size: the desktop panel prints its small titles and legends larger than set, readable at the
     * window's usual size; pictures made of the panel alone keep 1 */
    static inline float printScale = 1.0f, headingScale = 1.0f;
};

struct UiResources {
    UiResources() = default;
    ~UiResources();
};

class Panel;

/* a drawing that never changes, kept as a picture at the screen's size */
struct Kept {
    template <class F> void draw(juce::Graphics &g, juce::Rectangle<float> r, F &&paint)
    {
        const float sc = juce::jlimit(0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int w = juce::jmax(1, (int)std::ceil(r.getWidth() * sc)), h = juce::jmax(1, (int)std::ceil(r.getHeight() * sc));
        if (img.getWidth() != w || img.getHeight() != h || std::abs(made - sc) > 0.0005f) {
            made = sc;
            img = swtd::picture(juce::Image::ARGB, w, h, true);
            juce::Graphics q(img);
            q.addTransform(juce::AffineTransform::translation(-r.getX(), -r.getY()).scaled(sc));
            paint(q);
        }
        g.setOpacity(1.0f);
        g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / sc).translated(r.getX(), r.getY()));
    }
    juce::Image img;
    float made = 0;
};

/* a control bound to a parameter: the host's menu on a right click (MIDI learn, automation) */
class Control : public juce::Component
{
public:
    Control(Panel &p, int param, juce::String label);
    float value() const;                     /* 0..1 */
    void setValue(float v);
    void begin();
    void end();
    bool changed();
    juce::String label;
    int param;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Panel &panel;
    float drawn = -100.0f;
};

/* a knob: its lamp ring (from the middle for the bipolar ones), its pointer; the knob itself is part of the panel */
class Knob : public Control
{
public:
    enum Size { SMALL, MEDIUM, LARGE, ENCODER };
    Knob(Panel &p, int param, juce::String label, Size s);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter() const;
    /* (the knob itself and 8 px round it: the rows stand 70 apart, the room for the shadow is wider than that) */
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({ (float)x, (float)y }) <= diameter() * 0.5f + 8.0f; }
    juce::Point<float> centre() const { return getBounds().getCentre().toFloat(); }
    Size size;
    float use = 0.3f;                        /* how much it gets turned (its wear) */
    bool bipolar = false, stepped = false;
    int steps = 0;
private:
    float startV = 0;
};

/* the algorithm selector: a big detented rotary switch, nine positions engraved around it (BANK 3 uses four of them);
   drag, scroll, or click a number. The three BANK buttons beside it pick the bank */
class Selector : public Knob
{
public:
    explicit Selector(Panel &p);
    bool hitTest(int, int) override { return true; }   /* (the numbers round it can be clicked) */
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override {}
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    int position() const;                    /* 0..8 */
    void step(int by);                       /* to the next position the bank has */
    void clickAt(juce::Point<float> p);      /* a click: on a number, to it; elsewhere nothing */
    static float angleOf(int pos);
    int shown = -1;
private:
    int dragFrom = 0, dragSteps = 0;
    bool dragged = false;
};

/* a backlit button: a switch (a parameter), one value of a choice (radio), or an action */
class Button : public Control
{
public:
    enum Kind { SWITCH, RADIO, ACTION, CYCLE };
    Button(Panel &p, Kind k, int param, juce::String label, juce::Colour lamp, int radioValue = 0);
    std::function<void(const juce::ModifierKeys &)> onPress;
    std::function<bool()> lit, blink;
    juce::String sub;                        /* small print under the label */
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    /* (a click counts on the key itself, not on the room for its shadow: that lies over the next key) */
    bool hitTest(int x, int y) override { return getLocalBounds().reduced((int)PAD - 2).contains(x, y); }
    bool isLit() const;
    juce::String look() const;               /* what it shows: painted again only when that changed */
    juce::String shown;
    Kind kind;
    juce::Colour lamp;
    int radioValue;
    bool small = false;
    bool square = false;      /* a square key (the snapshot pad) instead of a round 80s lens */
    float use = 0.0f;                        /* how much it gets pressed: its cap polished, its print rubbed */
    static constexpr float PAD = 10.0f;      /* (room around it for the bezel's shadow and the light it leaks) */
};

/* the dot-matrix display: the algorithm (or the control being turned), and the output's trace */
class Display : public juce::Component
{
public:
    explicit Display(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
private:
    Panel &panel;
    juce::Image grid;
};

/* the scanner: red lamps behind smoked glass, the light sweeping to and fro while FIKH-ST sounds */
class Scanner : public juce::Component
{
public:
    explicit Scanner(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void advance(float dt, float level, bool sounding);
    static constexpr int N = 12;
    float lamp[N] = {};
    int n = N;                 /* lamps in use */
    bool kitt = false;         /* the car scanner: sweeps at its own pace, whatever plays */
private:
    Panel &panel;
    Kept housing, lens;
    float pos = 0.0f, dir = 1.0f;
};

/* SEED's window (the throw's number) and SCAN's (red stripes), as above the module's encoders */
class Window : public juce::Component
{
public:
    Window(Panel &p, int prm) : panel(p), param(prm) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
private:
    Panel &panel;
    int param;
    juce::Image grid;
};

/* an LFO's little dot-matrix: its wave, where it is now, and where it goes (a click: the target; scroll: the next) */
class LfoView : public juce::Component
{
public:
    LfoView(Panel &p, int k) : panel(p), lfo(k) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    juce::String look() const;
private:
    Panel &panel;
    int lfo;
    juce::Image grid;
};

/* which processor the algorithm drives: three lamps, DUNGEON, REFLEKTA, DISPERSOR (shows, takes no clicks) */
class ProcLamps : public juce::Component
{
public:
    explicit ProcLamps(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
private:
    Panel &panel;
};

/* the VOL meters: left and right, red lamps; the last lamp is the clip */
class Meters : public juce::Component
{
public:
    explicit Meters(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    float l = 0, r = 0, clipHold = 0;
private:
    Panel &panel;
};

/* a picture over the whole component, kept at the window's size: a repaint only copies its spot */
inline void paintFitted(juce::Graphics &g, juce::Component &c, const juce::Image &img, juce::Image &fit, swtd::Settle &settle)
{
    if (!img.isValid()) return;
    const float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), h = juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc));
    if (sc > 2.5f) { g.drawImage(img, c.getLocalBounds().toFloat()); return; }
    if (settle.due(fit.isNull(), (float)fit.getWidth(), (float)w, [&c] { c.repaint(); })) {
        fit = swtd::picture(juce::Image::ARGB, w, h, true);
        juce::Graphics q(fit);
        q.addTransform(juce::AffineTransform::scale(sc));
        q.drawImage(img, c.getLocalBounds().toFloat());
    }
    const float k = (float)c.getWidth() * sc / (float)w;
    g.drawImageTransformed(fit, juce::AffineTransform::scale(fit.getWidth() == w ? 1.0f / sc : k * (float)w / (float)fit.getWidth() / sc));
}

class Light : public juce::Component
{
public:
    Light() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { paintFitted(g, *this, img, fit, settle); }
    juce::Image img, fit;
    swtd::Settle settle;
};

class Grime : public juce::Component
{
public:
    Grime() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    juce::Image img, fit;
    swtd::Settle settle;
};

class Panel : public juce::Component, private juce::Timer
{
public:
    std::unique_ptr<juce::Component> phone;   /* PHONE: the phone remote's QR code */
    explicit Panel(FkProcessor &p);
    void paint(juce::Graphics &) override;
    void paintAll(juce::Graphics &);
    juce::Image kept;                        /* the panel's picture, and what it was made for */
    float keptScale = 0, keptWant = 0;
    juce::uint32 keptSince = 0;
    void touched(int param);
    void tick(float dt);                     /* one frame: the scanner, the meters, the lamps (the timer; the render tool) */
    FkProcessor &proc;
    int lastTouched = -1;
    juce::uint32 touchedAt = 0;
    juce::uint32 frame = 0;
    bool storeArmed = false;
    static constexpr int W = 1600, H = 1290;
    static constexpr float MOD_Y = 1068.0f, MOD_H = 200.0f;   /* the LFO band, under the console */
    static const juce::Colour RED, AMBER, CHROME, LABEL;
    juce::StringArray seen;                  /* what the display, the windows and the small lamps showed last */
    float modSeen[FK_NP + 1] = {};
    static std::vector<szoom::Section> zoomSections();   /* (the section zoom: the console's three parts) */
private:
    void timerCallback() override;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<Knob *> knobs;
    Display display{ *this };
    Scanner scanner{ *this };
    Window seedWin{ *this, P_SEED }, scanWin{ *this, P_SCAN };
    Meters meters{ *this };
    ProcLamps procLamps{ *this };
    std::vector<std::unique_ptr<LfoView>> lfoViews;
    Grime grime;
    Light light;
    juce::Image face, console, tag;
    double lastTime = 0;
    Knob *knob(int param, const char *label, Knob::Size s, int x, int y);
    Button *button(Button::Kind k, int param, const char *label, juce::Colour lamp, juce::Rectangle<int> r, int radio = 0);
    void build();
    void paintKnobs(juce::Graphics &g);
    void paintLabel(juce::Graphics &g, const juce::String &t, juce::Point<float> c, bool boxed, float size);
};

} // namespace fk_ui

class FkEditor : public juce::AudioProcessorEditor
{
public:
    explicit FkEditor(FkProcessor &);
    ~FkEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff050506)); }
    fk_ui::Panel &getPanel() { return panel; }
private:
    FkProcessor &proc;
    juce::SharedResourcePointer<fk_ui::UiResources> resources;
    fk_ui::Panel panel;
    szoom::Driver zoom{*this, panel, (float)fk_ui::Panel::W, (float)fk_ui::Panel::H, fk_ui::Panel::RED, fk_ui::Panel::RED};   /* (the section zoom) */
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "fikh-st", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "fikh-st" };
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FkEditor)
};

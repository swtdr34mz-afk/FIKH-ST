/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "Art.h"
#include <cmath>
#include <functional>
#include <map>
#include <vector>
#include <thread>

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;
constexpr float LIGHT = -2.36f;          /* the light's direction (radians, 0 = up, clockwise): the top left */

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};
inline juce::uint8 clamp8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }
inline float gauss(float x) { return std::exp(-x * x); }
} // namespace

namespace fk_art {

/* the lacquer: near black with a cool cast, lit from above; the long soft reflections of a showroom's light boxes
 * lie across it (one broad diagonal band, a narrow bright one, a horizon line near the top like a car's hood);
 * in the paint a sparse metallic fleck; the edges fall off */
static void rowsInBands(int H, const std::function<void(int, int)> &fn)
{
    int n = (int)std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
    std::vector<std::thread> th;
    for (int i = 0; i < n; i++) th.emplace_back([&fn, H, i, n] { fn(H * i / n, H * (i + 1) / n); });
    for (auto &t : th) t.join();
}

Image lacquer(int w, int h)
{
    Image img(Image::RGB, (int)(w * SCALE), (int)(h * SCALE), false);
    const int W = img.getWidth(), H = img.getHeight();
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float aspect = (float)w / (float)h;
    rowsInBands(H, [&](int y0, int y1) {
    for (int y = y0; y < y1; y++) {
        Rng rng(0xC0FFEEu ^ ((juce::uint32)y * 2654435761u));
        float fy = (float)y / (float)H;
        for (int x = 0; x < W; x++) {
            float fx = (float)x / (float)W;
            float v = 7.0f + 7.0f * (1.0f - fy);
            float d = fx * aspect * 0.55f - fy * 0.85f;                      /* along the diagonal */
            v += 13.0f * gauss((d + 0.10f) / 0.10f) * (0.55f + 0.45f * gauss((fx - 0.35f) / 0.5f));
            v += 22.0f * gauss((d - 0.38f) / 0.018f) * gauss((fy - 0.30f) / 0.35f);
            v += 6.0f * gauss((d - 0.62f) / 0.06f);
            v += 12.0f * gauss((fy - 0.115f) / 0.012f) * (0.35f + 0.65f * gauss((fx - 0.5f) / 0.42f));   /* the horizon */
            float ex = std::min(fx, 1.0f - fx) * 18.0f, ey = std::min(fy, 1.0f - fy) * 12.0f;
            v *= 0.78f + 0.22f * std::min(1.0f, std::min(ex, ey));
            float n = rng.bi() * 0.7f;
            if (rng.next() < 0.012f) n += 4.0f + rng.next() * 9.0f;          /* a fleck */
            v += n;
            bd.setPixelColour(x, y, Colour(clamp8(v), clamp8(v + 0.6f), clamp8(v * 1.08f + 1.8f)));
        }
    }
    });
    return img;
}

/* the dashboard: matte black plastic with a fine stipple (as moulded), a soft light from above */
Image dashboard(int w, int h)
{
    Image img(Image::RGB, (int)(w * SCALE), (int)(h * SCALE), false);
    const int W = img.getWidth(), H = img.getHeight();
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    Rng rng(0xDA5Bu);
    std::vector<float> row((size_t)W + 2, 0.0f), prev((size_t)W + 2, 0.0f);
    for (int y = 0; y < H; y++) {
        float fy = (float)y / (float)H;
        for (int x = 0; x < W; x++) row[(size_t)x + 1] = rng.bi();
        for (int x = 0; x < W; x++) {
            float fx = (float)x / (float)W;
            float st = (row[(size_t)x] + row[(size_t)x + 1] * 2.0f + row[(size_t)x + 2] + prev[(size_t)x + 1] * 1.5f) / 5.5f;
            float v = 15.0f - 5.0f * fy + 3.0f * gauss((fx - 0.4f) / 0.6f) + st * 3.2f;
            bd.setPixelColour(x, y, Colour(clamp8(v), clamp8(v), clamp8(v + 1.2f)));
        }
        std::swap(row, prev);
    }
    return img;
}

static std::map<long, Image> *knobCache = nullptr;
void releaseCaches() { delete knobCache; knobCache = nullptr; }

/* a knob: the knurled black skirt (each ridge catches the light by its angle), on it a glossy black cap with a
 * chrome ring at its edge; the cap mirrors the room: a crisp highlight at the top left, a soft one below. Each its
 * own: the gloss a hair different, scuffs, now and then a print, specks of dust */
Image knob(float d, juce::uint32 variant)
{
    if (knobCache == nullptr) knobCache = new std::map<long, Image>();
    auto &cache = *knobCache;
    long ck = (long)std::lround(d * 10.0f) * 100000L + (long)(variant % 99991u);
    if (auto it = cache.find(ck); it != cache.end()) return it->second;
    Rng rv(variant * 2654435761u + 0x51EDu);
    float size = d + 30.0f;
    Image img(Image::ARGB, (int)(size * SCALE), (int)(size * SCALE), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    float cx = size * 0.5f, cy = size * 0.5f - 2.0f, R = d * 0.5f;
    juce::Path disc; disc.addEllipse(cx - R, cy - R, d, d);
    juce::DropShadow(Colour(0xc0000000), 11, { 0, 6 }).drawForPath(g, disc);
    juce::DropShadow(Colour(0x90000000), 3, { 0, 2 }).drawForPath(g, disc);
    juce::ColourGradient sk(Colour(0xff1d1e21), cx, cy, Colour(0xff08080a), cx + R, cy, true);
    g.setGradientFill(sk); g.fillPath(disc);
    const int N = (int)(d * 1.6f);
    for (int i = 0; i < N; i++) {
        float a = 2.0f * PI * ((float)i + 0.5f) / (float)N;
        float L = 0.5f + 0.5f * std::cos(a - LIGHT);
        float b = 12.0f + 64.0f * L * L * L;
        if (rv.next() < 0.05f) b = b * 1.4f + 8.0f;
        g.setColour(Colour(clamp8(b), clamp8(b + 1), clamp8(b + 3)));
        float r0 = R * 0.78f, r1 = R - 0.7f;
        g.drawLine(cx + std::sin(a) * r0, cy - std::cos(a) * r0, cx + std::sin(a) * r1, cy - std::cos(a) * r1, 1.0f);
        g.setColour(Colour(0xff050506));
        float a2 = a + PI / (float)N;
        g.drawLine(cx + std::sin(a2) * r0, cy - std::cos(a2) * r0, cx + std::sin(a2) * r1, cy - std::cos(a2) * r1, 0.8f);
    }
    juce::ColourGradient rim(Colour(0x90ffffff), cx - R * 0.7f, cy - R * 0.7f, Colour(0x00ffffff), cx + R * 0.3f, cy + R * 0.3f, false);
    g.setGradientFill(rim); g.drawEllipse(cx - R + 0.6f, cy - R + 0.6f, d - 1.2f, d - 1.2f, 1.0f);
    /* the chrome ring */
    float rr = R * 0.76f;
    juce::ColourGradient cr(Colour(0xfff2f4f6), cx - rr, cy - rr, Colour(0xff2b2d31), cx + rr * 0.6f, cy + rr * 0.8f, false);
    cr.addColour(0.45, Colour(0xff8d9196));
    cr.addColour(0.55, Colour(0xffd6d9dd));
    g.setGradientFill(cr); g.fillEllipse(cx - rr, cy - rr, 2 * rr, 2 * rr);
    /* the cap: glossy black */
    float rc = rr - std::max(1.4f, d * 0.022f);
    juce::Rectangle<float> cap(cx - rc, cy - rc, 2 * rc, 2 * rc);
    const float gl = 1.0f + rv.bi() * 0.08f;
    juce::ColourGradient body(Colour(0xff26272b), cx - rc * 0.4f, cy - rc * 0.5f, Colour(0xff030304), cx + rc * 0.6f, cy + rc, true);
    g.setGradientFill(body); g.fillEllipse(cap);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path cp; cp.addEllipse(cap);
        g.reduceClipRegion(cp);
        /* the room in it: a crisp window top left, a soft glow at the bottom right */
        juce::Path hl;
        hl.addEllipse(cx - rc * 0.82f, cy - rc * 0.92f, rc * 1.15f, rc * 0.62f);
        hl.applyTransform(juce::AffineTransform::rotation(-0.5f, cx - rc * 0.25f, cy - rc * 0.6f));
        juce::ColourGradient hg(Colour(0xffffffff).withAlpha(0.42f * gl), cx - rc * 0.45f, cy - rc * 0.75f,
                                Colour(0x00ffffff), cx - rc * 0.1f, cy - rc * 0.1f, false);
        g.setGradientFill(hg); g.fillPath(hl);
        juce::ColourGradient lo(Colour(0x22ffffff), cx + rc * 0.45f, cy + rc * 0.75f, Colour(0x00ffffff), cx + rc * 0.1f, cy + rc * 0.2f, true);
        g.setGradientFill(lo); g.fillEllipse(cap);
        g.setColour(Colour(0xffffffff).withAlpha(0.7f * gl));            /* the glint */
        g.fillEllipse(cx - rc * 0.55f, cy - rc * 0.62f, rc * 0.12f, rc * 0.08f);
        int n = 2 + (int)(rv.next() * 6.0f);
        for (int i = 0; i < n; i++) {                                     /* fine scuffs */
            float a = rv.next() * 2.0f * PI, r = rc * (0.25f + 0.7f * rv.next()), len = 0.15f + rv.next() * 0.5f;
            juce::Path arc; arc.addCentredArc(cx, cy, r, r, 0.0f, a, a + len, true);
            g.setColour(Colour(0xffffffff).withAlpha(0.04f + 0.06f * rv.next()));
            g.strokePath(arc, juce::PathStrokeType(0.35f));
        }
        if (rv.next() < 0.5f) {                                            /* a print in the gloss */
            float fx = cx + rv.bi() * rc * 0.35f, fy = cy + rv.bi() * rc * 0.35f, fw = rc * (0.6f + 0.4f * rv.next());
            juce::ColourGradient fp(Colour(0x1affffff), fx, fy, Colour(0x00ffffff), fx + fw, fy, true);
            g.setGradientFill(fp); g.fillEllipse(fx - fw, fy - fw * 0.8f, 2 * fw, 1.6f * fw);
            g.setColour(Colour(0x10ffffff));
            for (float r = 1.0f; r < fw; r += 0.8f) g.drawEllipse(fx - r, fy - r * 0.78f, 2 * r, 1.56f * r, 0.22f);
        }
    }
    g.setColour(Colour(0xff000000).withAlpha(0.8f)); g.drawEllipse(cap, 0.7f);
    for (int i = 0, n = 2 + (int)(rv.next() * 5.0f); i < n; i++) {     /* dust */
        float a = rv.next() * 2.0f * PI, r = R * (0.2f + 0.78f * rv.next()), sz = 0.15f + rv.next() * 0.25f;
        g.setColour(Colour(0xffd8d6cf).withAlpha(0.2f + 0.35f * rv.next()));
        g.fillEllipse(cx + std::sin(a) * r - sz, cy - std::cos(a) * r - sz, 2 * sz, 2 * sz);
    }
    cache[ck] = img;
    return img;
}

/* the life in the gloss: prints and smears show on black lacquer more than on anything; a cloth's wipe; scratches
 * (fine swirls, as polish leaves them); dust, denser toward the bottom and the corners; a little lint */
Image grime(int w, int h, float scale, juce::uint32 seed)
{
    Image img(Image::ARGB, (int)((float)w * scale), (int)((float)h * scale), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(seed);
    const float W = (float)w, H = (float)h;
    for (int i = 0, n = 9 + (int)(r.next() * 5.0f); i < n; i++) {
        float x = r.next() * W, y = H * (0.1f + 0.85f * r.next()), len = 30.0f + r.next() * 90.0f, rot = r.bi() * 1.4f;
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(rot, x, y));
        for (int b = 0, nb = 5 + (int)(r.next() * 6.0f); b < nb; b++) {
            float bx = x + (r.next() - 0.5f) * len, by = y + r.bi() * len * 0.12f;
            float rx = 6.0f + r.next() * len * 0.35f, ry = rx * (0.3f + 0.4f * r.next());
            juce::ColourGradient sm(Colour(0x0effffff), bx, by, Colour(0x00ffffff), bx + rx, by, true);
            g.setGradientFill(sm); g.fillEllipse(bx - rx, by - ry, 2 * rx, 2 * ry);
        }
        if (r.next() < 0.5f) {
            for (int a = 0; a < 7; a++) {
                juce::Path arc;
                float rr = len * (0.6f + 0.05f * (float)a);
                arc.addCentredArc(x, y + rr * 0.9f, rr, rr * 0.9f, 0.0f, -0.5f, 0.5f, true);
                g.setColour(Colour(0xffffffff).withAlpha(0.014f + 0.01f * r.next()));
                g.strokePath(arc, juce::PathStrokeType(0.5f + r.next()));
            }
        }
        if (r.next() < 0.6f) {
            float fw = 7.0f + r.next() * 5.0f, cx = x + r.bi() * len * 0.3f, cy = y + r.bi() * 4.0f;
            juce::ColourGradient pg(Colour(0x0dffffff), cx, cy, Colour(0x00ffffff), cx + fw * 1.4f, cy, true);
            g.setGradientFill(pg); g.fillEllipse(cx - fw * 1.2f, cy - fw * 1.6f, fw * 2.4f, fw * 3.2f);
            g.setColour(Colour(0x0bffffff));
            for (float q = 1.0f; q < fw; q += 0.8f) {
                juce::Path ridge;
                ridge.addCentredArc(cx, cy, q, q * 1.35f, 0.0f, -2.6f + r.bi() * 0.2f, 2.6f + r.bi() * 0.2f, true);
                g.strokePath(ridge, juce::PathStrokeType(0.28f));
            }
        }
    }
    for (int i = 0, n = 30 + (int)(r.next() * 20.0f); i < n; i++) {     /* polish swirls */
        float cx = r.next() * W, cy = r.next() * H, rr = 8.0f + r.next() * 60.0f, a = r.next() * 6.28f, len = 0.2f + r.next() * 0.6f;
        juce::Path arc; arc.addCentredArc(cx, cy, rr, rr, 0.0f, a, a + len, true);
        g.setColour(Colour(0xffffffff).withAlpha(0.025f + 0.05f * r.next()));
        g.strokePath(arc, juce::PathStrokeType(0.3f));
    }
    for (int i = 0, n = 18 + (int)(r.next() * 12.0f); i < n; i++) {     /* scratches */
        float x = r.next() * W, y = r.next() * H, len = 6.0f + r.next() * r.next() * 60.0f, a = r.bi() * 0.6f + (r.next() < 0.5f ? 0.0f : 1.57f);
        float x2 = x + std::cos(a) * len, y2 = y + std::sin(a) * len;
        g.setColour(Colour(0xffffffff).withAlpha(0.04f + 0.07f * r.next()));
        g.drawLine(x, y, x2, y2, 0.35f);
    }
    int n = (int)(W * H / 650.0f);
    for (int i = 0; i < n; i++) {
        float x = r.next() * W, y = r.next() * H;
        float ex = std::min(x, W - x) / (W * 0.5f), ey = y / H;
        float keep = 0.35f + 0.45f * ey + 0.35f * (1.0f - ex);
        if (r.next() > keep) continue;
        float sz = 0.18f + r.next() * r.next() * 0.9f;
        g.setColour(Colour(0xffdcd9d0).withAlpha(0.10f + 0.34f * r.next()));
        g.fillEllipse(x - sz, y - sz, 2 * sz, 2 * sz);
    }
    for (int i = 0, m = (int)(W * H / 55000.0f); i < m; i++) {
        float x = r.next() * W, y = H * (0.3f + 0.7f * r.next()), len = 3.0f + r.next() * 9.0f, a = r.next() * 6.28f;
        juce::Path p;
        p.startNewSubPath(x, y);
        p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 3.0f, y + std::sin(a) * len * 0.5f + r.bi() * 3.0f, x + std::cos(a) * len, y + std::sin(a) * len);
        g.setColour(Colour(0xffd8d4ca).withAlpha(0.12f + 0.12f * r.next()));
        g.strokePath(p, juce::PathStrokeType(0.3f));
    }
    return img;
}

/* chrome: bright and dark bands, as a polished strip mirrors the sky and the floor */
void chrome(juce::Graphics &g, juce::Rectangle<float> r, float radius, bool vertical)
{
    float x0 = vertical ? r.getX() : 0.0f, y0 = vertical ? 0.0f : r.getY();
    float x1 = vertical ? r.getRight() : 0.0f, y1 = vertical ? 0.0f : r.getBottom();
    juce::ColourGradient c(Colour(0xfff4f6f8), x0, y0, Colour(0xff6e7378), x1, y1, false);
    c.addColour(0.18, Colour(0xffc9cdd2));
    c.addColour(0.42, Colour(0xff4a4e53));
    c.addColour(0.50, Colour(0xff1c1e21));
    c.addColour(0.58, Colour(0xff9ea3a8));
    c.addColour(0.80, Colour(0xffe2e5e8));
    g.setGradientFill(c);
    g.fillRoundedRectangle(r, radius);
    g.setColour(Colour(0x99000000)); g.drawRoundedRectangle(r, radius, 0.7f);
}

void chromeFrame(juce::Graphics &g, juce::Rectangle<float> r, float radius, float w)
{
    juce::Path p;
    p.addRoundedRectangle(r, radius);
    p.addRoundedRectangle(r.reduced(w), std::max(0.0f, radius - w));
    p.setUsingNonZeroWinding(false);
    juce::ColourGradient c(Colour(0xffeef0f3), r.getX(), r.getY(), Colour(0xff3b3f44), r.getRight(), r.getBottom(), false);
    c.addColour(0.3, Colour(0xff9da2a8));
    c.addColour(0.5, Colour(0xffd7dade));
    c.addColour(0.7, Colour(0xff5d6267));
    g.setGradientFill(c); g.fillPath(p);
    g.setColour(Colour(0xcc000000)); g.drawRoundedRectangle(r.reduced(w), std::max(0.0f, radius - w), 1.0f);
    g.setColour(Colour(0x66ffffff)); g.drawRoundedRectangle(r.reduced(0.5f), radius, 0.6f);
}

void screw(juce::Graphics &g, juce::Point<float> c, float r, float angle)
{
    juce::Rectangle<float> e(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colour(0xa0000000)); g.fillEllipse(e.expanded(1.2f).translated(0, 0.8f));
    juce::ColourGradient m(Colour(0xffd9dce0), e.getX() + r * 0.5f, e.getY() + r * 0.4f, Colour(0xff2a2b2e), e.getRight(), e.getBottom(), true);
    g.setGradientFill(m); g.fillEllipse(e);
    g.setColour(Colour(0xff0b0b0c)); g.drawEllipse(e, 0.7f);
    float dx = std::cos(angle) * r * 0.62f, dy = std::sin(angle) * r * 0.62f;
    g.setColour(Colour(0xff111112)); g.drawLine(c.x - dx, c.y - dy, c.x + dx, c.y + dy, r * 0.34f);
    g.setColour(Colour(0x40ffffff)); g.drawLine(c.x - dx, c.y - dy + 0.5f, c.x + dx, c.y + dy + 0.5f, 0.4f);
}

void redGlass(juce::Graphics &g, juce::Rectangle<float> r, float radius)
{
    juce::ColourGradient gl(Colour(0xff120203), r.getX(), r.getY(), Colour(0xff070102), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r, radius);
    juce::ColourGradient in(Colour(0xc0000000), 0, r.getY(), Colour(0x00000000), 0, r.getY() + 6.0f, false);
    g.setGradientFill(in); g.fillRoundedRectangle(r, radius);
}

void glassShine(juce::Graphics &g, juce::Rectangle<float> r, float radius)
{
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip; clip.addRoundedRectangle(r, radius);
    g.reduceClipRegion(clip);
    juce::Path refl;
    refl.startNewSubPath(r.getX(), r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.55f, r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.35f, r.getBottom());
    refl.lineTo(r.getX(), r.getBottom());
    refl.closeSubPath();
    juce::ColourGradient rg(Colour(0x16ffffff), r.getX(), r.getY(), Colour(0x02ffffff), r.getX() + r.getWidth() * 0.5f, r.getBottom(), false);
    g.setGradientFill(rg); g.fillPath(refl);
    g.setColour(Colour(0x26ffffff)); g.drawHorizontalLine((int)r.getY() + 1, r.getX() + radius, r.getRight() - radius);
}

juce::Path textPath(const juce::Font &f, const juce::String &t, float x, float baseline, float shear)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, x, baseline);
    juce::Path p;
    ga.createPath(p);
    if (shear != 0.0f)
        p.applyTransform(juce::AffineTransform::translation(0, -baseline).sheared(-shear, 0).translated(0, baseline));
    return p;
}

void italicText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Justification j, float shear)
{
    juce::Graphics::ScopedSaveState ss(g);
    float cy = r.getCentreY();
    g.addTransform(juce::AffineTransform::translation(0, -cy).sheared(-shear, 0).translated(0, cy));
    g.drawText(t, r, j, false);
}

void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, Colour c, juce::Justification j, float glow, float shear)
{
    if (glow > 0.0f) {
        g.setColour(c.withAlpha(0.09f * glow));
        for (auto o : { juce::Point<float>(-1.4f, 0), { 1.4f, 0 }, { 0, -1.4f }, { 0, 1.4f }, { -1.0f, -1.0f }, { 1.0f, 1.0f },
                        { -2.4f, 0 }, { 2.4f, 0 } })
            italicText(g, t, r.translated(o.x, o.y), j, shear);
    }
    g.setColour(c);
    italicText(g, t, r, j, shear);
}

} // namespace fk_art

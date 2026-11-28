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

static void speck(juce::Graphics &g, float x, float y, float sz, float a);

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

/* the wear on a knob (laid over the rendered one): its cap's gloss a hair different, fine scuffs in the clear coat,
 * now and then a print, a few specks of dust on the cap and in the knurl. No two alike */
Image knobWear(float d, juce::uint32 variant, float use)
{
    if (knobCache == nullptr) knobCache = new std::map<long, Image>();
    auto &cache = *knobCache;
    long ck = (long)std::lround(d * 10.0f) * 100000L + (long)(variant % 99991u) + (long)std::lround(use * 7.0f) * 1000000000L;
    if (auto it = cache.find(ck); it != cache.end()) return it->second;
    Rng rv(variant * 2654435761u + 0x51EDu);
    float size = d + 30.0f;
    Image img(Image::ARGB, (int)(size * SCALE), (int)(size * SCALE), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    const float R = d * 0.5f, cx = size * 0.5f, cy = size * 0.5f + 0.025f * d, rc = 0.365f * d;
    juce::Rectangle<float> cap(cx - rc, cy - rc, 2 * rc, 2 * rc);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path cp; cp.addEllipse(cap.reduced(0.5f));
        g.reduceClipRegion(cp);
        float tint = rv.bi();                                             /* one cap a little greyer, one deeper */
        g.setColour(tint > 0 ? Colour(0xffffffff).withAlpha(0.025f * tint) : Colour(0xff000000).withAlpha(-0.12f * tint));
        g.fillEllipse(cap);
        int n = 3 + (int)(rv.next() * 7.0f);
        for (int i = 0; i < n; i++) {                                     /* scuffs: short arcs, as a thumb leaves them */
            float a = rv.next() * 2.0f * PI, r = rc * (0.2f + 0.75f * rv.next()), len = 0.12f + rv.next() * 0.5f;
            juce::Path arc; arc.addCentredArc(cx, cy, r, r, 0.0f, a, a + len, true);
            g.setColour(Colour(0xffffffff).withAlpha(0.035f + 0.06f * rv.next()));
            g.strokePath(arc, juce::PathStrokeType(0.3f));
        }
        if (rv.next() < 0.45f) {                                          /* a print in the clear coat */
            float fx = cx + rv.bi() * rc * 0.35f, fy = cy + rv.bi() * rc * 0.35f, fw = rc * (0.5f + 0.35f * rv.next());
            juce::ColourGradient fp(Colour(0x14ffffff), fx, fy, Colour(0x00ffffff), fx + fw, fy, true);
            g.setGradientFill(fp); g.fillEllipse(fx - fw, fy - fw * 0.8f, 2 * fw, 1.6f * fw);
            g.setColour(Colour(0x0cffffff));
            for (float r = 0.9f; r < fw; r += 0.75f) g.drawEllipse(fx - r, fy - r * 0.78f, 2 * r, 1.56f * r, 0.2f);
        }
    }
    /* the knurl where fingers grip it, worn: its ridges rubbed shiny (more, the more the knob gets turned) */
    if (use > 0.05f) {
        const int N = (int)std::round(R * 1.55f);
        for (int side = 0; side < 2; side++) {
            float mid = side == 0 ? -2.3f : 0.8f, span = 0.9f + 0.6f * use;   /* the thumb (bottom left), the fingers (top right) */
            for (int i = 0; i < N; i++) {
                float a = 2.0f * PI * (float)i / (float)N;
                float da = std::remainder(a - mid, 2.0f * PI);
                float w = std::exp(-da * da / (span * span * 0.25f)) * use;
                if (w < 0.05f || rv.next() > 0.85f) continue;
                float x = std::sin(a), y = -std::cos(a);
                g.setColour(Colour(0xffc8ccd2).withAlpha(0.10f + 0.28f * w));
                g.drawLine(cx + x * R * 0.86f, cy - 0.025f * d + y * R * 0.86f, cx + x * R * 0.985f, cy - 0.025f * d + y * R * 0.985f, 0.45f);
            }
        }
        /* the cap's clear coat dulled in the middle, where the fingertip rests turning it */
        juce::ColourGradient dull(Colour(0xffffffff).withAlpha(0.035f * use), cx - rc * 0.1f, cy + rc * 0.05f, Colour(0x00ffffff), cx + rc * 0.6f, cy, true);
        g.setGradientFill(dull); g.fillEllipse(cap.reduced(rc * 0.15f));
    }
    for (int i = 0, n = 2 + (int)(rv.next() * 5.0f); i < n; i++) {     /* dust: on the cap, caught in the knurl */
        float a = rv.next() * 2.0f * PI, r = R * (0.15f + 0.85f * rv.next()), sz = 0.14f + rv.next() * 0.24f;
        g.setColour(Colour(0xffd8d6cf).withAlpha(0.18f + 0.32f * rv.next()));
        g.fillEllipse(cx + std::sin(a) * r - sz, cy - std::cos(a) * r - sz, 2 * sz, 2 * sz);
    }
    cache[ck] = img;
    return img;
}

/* the life in the gloss: prints and smears show on black lacquer more than on anything; a cloth's wipe; scratches
 * (fine swirls, as polish leaves them); dust, denser toward the bottom and the corners; a little lint */
Image grime(int w, int h, float scale, juce::uint32 seed, const std::vector<UseSpot> &spots)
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
    /* where the hands go: around each control, by how much it is used. Fingertips leave prints at the thumb's and the
       fingers' places (bottom left, top right of a knob); turning leaves fine arcs in the lacquer around it; a toggle
       gets nail marks above and below; a hand resting on the console leaves a dull sheen */
    for (auto &sp : spots) {
        if (sp.use <= 0.0f) continue;
        if (sp.toggle) {
            for (int i = 0; i < (int)(4 + 8 * sp.use); i++) {
                float side = r.next() < 0.5f ? -1.0f : 1.0f, x = sp.c.x + r.bi() * 9.0f, y = sp.c.y + side * (sp.r + 4.0f + r.next() * 14.0f);
                float len = 3.0f + r.next() * 7.0f, a = r.bi() * 0.5f + 1.57f;
                g.setColour(Colour(0xffffffff).withAlpha(0.05f + 0.07f * r.next()));
                g.drawLine(x, y, x + std::cos(a) * len, y + std::sin(a) * len * side, 0.35f);
            }
            continue;
        }
        for (int i = 0; i < (int)(10 + 30 * sp.use); i++) {               /* the turning: arcs around it */
            float rr = sp.r + 6.0f + r.next() * r.next() * sp.r * 0.6f, a = r.next() * 6.28f, len = 0.15f + 0.5f * r.next();
            juce::Path arc; arc.addCentredArc(sp.c.x, sp.c.y, rr, rr, 0.0f, a, a + len, true);
            g.setColour(Colour(0xffffffff).withAlpha((0.02f + 0.04f * r.next()) * (0.5f + sp.use)));
            g.strokePath(arc, juce::PathStrokeType(0.3f));
        }
        for (float base : { 3.9f, 0.75f }) {                              /* the thumb, the fingers */
            if (r.next() > 0.35f + 0.65f * sp.use) continue;
            float a = base + r.bi() * 0.5f, dist = sp.r + 7.0f + r.next() * 8.0f;
            float cx = sp.c.x + std::sin(a) * dist, cy = sp.c.y - std::cos(a) * dist, fw = 5.5f + r.next() * 3.5f;
            juce::Graphics::ScopedSaveState ss(g);
            g.addTransform(juce::AffineTransform::rotation(a, cx, cy));
            juce::ColourGradient pg(Colour(0xffffffff).withAlpha(0.05f + 0.03f * sp.use), cx, cy, Colour(0x00ffffff), cx + fw * 1.4f, cy, true);
            g.setGradientFill(pg); g.fillEllipse(cx - fw, cy - fw * 1.35f, fw * 2.0f, fw * 2.7f);
            g.setColour(Colour(0xffffffff).withAlpha(0.04f + 0.03f * sp.use));
            for (float q = 0.9f; q < fw; q += 0.7f) {
                juce::Path ridge;
                ridge.addCentredArc(cx, cy, q, q * 1.3f, 0.0f, -2.5f + r.bi() * 0.2f, 2.5f + r.bi() * 0.2f, true);
                g.strokePath(ridge, juce::PathStrokeType(0.25f));
            }
        }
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
    for (int i = 0; i < 70; i++) {                                         /* a few bigger ones that catch the light */
        float x = r.next() * W, y = H * (0.15f + 0.85f * r.next());
        speck(g, x, y, 0.45f + r.next() * r.next() * 0.9f, 0.5f + 0.5f * r.next());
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

/* a few bigger specks of dust that catch the light: a bright side, a tiny shadow */
static void speck(juce::Graphics &g, float x, float y, float sz, float a)
{
    g.setColour(Colour(0xff000000).withAlpha(0.35f * a)); g.fillEllipse(x - sz + 0.3f, y - sz + 0.5f, 2 * sz, 2 * sz);
    g.setColour(Colour(0xffe8e4da).withAlpha(0.55f * a)); g.fillEllipse(x - sz, y - sz, 2 * sz, 2 * sz);
    g.setColour(Colour(0xffffffff).withAlpha(0.6f * a)); g.fillEllipse(x - sz * 0.6f, y - sz * 0.7f, sz * 0.7f, sz * 0.6f);
}

void dustSpecks(juce::Graphics &g, juce::Rectangle<float> rc, int n, juce::uint32 seed)
{
    Rng r(seed);
    for (int i = 0; i < n; i++)
        speck(g, rc.getX() + r.next() * rc.getWidth(), rc.getY() + r.next() * rc.getHeight(), 0.3f + r.next() * r.next() * 0.7f, 0.4f + 0.5f * r.next());
}

/* light falling in from the top right, through a window: a soft, slightly warm wedge across the panel, brighter
 * where it comes in; in it a few motes of dust, lit */
Image light(int w, int h, float scale)
{
    Image img(Image::ARGB, (int)((float)w * scale), (int)((float)h * scale), true);
    {
        const int W = img.getWidth(), H = img.getHeight();
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                float fx = (float)x / (float)W, fy = (float)y / (float)H;
                /* across the beam: its two soft edges; along it: fading from the top right */
                float u = (fx * 0.62f + fy * 0.78f * (float)h / (float)w) - 0.62f;
                float across = std::exp(-std::pow((u + 0.16f) / 0.09f, 2.0f)) + 0.55f * std::exp(-std::pow((u - 0.03f) / 0.05f, 2.0f));
                float along = std::exp(-std::pow((1.0f - fx) * 1.4f + fy * 0.9f, 2.0f) * 0.9f);
                float a = 0.075f * across * along;
                if (a < 0.002f) continue;
                bd.setPixelColour(x, y, Colour::fromFloatRGBA(1.0f, 0.95f, 0.86f, a));
            }
    }
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(scale));
    Rng r(0xB0A7u);
    for (int i = 0; i < 46; i++) {                                         /* the motes, only inside the beam */
        float x = (float)w * (0.55f + 0.45f * r.next()), y = (float)h * r.next() * 0.75f;
        float u = (x / (float)w * 0.62f + y / (float)h * 0.78f * (float)h / (float)w) - 0.62f;
        if (std::abs(u + 0.12f) > 0.12f) continue;
        float sz = 0.4f + r.next() * 0.9f, al = 0.12f + 0.25f * r.next();
        juce::ColourGradient m(Colour(0xfffff4e0).withAlpha(al), x, y, Colour(0x00fff4e0), x + sz * 2.5f, y, true);
        g.setGradientFill(m); g.fillEllipse(x - sz * 2.5f, y - sz * 2.5f, sz * 5.0f, sz * 5.0f);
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

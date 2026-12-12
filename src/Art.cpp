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

/* smooth value noise 0..1: the clear coat's orange peel */
static float peel(float x, float y)
{
    auto h = [](int i, int j) { juce::uint32 n = (juce::uint32)i * 374761393u + (juce::uint32)j * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return (float)((n ^ (n >> 16)) & 0xffff) / 65535.0f; };
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = h(ix, iy) + (h(ix + 1, iy) - h(ix, iy)) * fx, b = h(ix, iy + 1) + (h(ix + 1, iy + 1) - h(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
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
            /* black car paint (facelift 12.12.2026): deep black under a clear coat that mirrors the studio - a big
               softbox to the upper left, two long window strips across, a faint ceiling glow along the top; their
               edges soft, their light rippled by the coat's orange peel. No grain, no flecks. */
            const float px = (float)x / SCALE, py = (float)y / SCALE;
            float v = 3.2f + 1.6f * (1.0f - fy);
            float refl = 0.0f;
            {                                                                /* the softbox */
                const float c = std::cos(-0.17f), sn = std::sin(-0.17f);
                float qx = (px - 310.0f) * c - (py - 250.0f) * sn, qy = (px - 310.0f) * sn + (py - 250.0f) * c;
                float dx = std::abs(qx) - 250.0f, dy = std::abs(qy) - 130.0f;
                float sd = std::max(dx, dy);
                float in = 1.0f / (1.0f + std::exp(sd / 9.0f));
                float hot = 0.75f + 0.25f * std::exp(-((qx + 90.0f) * (qx + 90.0f) + (qy + 40.0f) * (qy + 40.0f)) / 40000.0f);
                refl += 46.0f * in * hot;
            }
            for (int k = 0; k < 2; k++) {                                    /* window strips, diagonal */
                float off = k == 0 ? 0.0f : 95.0f;
                float t = (px * 0.42f + py * 0.91f), u = (px * 0.91f - py * 0.42f) - 560.0f - off;
                float band = 1.0f / (1.0f + std::exp((std::abs(u) - (k == 0 ? 24.0f : 12.0f)) / 4.0f));
                float along = std::exp(-((t - 520.0f) * (t - 520.0f)) / 160000.0f);
                refl += (k == 0 ? 17.0f : 11.0f) * band * along;
            }
            refl += 7.0f * std::exp(-py / 70.0f) * (0.6f + 0.4f * std::exp(-((px - 500.0f) * (px - 500.0f)) / 400000.0f));
            refl *= 0.86f + 0.28f * peel(px / 4.2f, py / 4.2f) * 0.7f + 0.28f * peel(px / 11.0f + 37.0f, py / 11.0f) * 0.3f;
            v += refl;
            float ex = std::min(fx, 1.0f - fx) * 18.0f, ey = std::min(fy, 1.0f - fy) * 12.0f;
            v *= 0.8f + 0.2f * std::min(1.0f, std::min(ex, ey));
            v += rng.bi() * 0.25f;                                           /* (no banding) */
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
        juce::ColourGradient dull(Colour(0xffffffff).withAlpha(0.07f * use), cx - rc * 0.1f, cy + rc * 0.05f, Colour(0x00ffffff), cx + rc * 0.6f, cy, true);
        g.setGradientFill(dull); g.fillEllipse(cap.reduced(rc * 0.15f));
    }
    /* each knob its own life (facelift 12.12.2026): the ones nobody turns gather dust in the knurl and a dull film on
       the cap; the busy ones have their chrome ring rubbed dull where the fingers go; now and then a hairline across
       the cap, a nick in the skirt's edge, a spot of tarnish on the chrome */
    const float ry = cy - 0.0125f * d, rr = 0.775f * R;
    if (use < 0.65f) {
        float dusty = (0.75f - use) / 0.75f * (0.6f + 0.4f * rv.next());
        for (int i = 0, n = (int)(90.0f * dusty * R / 20.0f); i < n; i++) {   /* dust in the grooves, more at the bottom */
            float a = rv.next() * 2.0f * PI, r = R * (0.86f + 0.12f * rv.next());
            float bottom = 0.5f + 0.5f * std::cos(a - PI);
            if (rv.next() > 0.35f + 0.65f * (1.0f - bottom)) continue;
            float sz = 0.18f + rv.next() * 0.35f;
            g.setColour(Colour(0xffcfcabf).withAlpha(0.30f + 0.40f * rv.next()));
            g.fillEllipse(cx + std::sin(a) * r - sz, ry - std::cos(a) * r - sz, 2 * sz, 2 * sz);
        }
        juce::ColourGradient film(Colour(0xffd8d4cc).withAlpha(0.09f * dusty), cx, cy + rc * 0.4f, Colour(0x00d8d4cc), cx, cy - rc, false);
        g.setGradientFill(film); g.fillEllipse(cap.reduced(1.0f));
    }
    if (use > 0.55f) {                                                   /* the chrome ring rubbed dull at the grip */
        for (float mid : { -2.3f, 0.8f }) {
            float a0 = mid - 0.5f * use, a1 = mid + 0.5f * use;
            juce::Path arc; arc.addCentredArc(cx, ry, rr, rr, 0.0f, a0, a1, true);
            g.setColour(Colour(0xff2a2a2c).withAlpha(0.6f * use));
            g.strokePath(arc, juce::PathStrokeType(0.06f * R, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    if (rv.next() < 0.3f) {                                              /* a hairline across the cap */
        float a = rv.next() * PI, o = rv.bi() * rc * 0.4f, l = rc * (0.5f + 0.4f * rv.next());
        float ux = std::cos(a), uy = std::sin(a), mx = cx - uy * o, my = cy + ux * o;
        g.setColour(Colour(0xffffffff).withAlpha(0.18f + 0.14f * rv.next()));
        g.drawLine(mx - ux * l, my - uy * l, mx + ux * l, my + uy * l, 0.35f);
    }
    if (rv.next() < 0.22f) {                                             /* a nick in the skirt's edge */
        float a = rv.next() * 2.0f * PI, x = cx + std::sin(a) * R * 0.97f, y = ry - std::cos(a) * R * 0.97f, w = 0.6f + rv.next() * 0.9f;
        g.setColour(Colour(0xff000000).withAlpha(0.7f)); g.fillEllipse(x - w * 1.3f, y - w, w * 2.6f, w * 2.0f);
        g.setColour(Colour(0xff6a6a6c).withAlpha(0.8f)); g.fillEllipse(x - w * 0.8f, y - w * 0.7f, w * 1.6f, w * 1.2f);
    }
    if (rv.next() < 0.35f) {                                             /* tarnish on the chrome */
        for (int i = 0, n = 2 + (int)(rv.next() * 4.0f); i < n; i++) {
            float a = rv.next() * 2.0f * PI, sz = 0.3f + 0.5f * rv.next();
            g.setColour(Colour(0xff4a3f30).withAlpha(0.35f + 0.3f * rv.next()));
            g.fillEllipse(cx + std::sin(a) * rr - sz, ry - std::cos(a) * rr - sz, 2 * sz, 2 * sz);
        }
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
    (void)spots;
    /* (facelift 12.12.2026: no smudges, prints or polish swirls over the panel - only a few fine scratches and a
       little dust; the wear sits on the knobs and keys themselves) */
    for (int i = 0, n = 10 + (int)(r.next() * 6.0f); i < n; i++) {
        float x = r.next() * W, y = H * (0.08f + 0.9f * r.next()), len = 8.0f + r.next() * 26.0f, a = r.bi() * 0.6f;
        g.setColour(Colour(0xffffffff).withAlpha(0.04f + 0.04f * r.next()));
        g.drawLine(x, y, x + len * std::cos(a), y + len * std::sin(a), 0.45f);
    }
    {   /* a light scrape, as if someone brushed past it with something hard: a sheaf of near-parallel scratches
           in the clear coat (whitened), one deeper down to the grey primer, a faint smear at its start */
        Rng q(0x5C2Au);
        const float x0 = 1388.0f, y0 = 688.0f, len = 150.0f, ang = -0.09f;
        const float ux = std::cos(ang), uy = std::sin(ang), nx = -uy, ny = ux;
        juce::ColourGradient sm(Colour(0x10e8e4dc), x0 + 8.0f, y0, Colour(0x00e8e4dc), x0 + 30.0f, y0, true);
        g.setGradientFill(sm); g.fillEllipse(x0 - 10.0f, y0 - 6.0f, 50.0f, 12.0f);
        for (int i = 0; i < 11; i++) {
            float o = q.bi() * 5.0f, s0 = q.next() * 40.0f, l = len * (0.35f + 0.65f * q.next());
            juce::Path p;
            for (int k = 0; k <= 12; k++) {
                float t = s0 + l * (float)k / 12.0f, bow = 4.0f * (t / len) * (t / len) + q.bi() * 0.25f;
                float xx = x0 + ux * t + nx * (o + bow), yy = y0 + uy * t + ny * (o + bow);
                if (k == 0) p.startNewSubPath(xx, yy); else p.lineTo(xx, yy);
            }
            float fade = 0.07f + 0.16f * q.next();
            g.setColour(Colour(0xffffffff).withAlpha(fade));
            g.strokePath(p, juce::PathStrokeType(0.3f + 0.3f * q.next()));
        }
        juce::Path deep;                                                  /* the one that went through */
        deep.startNewSubPath(x0 + 22.0f, y0 + 1.5f);
        deep.quadraticTo(x0 + 70.0f, y0 - 3.0f, x0 + 112.0f, y0 - 7.5f);
        g.setColour(Colour(0xc0000000)); g.strokePath(deep, juce::PathStrokeType(2.0f), juce::AffineTransform::translation(0, 0.8f));
        g.setColour(Colour(0xff7d7a74).withAlpha(0.85f)); g.strokePath(deep, juce::PathStrokeType(1.1f));
        g.setColour(Colour(0x90ffffff)); g.strokePath(deep, juce::PathStrokeType(0.4f), juce::AffineTransform::translation(0, -0.5f));
    }
    for (int i = 0; i < 140; i++) {
        float x = r.next() * W, y = r.next() * H, sz = 0.4f + r.next() * 0.7f;
        g.setColour(Colour(0xffd8d2c8).withAlpha(0.05f + 0.10f * r.next()));
        g.fillEllipse(x, y, sz, sz * (0.7f + 0.5f * r.next()));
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
    /* (facelift 12.12.2026: no beam, no motes over the panel - the lamp is a sheen in the paint, see lacquer) */
    return Image(Image::ARGB, std::max(1, (int)((float)w * scale)), std::max(1, (int)((float)h * scale)), true);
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

/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
#include "Render3D.h"
#include <cmath>
#include <map>
#include <algorithm>
#include <thread>
#include <vector>
#include <functional>
#include "../common/SwtdPicture.h"

using juce::Colour;
using juce::Image;

namespace {

struct V { float x, y, z; };
inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V operator*(V a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline V mul(V a, V b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V a) { return std::sqrt(dot(a, a)); }
inline V norm(V a) { float l = len(a); return l > 0 ? a * (1.0f / l) : a; }
inline V refl(V d, V n) { return d - n * (2.0f * dot(d, n)); }
inline float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float smooth(float a, float b, float x) { float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float sgn(float x) { return x < 0 ? -1.0f : 1.0f; }

/* the room, seen in chrome: x right, y down, z out of the panel (toward the viewer) */
const V KEY = norm({ -0.45f, -0.6f, 1.4f });
V env0(V r);
V env(V r)
{
    if (r.z < 0.0f) {                                                    /* into the panel: the glossy lacquer mirrors the room */
        V m = env0(norm({ r.x, r.y, -r.z }));
        return m * 0.42f + V{ 0.01f, 0.01f, 0.012f };
    }
    return env0(r);
}
V env0(V r)
{
    /* a photographer's room: brighter above, the floor dark (and red from the dashboard's lamps), a big softbox
       top left, a tall strip on each side, a soft fill from behind the viewer */
    V c = V{ 0.03f, 0.03f, 0.035f } + V{ 0.22f, 0.22f, 0.24f } * smooth(0.0f, 0.8f, -r.y);
    c = c + V{ 2.4f, 2.4f, 2.45f } * smooth(0.88f, 0.95f, dot(r, norm({ -0.4f, -0.8f, 0.45f })));
    c = c + V{ 1.6f, 1.62f, 1.68f } * smooth(0.80f, 0.90f, dot(r, norm({ -0.85f, -0.25f, 0.45f })));
    c = c + V{ 1.1f, 1.12f, 1.18f } * smooth(0.90f, 0.96f, dot(r, norm({ 0.9f, -0.15f, 0.4f })));
    c = c + V{ 0.32f, 0.32f, 0.34f } * smooth(0.6f, 1.0f, r.z);
    {   /* a window high to the left, in front: a rectangle of light, crisp; it shows in the gloss here and there */
        V wn = norm({ -0.32f, -0.42f, 0.85f });
        V ux = norm({ 0.94f, 0.0f, 0.35f }), uy = norm({ 0.1f, 0.9f, 0.42f });
        float dw = dot(r, wn);
        if (dw > 0.0f) {
            float a = dot(r, ux) / dw, b = dot(r, uy) / dw;
            float inside = smooth(0.0f, 0.02f, 0.16f - std::abs(a)) * smooth(0.0f, 0.02f, 0.10f - std::abs(b));
            float bars = 0.75f + 0.25f * smooth(0.0f, 0.006f, std::abs(a) - 0.008f);   /* its mullion */
            c = c + V{ 1.0f, 1.0f, 1.03f } * (2.6f * inside * bars);
        }
    }
    float strip = std::exp(-std::pow((r.y + 0.30f) / 0.05f, 2.0f)) * smooth(-0.2f, 0.4f, r.z);   /* the long strip light */
    c = c + V{ 0.9f, 0.92f, 0.95f } * (0.8f * strip);
    float fl = smooth(0.1f, 0.7f, r.y);
    c = c * (1.0f - 0.8f * fl) + (V{ 0.16f, 0.16f, 0.17f } + V{ 0.5f, 0.04f, 0.025f } * 0.35f) * (fl * smooth(-0.4f, 0.5f, r.z));
    return c;
}

/* ---------------------------------------------------------------------------------- toggle --- */
enum { M_NONE, M_CHROME, M_NICKEL, M_STEEL, M_HOLE, M_SKIRT, M_GLOSS };
struct Hit { float d; int m; };

float sdCylZ(V p, float r, float z0, float z1)
{
    float dx = std::sqrt(p.x * p.x + p.y * p.y) - r, dz = std::max(z0 - p.z, p.z - z1);
    float ox = std::max(dx, 0.0f), oz = std::max(dz, 0.0f);
    return std::min(std::max(dx, dz), 0.0f) + std::sqrt(ox * ox + oz * oz);
}
float sdHex(V p, float a, float z0, float z1, float ch)
{
    const float kx = -0.8660254f, ky = 0.5f, kz = 0.57735f;
    float px = std::abs(p.x), py = std::abs(p.y);
    float dd = std::min(kx * px + ky * py, 0.0f);
    px -= 2.0f * dd * kx; py -= 2.0f * dd * ky;
    float cx = std::clamp(px, -kz * a, kz * a);
    float d2 = std::sqrt((px - cx) * (px - cx) + (py - a) * (py - a)) * sgn(py - a);
    float dz = std::max(z0 - p.z, p.z - z1);
    float ox = std::max(d2, 0.0f), oz = std::max(dz, 0.0f);
    float d = std::min(std::max(d2, dz), 0.0f) + std::sqrt(ox * ox + oz * oz);
    /* the chamfer at the top: a cone cut */
    float rr = std::sqrt(p.x * p.x + p.y * p.y);
    float cone = (rr - (a * 1.1547f - ch) + (p.z - z1)) * 0.7071f;
    return std::max(d, cone);
}
float sdRoundCone(V p, V a, V b, float r1, float r2)
{
    V ba = b - a;
    float l2 = dot(ba, ba), rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1.0f / l2;
    V pa = p - a;
    float y = dot(pa, ba), z = y - l2;
    V xv = pa * l2 - ba * y;
    float x2 = dot(xv, xv), y2 = y * y * l2, z2 = z * z * l2;
    float k = sgn(rr) * rr * rr * x2;
    if (sgn(z) * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if (sgn(y) * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

struct ToggleScene {
    V a, b;
    float k = 1.0f;                                                     /* (the size) */
    Hit map(V q) const
    {
        Hit h = map0(q * (1.0f / k));
        h.d *= k;
        return h;
    }
    Hit map0(V p) const
    {
        Hit h{ 1e9f, M_NONE };
        auto take = [&](float d, int m) { if (d < h.d) h = { d, m }; };
        /* the keyed washer, its tab pointing down */
        float w = sdCylZ(p, 16.0f, 0.0f, 1.1f);
        float tab = std::max(std::max(std::abs(p.x) - 2.6f, std::abs(p.y - 17.5f) - 3.0f), std::max(-p.z, p.z - 1.1f));
        take(std::min(w, tab), M_STEEL);
        take(sdHex(p, 11.0f, 1.1f, 5.0f, 1.3f), M_NICKEL);
        /* the threaded bushing, open at the top */
        float th = 0.32f * std::sin(p.z * 6.2831853f / 1.05f + std::atan2(p.y, p.x));
        float bu = sdCylZ(p, 7.3f + th, 5.0f, 12.0f) * 0.8f;
        float hole = sdCylZ(p, 4.6f, 10.6f, 14.0f);
        bu = std::max(bu, -hole);
        take(bu, M_NICKEL);
        take(std::max(hole, sdCylZ(p, 4.7f, 10.0f, 12.0f)) + 0.02f, M_HOLE);
        take(sdRoundCone(p, a, b, 2.9f, 4.4f), M_CHROME);
        return h;
    }
    V normal(V p) const
    {
        const float e = 0.004f;
        V k1{ 1, -1, -1 }, k2{ -1, -1, 1 }, k3{ -1, 1, -1 }, k4{ 1, 1, 1 };
        V n = k1 * map(p + k1 * e).d + k2 * map(p + k2 * e).d + k3 * map(p + k3 * e).d + k4 * map(p + k4 * e).d;
        return norm(n);
    }
    float shadow(V o, V d) const
    {
        float res = 1.0f, t = 0.08f;
        for (int i = 0; i < 48 && t < 60.0f; i++) {
            float h = map(o + d * t).d;
            if (h < 0.002f) return 0.0f;
            res = std::min(res, 7.0f * h / t);
            t += std::clamp(h, 0.05f, 2.5f);
        }
        return clamp01(res);
    }
    float ao(V p, V n) const
    {
        float occ = 0.0f, sc = 1.0f;
        for (int i = 1; i <= 5; i++) {
            float hd = 0.6f * (float)i;
            occ += (hd - map(p + n * hd).d) * sc;
            sc *= 0.7f;
        }
        return clamp01(1.0f - 0.35f * occ);
    }
};

V shadeToggle(const ToggleScene &s, V p, V rd, int m)
{
    V n = s.normal(p);
    float sh = s.shadow(p + n * 0.02f, KEY), ao = s.ao(p, n);
    float dif = std::max(0.0f, dot(n, KEY)) * sh;
    V hv = norm(KEY - rd);
    float spec = std::pow(std::max(0.0f, dot(n, hv)), 90.0f) * sh;
    V r = refl(rd, n);
    float fres = 0.04f + 0.96f * std::pow(1.0f - std::max(0.0f, dot(n, rd * -1.0f)), 5.0f);
    switch (m) {
    case M_CHROME: {
        V c = mul(env(r), V{ 0.93f, 0.95f, 0.98f }) * (0.85f + 0.15f * fres);
        return c * (0.55f + 0.45f * ao) + V{ 1, 1, 1 } * (2.0f * spec);
    }
    case M_NICKEL: {                                                     /* satin: the room blurred */
        V c{ 0, 0, 0 };
        const V j[4] = { { 0.12f, 0.05f, 0 }, { -0.1f, 0.08f, 0.02f }, { 0.03f, -0.12f, 0.05f }, { -0.05f, -0.04f, -0.1f } };
        for (auto &q : j) c = c + env(norm(r + q));
        c = mul(c * 0.25f, V{ 0.78f, 0.79f, 0.8f });
        return (c * 0.85f + V{ 0.62f, 0.63f, 0.65f } * (0.22f * dif + 0.03f)) * ao + V{ 1, 1, 1 } * (0.5f * std::pow(std::max(0.0f, dot(n, hv)), 30.0f) * sh);
    }
    case M_STEEL:
        return (V{ 0.05f, 0.05f, 0.055f } + env(r) * 0.12f + V{ 0.3f, 0.3f, 0.32f } * (0.12f * dif)) * ao;
    default:
        return V{ 0.004f, 0.004f, 0.005f };
    }
}


/* ------------------------------------------------------------------------------------ knob --- */
/* a knob: a knurled black skirt, a thin polished chrome ring on it, a cap of glossy black (a clear coat over
 * black, slightly domed, its edge rounded); its soft shadow on the panel. R: the skirt's radius */
struct KnobScene {
    float R;
    Hit map(V p) const
    {
        Hit h{ 1e9f, M_NONE };
        auto take = [&](float d, int m) { if (d < h.d) h = { d, m }; };
        const float h1 = 0.34f * R, h2 = 0.50f * R, rr = std::sqrt(p.x * p.x + p.y * p.y);
        float ang = std::atan2(p.y, p.x);
        /* the skirt: knurled, its top edge chamfered */
        const float N = std::round(R * 1.55f);
        float kn = 0.016f * R * std::max(0.0f, std::cos(ang * N)) - 0.008f * R;
        float sk = sdCylZ(p, R + kn, 0.0f, h1) * 0.85f;
        sk = std::max(sk, (rr - (R + 0.04f * R) + (p.z - h1)) * 0.7071f);
        take(sk, M_SKIRT);
        /* the chrome ring: a rounded band at the skirt's top */
        float q = std::sqrt((rr - 0.775f * R) * (rr - 0.775f * R) + (p.z - h1 - 0.015f * R) * (p.z - h1 - 0.015f * R)) - 0.045f * R;
        take(q, M_CHROME);
        /* the cap: a short cylinder, rounded edge, a gentle dome */
        const float rc = 0.73f * R, e = 0.07f * R;
        float dome = h2 + 0.09f * R * (1.0f - std::min(1.0f, (rr * rr) / (rc * rc)));
        float dx = rr - (rc - e), dz = p.z - (dome - e);
        float capd;
        if (dx > 0.0f && dz > 0.0f) capd = std::sqrt(dx * dx + dz * dz) - e;
        else capd = std::max(rr - rc, p.z - dome);
        capd = std::max(capd, h1 - 0.02f * R - p.z);
        take(capd * 0.9f, M_GLOSS);
        return h;
    }
    V normal(V p) const
    {
        const float e = 0.0025f * R;
        V k1{ 1, -1, -1 }, k2{ -1, -1, 1 }, k3{ -1, 1, -1 }, k4{ 1, 1, 1 };
        return norm(k1 * map(p + k1 * e).d + k2 * map(p + k2 * e).d + k3 * map(p + k3 * e).d + k4 * map(p + k4 * e).d);
    }
    float shadow(V o, V d) const
    {
        float res = 1.0f, t = 0.05f;
        for (int i = 0; i < 40 && t < 3.0f * R; i++) {
            float hh = map(o + d * t).d;
            if (hh < 0.001f) return 0.0f;
            res = std::min(res, 6.0f * hh / t);
            t += std::clamp(hh, 0.03f, R * 0.2f);
        }
        return clamp01(res);
    }
};

V shadeKnob(const KnobScene &s, V p, V rd, int m)
{
    V n = s.normal(p);
    float sh = s.shadow(p + n * 0.02f, KEY);
    float dif = std::max(0.0f, dot(n, KEY)) * sh;
    V hv = norm(KEY - rd);
    V r = refl(rd, n);
    float fres = 0.04f + 0.96f * std::pow(1.0f - std::max(0.0f, dot(n, rd * -1.0f)), 5.0f);
    if (m == M_CHROME)
        return mul(env(r), V{ 0.93f, 0.95f, 0.98f }) * 0.9f + V{ 1, 1, 1 } * (2.0f * std::pow(std::max(0.0f, dot(n, hv)), 120.0f) * sh);
    if (m == M_GLOSS) {                                                 /* black under a clear coat */
        V c = V{ 0.012f, 0.012f, 0.014f } * (0.4f + dif);
        return c + env(r) * (0.06f + 0.9f * fres) + V{ 1, 1, 1 } * (1.6f * std::pow(std::max(0.0f, dot(n, hv)), 200.0f) * sh);
    }
    /* the skirt: black plastic, satin: its ridges catch the light */
    V c = V{ 0.025f, 0.025f, 0.028f } * (0.3f + 1.4f * dif);
    V ev{ 0, 0, 0 };
    const V j[3] = { { 0.15f, 0.05f, 0 }, { -0.12f, 0.1f, 0.03f }, { 0.02f, -0.15f, 0.05f } };
    for (auto &q : j) ev = ev + env(norm(r + q));
    return c + ev * (0.05f + 0.3f * fres) + V{ 1, 1, 1 } * (0.35f * std::pow(std::max(0.0f, dot(n, hv)), 24.0f) * sh);
}

static std::map<long, Image> *cache = nullptr;
Image *cached(long key)
{
    if (cache == nullptr) cache = new std::map<long, Image>();
    auto it = cache->find(key);
    return it == cache->end() ? nullptr : &it->second;
}

/* rows in bands, one thread each (the sprites are drawn when a window opens: it should open at once) */
void parallelRows(int H, const std::function<void(int, int)> &fn)
{
    int n = (int)std::max(1u, std::min(16u, std::thread::hardware_concurrency()));
    if (n == 1 || H < 32) { fn(0, H); return; }
    std::vector<std::thread> th;
    for (int i = 0; i < n; i++) {
        int a = H * i / n, b = H * (i + 1) / n;
        th.emplace_back([&fn, a, b] { fn(a, b); });
    }
    for (auto &t : th) t.join();
}

inline float tone(float c) { return 1.0f - std::exp(-c * 1.15f); }

} // namespace

namespace fk_3d {

void releaseCaches() { delete cache; cache = nullptr; }

Image toggle(int pos, int w, int h, float scale)
{
    long key = 1000000L + pos * 100000L + w * 300L + h;
    if (auto *im = cached(key)) return *im;
    const int W = (int)((float)w * scale), H = (int)((float)h * scale);
    Image img = swtd::picture(Image::ARGB, W, H, true);
    ToggleScene s;
    s.k = 1.6f;
    const float tilt = 0.62f, L = 27.0f;
    s.a = { 0, 0, 9.0f };
    V dir = pos == 1 ? V{ 0, 0, 1 } : V{ 0, (pos == 0 ? -1.0f : 1.0f) * std::sin(tilt), std::cos(tilt) };
    s.b = s.a + dir * L;
    const V rd = norm({ 0.0f, 0.10f, -1.0f });                          /* (seen a little from above) */
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    parallelRows(H, [&](int y0, int y1) {
    for (int py = y0; py < y1; py++)
        for (int px = 0; px < W; px++) {
            float ar = 0, ag = 0, ab = 0, aa = 0;
            /* far from everything: one sample is enough (only the soft shadow) */
            float cxu = ((float)px + 0.5f) / scale - (float)w * 0.5f, cyu = ((float)py + 0.5f) / scale - (float)h * 0.5f;
            float far_ = 1e9f;
            for (float zz : { 0.0f, 15.0f, 30.0f, 45.0f, 60.0f }) far_ = std::min(far_, s.map(V{ cxu, cyu - 0.1f * zz, zz }).d);
            const int SS = far_ > 6.0f ? 1 : 3;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float ux = ((float)px + ((float)sx + 0.5f) / SS) / scale - (float)w * 0.5f;
                    float uy = ((float)py + ((float)sy + 0.5f) / SS) / scale - (float)h * 0.5f;
                    /* the ray meets the panel (z 0) at (ux, uy) */
                    const float Z0 = 120.0f;
                    V o{ ux - rd.x / rd.z * -Z0 * 0.0f, uy + rd.y / rd.z * Z0, Z0 };
                    float t = 0.0f;
                    bool hit = false;
                    int m = M_NONE;
                    V p = o;
                    for (int i = 0; i < 160; i++) {
                        p = o + rd * t;
                        if (p.z < 0.0f) break;
                        Hit hh = s.map(p);
                        if (hh.d < 0.003f) { hit = true; m = hh.m; break; }
                        t += hh.d * 0.85f;
                        if (t > 220.0f) break;
                    }
                    if (hit) {
                        V c = shadeToggle(s, p, rd, m);
                        ar += tone(c.x); ag += tone(c.y); ab += tone(c.z); aa += 1.0f;
                    } else {
                        /* the panel: only the shadow and the contact darkness */
                        V q{ ux, uy, 0.02f };
                        float vis = s.shadow(q, KEY);
                        float occ = 0.0f, sc = 1.0f;
                        for (int k = 1; k <= 5; k++) { float hd = 1.4f * (float)k; occ += (hd - s.map(q + V{ 0, 0, hd }).d) * sc; sc *= 0.6f; }
                        float a = clamp01((1.0f - vis) * 0.62f + clamp01(occ * 0.06f) * 0.55f);
                        aa += a;                                          /* (black: the colour adds nothing) */
                    }
                }
            const float n = (float)(SS * SS);
            float A = aa / n;
            if (A <= 0.0f) continue;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(std::min(1.0f, ar / n / A), std::min(1.0f, ag / n / A), std::min(1.0f, ab / n / A), A));
        }
    });
    (*cache)[key] = img;
    return img;
}

/* the button as a height field: bezel (satin, bevelled), the well, the cap (raised, its edges rounded) */
Image button(float w, float h, Colour lamp, bool lit, float scale)
{
    long key = 2000000000L + (long)lamp.getARGB() % 1000003L * 1000L + (long)(w * 7.0f + h * 131.0f) * 2L + (lit ? 1 : 0);
    if (auto *im = cached(key)) return *im;
    const float pad = 12.0f;
    const int W = (int)((w + 2 * pad) * scale), H = (int)((h + 2 * pad) * scale);
    Image img = swtd::picture(Image::ARGB, W, H, true);
    const float hw = w * 0.5f, hh = h * 0.5f;
    const float rCap = 3.5f, bevel = 2.4f, capH = 3.2f, gap = 1.6f, bez = 3.6f;
    auto rbox = [](float x, float y, float bx, float by, float r) {
        float qx = std::abs(x) - bx + r, qy = std::abs(y) - by + r;
        float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        return std::min(std::max(qx, qy), 0.0f) + std::sqrt(ox * ox + oy * oy) - r;
    };
    /* the height and what it is: 0 cap, 1 well, 2 bezel, 3 outside */
    auto height = [&](float x, float y, int &what) {
        float dc = rbox(x, y, hw - gap - 0.2f, hh - gap - 0.2f, rCap);
        if (dc <= 0.0f) {
            what = 0;
            float e = std::min(-dc, bevel), k = bevel - e;
            return capH - (bevel - std::sqrt(std::max(0.0f, bevel * bevel - k * k)));
        }
        float di = rbox(x, y, hw + 0.4f, hh + 0.4f, rCap + 1.5f);
        if (di <= 0.0f) { what = 1; return -1.5f; }
        float dout = rbox(x, y, hw + 0.4f + bez, hh + 0.4f + bez, rCap + 1.5f + bez);
        if (dout <= 0.0f) {
            what = 2;
            float u = clamp01(di / bez);                              /* 0 inner edge .. 1 outer edge */
            return 1.6f * std::sin(u * 3.14159f) * 0.9f + 0.6f * (1.0f - u);
        }
        what = 3;
        return 0.0f;
    };
    const float lr = lamp.getFloatRed(), lg = lamp.getFloatGreen(), lb = lamp.getFloatBlue();
    const V LC{ lr, lg, lb };
    const int SS = 3;
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    parallelRows(H, [&](int y0, int y1) {
    for (int py = y0; py < y1; py++)
        for (int px = 0; px < W; px++) {
            float ar = 0, ag = 0, ab = 0, aa = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float x = ((float)px + ((float)sx + 0.5f) / SS) / scale - pad - hw;
                    float y = ((float)py + ((float)sy + 0.5f) / SS) / scale - pad - hh;
                    int what = 3;
                    float z = height(x, y, what);
                    if (what == 3) {
                        /* the shadow the bezel casts, down and a little right */
                        float d = rbox(x - 0.8f, y - 2.2f, hw + 0.4f + bez, hh + 0.4f + bez, rCap + 1.5f + bez);
                        float a = 0.62f * std::exp(-std::max(0.0f, d) / 2.6f);
                        if (lit) {                                     /* the light that leaks on the panel */
                            float g = 0.22f * std::exp(-std::max(0.0f, d) / 7.0f);
                            float A = a + g;
                            ar += LC.x * g; ag += LC.y * g; ab += LC.z * g; aa += std::min(1.0f, A);
                        } else {
                            aa += a;
                        }
                        continue;
                    }
                    const float e = 0.08f;
                    int w2;
                    float zx = height(x + e, y, w2) - height(x - e, y, w2);
                    float zy = height(x, y + e, w2) - height(x, y - e, w2);
                    V n = norm({ -zx / (2 * e), -zy / (2 * e), 1.0f });
                    V rd{ 0, 0, -1 };
                    V r = refl(rd, n);
                    float dif = std::max(0.0f, dot(n, KEY));
                    V hv = norm(KEY - rd);
                    V c;
                    if (what == 2) {                                   /* satin chrome bezel */
                        V ev{ 0, 0, 0 };
                        const V j[3] = { { 0.1f, 0.05f, 0 }, { -0.08f, 0.07f, 0 }, { 0.02f, -0.1f, 0.05f } };
                        for (auto &q : j) ev = ev + env(norm(r + q));
                        c = mul(ev * (1.0f / 3.0f), V{ 0.8f, 0.81f, 0.83f }) * 0.75f + V{ 0.5f, 0.5f, 0.52f } * (0.1f * dif)
                            + V{ 1, 1, 1 } * (0.6f * std::pow(std::max(0.0f, dot(n, hv)), 40.0f));
                        if (lit) c = c + LC * (0.08f * clamp01(1.0f - (std::abs(x) - hw) / 4.0f));
                    } else if (what == 1) {                            /* the well */
                        c = lit ? LC * 0.22f : V{ 0.006f, 0.006f, 0.007f };
                    } else {                                           /* the cap */
                        float dc = rbox(x, y, hw - gap - 0.2f, hh - gap - 0.2f, rCap);
                        float edge = clamp01(1.0f + dc / bevel);       /* 1 at the rim */
                        float spec = std::pow(std::max(0.0f, dot(n, hv)), 60.0f);
                        float fr = 0.04f + 0.96f * std::pow(1.0f - std::max(0.0f, n.z), 5.0f);
                        V gloss = env(r) * (0.9f * fr + 0.03f);
                        if (lit) {
                            float bulb = std::exp(-(x * x) / (hw * hw * 0.9f) - (y * y) / (hh * hh * 1.1f));
                            V em = LC * (0.75f + 0.75f * bulb) + V{ 1, 0.95f, 0.85f } * (0.35f * bulb * bulb);
                            em = em + LC * (0.35f * edge);            /* (light piped to the edges) */
                            c = em + gloss * 0.6f + V{ 1, 1, 1 } * (0.6f * spec);
                        } else {
                            V body = LC * (0.09f + 0.06f * dif) + LC * (0.08f * edge);
                            c = body + gloss * 0.45f + V{ 1, 1, 1 } * (0.8f * spec);
                        }
                    }
                    ar += tone(c.x); ag += tone(c.y); ab += tone(c.z); aa += 1.0f;
                }
            const float n = (float)(SS * SS);
            float A = aa / n;
            if (A <= 0.0f) continue;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(std::min(1.0f, ar / n / A), std::min(1.0f, ag / n / A), std::min(1.0f, ab / n / A), std::min(1.0f, A)));
        }
    });
    (*cache)[key] = img;
    return img;
}

Image knob(float d, float scale)
{
    long key = 4000000000L + (long)std::lround(d * 10.0f) * 100L + (long)std::lround(scale * 10.0f);
    if (auto *im = cached(key)) return *im;
    KnobScene s;
    s.R = d * 0.5f;
    const float size = d + 30.0f;
    const int W = (int)std::lround(size * scale);
    Image img = swtd::picture(Image::ARGB, W, W, true);
    const V rd = norm({ 0.0f, 0.10f, -1.0f });
    const float Z0 = d * 1.2f;
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    parallelRows(W, [&](int y0, int y1) {
    for (int py = y0; py < y1; py++)
        for (int px = 0; px < W; px++) {
            float cxu = ((float)px + 0.5f) / scale - size * 0.5f, cyu = ((float)py + 0.5f) / scale - size * 0.5f;
            float far_ = 1e9f;
            for (float zz : { 0.0f, 0.25f * d, 0.5f * d }) far_ = std::min(far_, s.map(V{ cxu, cyu - 0.1f * zz, zz }).d);
            const int SS = far_ > 3.0f ? 1 : 2;
            float ar = 0, ag = 0, ab = 0, aa = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float ux = ((float)px + ((float)sx + 0.5f) / SS) / scale - size * 0.5f;
                    float uy = ((float)py + ((float)sy + 0.5f) / SS) / scale - size * 0.5f;
                    V o{ ux, uy + rd.y / rd.z * Z0, Z0 };
                    float t = 0.0f;
                    bool hit = false;
                    int m = M_NONE;
                    V p = o;
                    for (int i = 0; i < 140; i++) {
                        p = o + rd * t;
                        if (p.z < 0.0f) break;
                        Hit hh = s.map(p);
                        if (hh.d < 0.0015f * d) { hit = true; m = hh.m; break; }
                        t += hh.d * 0.9f;
                    }
                    if (hit) {
                        V c = shadeKnob(s, p, rd, m);
                        ar += tone(c.x); ag += tone(c.y); ab += tone(c.z); aa += 1.0f;
                    } else {
                        V q{ ux, uy, 0.02f };
                        float vis = s.shadow(q, KEY);
                        float dd = s.map(q).d;
                        float a = clamp01((1.0f - vis) * 0.66f + 0.5f * std::exp(-std::max(0.0f, dd) / (0.05f * d)));
                        aa += a;
                    }
                }
            const float n = (float)(SS * SS);
            float A = aa / n;
            if (A <= 0.0f) continue;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(std::min(1.0f, ar / n / A), std::min(1.0f, ag / n / A), std::min(1.0f, ab / n / A), std::min(1.0f, A)));
        }
    });
    (*cache)[key] = img;
    return img;
}

Image ledDot(float pitch, bool lit, Colour col, float scale)
{
    long key = 3000000000L + (long)(pitch * 100.0f) * 10L + (lit ? 1 : 0) + (long)(col.getARGB() % 9973u) * 100000L;
    if (auto *im = cached(key)) return *im;
    const float span = pitch * 3.0f;                                    /* (with room for the bloom) */
    const int S = std::max(3, (int)std::lround(span * scale));
    Image img = swtd::picture(Image::ARGB, S, S, true);
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float r = pitch * 0.40f, c0 = span * 0.5f;
    const float cr = col.getFloatRed(), cg = col.getFloatGreen(), cb = col.getFloatBlue();
    for (int py = 0; py < S; py++)
        for (int px = 0; px < S; px++) {
            float ar = 0, ag = 0, ab = 0, aa = 0;
            for (int k = 0; k < 4; k++) {
                float x = ((float)px + 0.25f + 0.5f * (float)(k & 1)) / scale - c0, y = ((float)py + 0.25f + 0.5f * (float)(k >> 1)) / scale - c0;
                float d = std::sqrt(x * x + y * y);
                if (d <= r) {
                    float dome = std::sqrt(std::max(0.0f, 1.0f - (d / r) * (d / r)));
                    float hl = std::exp(-((x + r * 0.3f) * (x + r * 0.3f) + (y + r * 0.35f) * (y + r * 0.35f)) / (r * r * 0.12f));
                    if (lit) {
                        float core = 0.75f + 0.25f * dome;
                        ar += std::min(1.0f, cr * core + 0.55f * dome * dome + 0.3f * hl);
                        ag += std::min(1.0f, cg * core + 0.35f * dome * dome + 0.3f * hl);
                        ab += std::min(1.0f, cb * core + 0.3f * dome * dome + 0.3f * hl);
                    } else {
                        ar += cr * 0.13f * (0.6f + 0.4f * dome) + 0.10f * hl;
                        ag += cg * 0.13f * (0.6f + 0.4f * dome) + 0.09f * hl;
                        ab += cb * 0.13f * (0.6f + 0.4f * dome) + 0.09f * hl;
                    }
                    aa += 1.0f;
                } else if (lit) {
                    float g = 0.38f * std::exp(-(d - r) / (pitch * 0.42f));
                    ar += cr * g; ag += cg * g; ab += cb * g; aa += g;
                }
            }
            float A = aa / 4.0f;
            if (A <= 0.002f) continue;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(std::min(1.0f, ar / 4.0f / A), std::min(1.0f, ag / 4.0f / A), std::min(1.0f, ab / 4.0f / A), std::min(1.0f, A)));
        }
    (*cache)[key] = img;
    return img;
}

} // namespace fk_3d

/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* The panel's hardware, rendered as objects rather than drawn: a small ray marcher (distance fields) for the bat
 * toggles, a height field for the push buttons. Both lit by the same room: a softbox top left, a long strip light
 * that leaves its line on chrome, and below, the red of the dashboard's own lamps. Drawn once, kept as images. */
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace fk_3d {

/* a bat toggle on its hex nut and keyed washer, its shadow on the panel: pos 0 up, 1 centre, 2 down;
   size: the sprite in panel units (the toggle's centre in the middle), scale: pixels per unit */
juce::Image toggle(int pos, int w, int h, float scale);

/* a push button: its satin bezel, the well, the cap of tinted, translucent plastic; lit: the bulb behind it */
juce::Image button(float w, float h, juce::Colour lamp, bool lit, float scale);

/* a knob without its pointer: knurled black skirt, chrome ring, glossy black cap; d: the skirt's diameter. The
   sprite is d + 30 square, the knob in its middle; the cap's top shows 0.025 d lower (seen a little from above) */
juce::Image knob(float d, float scale);
constexpr float KNOB_CAP = 0.73f * 0.5f;     /* the cap's radius, as a part of d */
constexpr float KNOB_DROP = 0.1f * 0.25f;    /* how far the cap's middle shows below the knob's centre, as a part of d */

/* one lamp of a dot-matrix display (lit: with its bloom), d: the pitch */
juce::Image ledDot(float pitch, bool lit, juce::Colour c, float scale);

void releaseCaches();

} // namespace fk_3d

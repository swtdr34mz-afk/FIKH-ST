/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* FIKH-ST's materials, drawn once and kept as images (at 2x, sharp when the window is scaled up): deep black
 * lacquer like a car's paint (a showroom's long reflections, a fleck of metal in it), a matte black dashboard, chrome
 * trim, knurled knobs with glossy black caps, the red glass of the lamps and displays. Over it all, the life of an
 * instrument that gets played: dust, prints in the gloss, fine scratches. The light comes from the top left. */
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace fk_art {

constexpr float SCALE = 2.0f;

juce::Image lacquer(int w, int h);                  /* the main face: glossy black, the reflections of a studio */
juce::Image dashboard(int w, int h);                /* the console below: matte, a fine grain */
juce::Image knobWear(float diameter, juce::uint32 variant, float use);   /* over the rendered knob: each its own scuffs, prints, dust */
/* where the hands go: a control and how much it gets used (0..1) */
struct UseSpot { juce::Point<float> c; float r; float use; bool toggle = false; };
juce::Image grime(int w, int h, float scale, juce::uint32 seed, const std::vector<UseSpot> &spots);
juce::Image light(int w, int h, float scale);   /* light falling in from the top right, a few motes of dust in it */
void dustSpecks(juce::Graphics &g, juce::Rectangle<float> r, int n, juce::uint32 seed);   /* a few specks on glass */
void releaseCaches();

void chrome(juce::Graphics &g, juce::Rectangle<float> r, float radius, bool vertical = false);   /* a trim strip */
void chromeFrame(juce::Graphics &g, juce::Rectangle<float> r, float radius, float width);         /* a polished frame */
void screw(juce::Graphics &g, juce::Point<float> c, float r, float angle);
void redGlass(juce::Graphics &g, juce::Rectangle<float> r, float radius);       /* a smoked red window, unlit */
juce::Image dent(float w, float h);                                    /* a knock in the console */
void keyCap(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour lamp, bool on, int seed, bool square = false);   /* a key, lit from inside */
void glassShine(juce::Graphics &g, juce::Rectangle<float> r, float radius, juce::Point<float> at);   /* at: where the component sits on the panel */     /* the reflection over it */
void italicText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Justification j, float shear = 0.2f);
void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Colour c,
              juce::Justification j, float glow, float shear = 0.0f);
juce::Path textPath(const juce::Font &f, const juce::String &t, float x, float baseline, float shear);

} // namespace fk_art

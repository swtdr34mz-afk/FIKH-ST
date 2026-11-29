/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* The panel as a picture (for the README, the website and checking the look without a DAW): a held note played for
 * a while first, so the scanner, the meters and the trace are alive.
 *   fkst_render out.png [algorithm 1..22] [scale] [seconds of sound, 0 = silent] [touch: a parameter's index]   */
#include "../../src/PluginEditor.h"
#include "../../src/Render3D.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    if (out == "--parts") {                    /* the hardware alone, large: fkst_render --parts parts.png */
        juce::Image im(juce::Image::RGB, 3 * 76 * 4 + 60, 116 * 4 + 260, true);
        {
            juce::Graphics g(im);
            g.fillAll(juce::Colour(0xff121316));
            for (int p = 0; p < 3; p++) g.drawImageAt(fk_3d::toggle(p, 100, 150, 2.0f), p * 220, 0);
            g.drawImageAt(fk_3d::button(96, 40, juce::Colour(0xffffae1f), true, 4.0f), 0, 116 * 4);
            g.drawImageAt(fk_3d::button(96, 40, juce::Colour(0xffff2a14), false, 4.0f), 480, 116 * 4);
        }
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 2 ? argv[2] : "parts.png");
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(im, os);
        return 0;
    }
    int algo = argc > 2 ? juce::String(argv[2]).getIntValue() : 1;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    float secs = argc > 4 ? juce::String(argv[4]).getFloatValue() : 1.5f;
    int touch = argc > 5 ? juce::String(argv[5]).getIntValue() : -1;
    {
        FkProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        proc.setCurrentProgram(juce::jlimit(1, FK_NALGO, algo) - 1);
        FkEditor ed(proc);
        auto &panel = ed.getPanel();
        panel.setTransform({});
        if (secs > 0.0f) {
            proc.param(FkProcessor::X_HOLD)->setValueNotifyingHost(1.0f);
            /* the LFOs at work: 1 on MORPH (sine), 2 on FIELD (triangle), 3 on SCAN (drift) */
            auto set = [&](int k, int w, float v) { auto *p = proc.param(FkProcessor::lfoParam(k, w)); p->setValueNotifyingHost(p->convertTo0to1(v)); };
            auto dest = [&](int prm) { for (int c = 0; c < FkProcessor::destNames().size(); c++) if (FkProcessor::destParam(c) == prm) return (float)c; return 0.0f; };
            set(0, FkProcessor::L_DEST, dest(P_MORPH)); set(0, FkProcessor::L_DEPTH, 0.75f); set(0, FkProcessor::L_RATE, 0.45f);
            set(1, FkProcessor::L_DEST, dest(P_FIELD)); set(1, FkProcessor::L_DEPTH, 0.35f); set(1, FkProcessor::L_SHAPE, 1.0f); set(1, FkProcessor::L_RATE, 0.62f);
            set(2, FkProcessor::L_DEST, dest(P_SCAN)); set(2, FkProcessor::L_DEPTH, 0.8f); set(2, FkProcessor::L_SHAPE, 6.0f); set(2, FkProcessor::L_RATE, 0.3f);
            juce::AudioBuffer<float> buf(2, 512);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 43, (juce::uint8)100), 0);
            int blocks = (int)(secs * 48000.0f / 512.0f);
            for (int b = 0; b < blocks; b++) {
                proc.processBlock(buf, midi);
                midi.clear();
                if (b % 4 == 0) panel.tick(512.0f * 4.0f / 48000.0f);
            }
        }
        if (touch >= 0) panel.touched(touch);
        auto img = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}

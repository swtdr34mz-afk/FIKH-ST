/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FIKH-ST) */
/* The panel and the state checked without a DAW:
 *   - the window's size kept (closed and opened again; with the project; a new instance: the size last used)
 *   - each algorithm keeps its own knob positions (as on the FM-1); the project keeps them, and the snapshots
 *   - the toggles and the banks pick the algorithm as on the module (BANK 3 on 5, 6, 8, 9)
 *   fkst_ui_test                                                                                                */
#include "../../src/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = fk_ui::Panel::W, H = fk_ui::Panel::H;
    juce::MemoryBlock state;
    {
        FkProcessor proc;
        { FkEditor ed(proc); ed.setSize(W, H); }
        { FkEditor ed(proc); check(ed.getWidth() == W, "opened again: the size it was left at (100 %)"); }
        { FkEditor ed(proc); ed.setSize(W * 6 / 10, H * 6 / 10); }
        /* the algorithms' own knobs */
        proc.selectAlgo(4);
        proc.setNorm(P_WARP, 0.9f);
        proc.selectAlgo(13);
        check(std::abs(proc.norm(P_WARP) - FK_ALGOS[13].init[P_WARP] / 127.0f) < 0.01f, "another algorithm: its own WARP");
        proc.setNorm(P_WARP, 0.1f);
        proc.selectAlgo(4);
        check(std::abs(proc.norm(P_WARP) - 0.9f) < 0.01f, "back: WARP as it was left (0.9)");
        proc.storeSnap(2);
        proc.selectAlgo(13);
        check(std::abs(proc.norm(P_WARP) - 0.1f) < 0.01f, "and the other one's (0.1)");
        proc.getStateInformation(state);
    }
    {
        FkProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        FkEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 6 / 10) <= 2, "a project loaded: its size (60 %)");
        check(proc.algo() == 13, "a project loaded: its algorithm");
        proc.selectAlgo(4);
        check(std::abs(proc.norm(P_WARP) - 0.9f) < 0.01f, "a project loaded: the other algorithms' knobs too");
        proc.selectAlgo(0);
        proc.recallSnap(2);
        check(proc.algo() == 4 && std::abs(proc.norm(P_WARP) - 0.9f) < 0.01f, "a snapshot: the algorithm and its knobs");
        ed.setSize(W * 9 / 10, H * 9 / 10);
    }
    {
        /* the toggles: a click flips them and can always flip them back (on the lever: back toward the middle) */
        FkProcessor proc;
        FkEditor ed(proc);
        fk_ui::Toggle *left = nullptr, *right = nullptr;
        for (auto *c : ed.getPanel().getChildren())
            if (auto *t = dynamic_cast<fk_ui::Toggle *>(c)) (t->right ? right : left) = t;
        check(left != nullptr && right != nullptr, "the two toggles are on the panel");
        if (left && right) {
            proc.selectAlgo(0);
            left->clickAt(0.2f);  bool a = proc.algo() == 3;     /* up, a click on the lever: to the middle */
            left->clickAt(0.8f);  bool b = proc.algo() == 6;     /* below: down */
            left->clickAt(0.8f);  bool c = proc.algo() == 3;     /* on the lever (down): back to the middle */
            left->clickAt(0.2f);  bool d = proc.algo() == 0;     /* above: up again */
            right->clickAt(0.8f); bool e = proc.algo() == 1;
            right->clickAt(0.5f); bool f = proc.algo() == 1;     /* the nut: the middle (it is) */
            right->clickAt(0.2f); bool g2 = proc.algo() == 0;
            check(a && b && c && d && e && f && g2, "the toggles flip both ways (1 -> 4 -> 7 -> 4 -> 1 -> 2 -> 1)");
        }
    }
    {
        FkProcessor proc;
        FkEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 9 / 10) <= 2, "a new instance: the size last used (90 %)");
        check(proc.norm(FkProcessor::X_HOLD) < 0.5f, "a new instance: HOLD off (nothing sounds by itself)");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}

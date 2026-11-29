# FIKH-ST – changes

The newest first. To release a new version: raise the number in VERSION and put its notes here under
"## <the new number>", each point on one line (the notes go into the Discord post as they are). After the merge into
main the release is made by itself (auto-release.yml), the downloads are built into it, and the website and the
Discord post follow.

## 0.2.2
- Easier to read: the window opens as large as your screen comfortably allows (it was 62 % of the panel, so the print was tiny), and the small titles and legends are a little larger. A size you set yourself is kept as before.

## 0.2.1
- Fixed: the toggle switches can always be flipped back. A click on the lever (or at the end of its way) moves it back toward the middle, a click above or below the nut moves it a step up or down, a click on the nut sets it to the middle; or drag it up and down like a real one.
- Fixed: no more crackle when the algorithm changes while it sounds (the toggles, the bank lamps, the list, snapshots or automation). The new algorithm's knob settings no longer reach the old one for a moment, and the processor's loop glides into the new algorithm instead of jumping.
- Fixed: no more crackle when SEED is turned (or DICE pressed) while it sounds: the generator fades out for a few milliseconds, takes the new throw and fades back in, while the delay and the reverb ring on.
- Knobs glide in finer steps.

## 0.2.0
- New: section zoom. Click a section's name (VCA / MOTION, PERFORM or VERB; a small magnifier shows under the mouse) and that section fills the window, sharp and fully playable - handy on small screens and laptops. The X, ESC, a click beside it or on its name again brings back the whole panel. (The MPC version stays as it is.)

## 0.1.1
- The knobs are now rendered in 3D like the toggles and buttons: a knurled black skirt, a polished chrome ring, a domed glossy black cap in which a window's light shows here and there.
- Wear where hands go: the knurl rubbed shiny and the cap dulled on the knobs that get turned most (MORPH, FIELD, SEED, SCAN …), prints and fine turning marks in the lacquer around them, nail marks at the toggles, the print on HOLD and DICE rubbed thin, a sheen where the palms rest on the console.
- A few specks of dust that catch the light, on the lacquer, the display, the windows and the scanner's lens.
- Soft light falling in from the top right, with a few motes of dust in it.
- The dust and smudges lie on the lacquer, under the knobs and the hardware, no longer over them.

## 0.1.0
- First version: the FM-1 mod FIKH-S as a plugin, with the same sound core. 22 algorithms in three banks, the DUNGEON / REFLEKTA / DISPERSOR processor with its frequency shifter, the ambient reverb with DREAM, DARK, RISE, LIGHT and RAIN.
- Every control on the panel at once (no pages): the generator left, the processor right, SEED, SCAN and FIELD in the middle, below them the VCA and motion, HOLD, FREEZE, DICE, INIT, eight snapshots, VOL meters and the reverb.
- The algorithm with two bat toggles and three bank lamps, as on the module; or from a list on the display, or the DAW's programs. Each algorithm keeps its own knob positions; TIME GLOBAL for one TIME for all.
- The panel: an 80s night-drive dashboard. Black lacquer, chrome, a red scanner sweeping while it sounds. The hardware is rendered in 3D, not drawn: knurled knobs with a chrome ring and a glossy black cap, ringed with red lamps; chrome bat toggles on hex nuts; push buttons of translucent tinted plastic, lit from behind. A dot-matrix display of real red lamps with the output's trace. Dust, prints and fine scratches on the lacquer, every knob a little different.
- Right click on any control: the DAW's menu (MIDI learn, automation). Mod wheel on MORPH, CC 74 on FIELD, both around the knob.
- VST3 for Windows, VST3 / AU / Standalone for the Mac, VST3 / LV2 / Standalone for Linux.

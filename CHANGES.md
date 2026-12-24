# FIKH-ST – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 1.7
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.6
- The panel, its light and its patina are kept at the window's size: a repaint only copies its spot. <!-- no-announce -->
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->
- The lamps, windows, buttons and the display are only drawn when they change; the scanner's housing and lens are kept as pictures. <!-- no-announce -->

## 1.5
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->
- Keys and small knobs no longer overlap: a click near the edge of a key (the banks, HOLD to INIT, the snapshots) or of a knob always hits the one under the mouse, not the one beside it <!-- no-announce -->

## 1.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.3
- Sound: the oscillator algorithms run oversampled - WARP, folding and FUSE saturation stay clean on high notes, no false tones beside the note (SHAPER PAIR, ZERO CARRIER and FOLD BASS gain the most). Sounds with strong cross modulation (WARP far out) move a little differently. <!-- no-announce -->

## 1.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.9
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.8.8
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.8.7
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.8.6
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.8.5
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.8.4
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.8.3
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.8.2
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.8.1
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.8.0
- Facelift: the panel as black car paint with the studio mirrored in its clear coat, every knob with its own wear, the room's windows mirrored in the display glass (each display its own part), keys as 80s push lenses flush with the panel, very round, lettering printed black on them (PERFORM all yellow, VERB all red), as on the dashboard of a certain talking car (each with its own wear), larger and brighter names under the knobs and buttons, the VCA knobs centred in their bay, PHONE centred in the header, the name sits higher, a cleaner footer
- More from the car's dashboard: a large voice box that pulses with the sound, the seed in red seven-segment digits, the output as green-yellow-red bar graphs with a printed scale, cream scales round the large knobs, the snapshot keys square and coloured like the console keypad, octagonal bezels on the LFO screens

## 0.7.9
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.7.8
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.7.7
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.7.6
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.7.5
- Tests: a click test (MORPH, WARP, the FX mix and the reverb in and out while a note sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.7.4
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.7.3
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.7.2
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.7.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.7.0
- New: the algorithm is picked with a rotary SELECT switch (positions 1-9: drag, scroll or click a number) and three lit BANK buttons, instead of the two toggles and lamps.
- The display gives the algorithm's second line the full width: long names are no longer cut off.

## 0.6.0
- New panel layout: the knobs are now grouped in three bays of their own - GENERATOR, ALGORITHM and PROCESSOR - with the algorithm display, SELECT switches, SEED and SCAN in the middle.
- New: three lamps in the PROCESSOR bay show which processor the current algorithm uses (DUNGEON, REFLEKTA, DISPERSOR).
- Section zoom works on the three new bays. Sound, presets and automation are unchanged.

## 0.5.2
- Larger print on the panel: the small knobs' names, the button caps and the small headings are easier to read, also on a 1080p screen.

## 0.5.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 0.5.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.4.0
New: PHONE REMOTE. Click PHONE in the header (beside the scanner bar), switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets all sixteen knobs (HOME, FX, FIELD, EDIT), the reverb, HOLD, FREEZE, ALL OFF and the algorithms - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.3.2
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 0.3.1
- Easier to read: the window opens as large as your screen comfortably allows (it was 62 % of the panel, so the print was tiny), and the small titles and legends are a little larger. A size you set yourself is kept as before.

## 0.3.0
- New: four LFOs in a band under the console, each assignable to any knob (WARP, SPAN, MORPH, FUSE, DRIFT, SEED, SCAN, FIELD, MIX, FEED, FORM, TIME, CELL, the VCA and motion, every VERB knob). Per LFO: RATE (0.02 to 20 Hz, or synced to the DAW from 16 bars to 1/32, triplets too), DEPTH (both ways), seven shapes (SINE, TRIANGLE, SAW, RAMP, SQUARE, S&H, DRIFT) and SYNC.
- Click an LFO's little display to pick its target (or scroll on it); right click for MIDI learn and automation. Several LFOs may share a target, their swings add up.
- You see them work: a modulated knob shows an amber lamp on its ring where the value is right now, and each LFO's display draws its wave and where it is.
- The LFOs act after the engine's smoothing, so fast ones arrive in full; an LFO on SEED throws new seeds without crackle.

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

# Kontrol Lights

*English · [Français](README.fr.md)*

Lights the keys (light guide) of a **Komplete Kontrol S88 MK2** keyboard from
**Gig Performer 5** on Windows, so you can see the splits and layers of each
rackspace at a glance. It also gives Gig Performer the keyboard's knobs and the
8 buttons above the screens. It should also work with the S49 MK2 and S61 MK2.

The project has two parts:

| Part | File | Role |
|---|---|---|
| Gig Performer extension | `KontrolLights.dll` | Talks to the keyboard over USB and shows the zones of the MIDI In blocks automatically |
| VST3 plugin "Kontrol Lights Map" | `KontrolLightsMap-vst3.zip` | Editor window to pick the color of each note, one by one or by range, and of the top buttons |

The extension alone is enough to show splits. The plugin is optional.

The language follows Windows: French when Windows is in French, English otherwise.

---

## 1. Installation

### Requirements
- Windows 10 or 11, 64-bit
- Gig Performer 5 (the extension is built with SDK v62)
- A Komplete Kontrol S88 MK2 connected over USB, with the Native Instruments drivers installed

### Download
Get both files from the latest
[Releases](https://github.com/ljadov/s88mk2-gp-lights/releases/latest) page: `KontrolLights.dll` and `KontrolLightsMap-vst3.zip`.

### Install the extension
1. Close Gig Performer.
2. Copy `KontrolLights.dll` to `C:\ProgramData\Gig Performer\Extensions`.
   Create the folder if it doesn't exist. (`C:\ProgramData` is hidden: type the
   path directly in the Explorer address bar.)
3. Start Gig Performer. It offers to load the "Kontrol Lights" extension: accept.
4. Check: menu **Extensions > Kontrol Lights: rainbow test**. The keys should
   light up as a rainbow.

### Install the Kontrol Lights Map plugin (optional)
1. Unzip `KontrolLightsMap-vst3.zip` into `C:\Program Files\Common Files\VST3\`.
   You should get the folder `C:\Program Files\Common Files\VST3\Kontrol Lights Map.vst3`.
2. Start Gig Performer and let it scan the new plugins
   (or start a new scan from the plugin manager).

### Update
Close Gig Performer, replace the files in the same places, then restart. When both
files change in a release, update both: they share data and must be the same version.

---

## 2. Show splits automatically

This is the default behavior. At every rackspace, variation or song part change,
the extension reads the rackspace's **MIDI In** blocks and lights the note range
each one accepts (the block's Min Note / Max Note settings).

1. **Give each MIDI In block a handle**: in the wiring view, right-click the block
   and set its handle. Gig Performer only shows extensions the blocks that have a
   handle. A block without a handle is ignored.
2. By default each block gets a different hue, in this order: blue, green, orange,
   violet, yellow, red, cyan, fuchsia, then the 8 other hues.
3. To choose the color, put its name in the block's name, with a shade if you like:
   "Bass blue", "Pad violet light", "Lead red dark", "Strings mint light".
   All names are in the [color chart](#4-color-chart).
4. Keys covered by several blocks (layers) light up **white**.
5. If there are Komplete Kontrol or OMNI MIDI In blocks, blocks for other
   controllers are ignored.

Zones also update live when a panel widget moves: for example a slider mapped to the
split note (Min Note / Max Note) of a MIDI In block. The widget needs a handle, like the
blocks. Widgets mapped to Kontrol Lights Map parameters (note colors, top button colors,
"Replace", "Leave the lights") update the keyboard the same way.

If you change a block's range without a widget, use
**Extensions > Kontrol Lights: redraw zones**.

---

## 3. Choose the color of each note (Kontrol Lights Map)

1. Insert "Kontrol Lights Map" in the rackspace. No need to wire it: it doesn't
   touch the audio.
2. **Give it a handle** (right-click the block). This is what lets the extension
   read its colors back at every rackspace change.
3. Open its editor:
   - click a key to select it;
   - drag, or Shift+click, to select a range;
   - Ctrl+click to add or remove notes one by one;
   - click a palette color to apply it to the selection.
4. The keyboard updates live while you edit.

Buttons:
- **Transparent**: the key keeps the color of its MIDI In zone. The editor shows
  that color hatched.
- **Off**: the key stays dark, even if a zone covers it.
- **Replace MIDI In zones**: only the plugin's colors are shown.
- **Leave the lights to Komplete Kontrol**: in this rackspace, the extension leaves
  the light guide alone (same as `KK_SetYield(true)`, without a script). Saved with the rackspace.
- **Select all** and **Clear all**.

Colors are saved with the rackspace, like any plugin's settings.

### Top button colors

The "Top buttons (idle)" row above the keyboard in the editor sets the idle color of
each of the 8 buttons above the screens: click a button (Ctrl+click or Shift+click for
several), then a palette color. "Off" turns its light off; "Transparent" puts it back
to the extension's menu setting. When pressed, the light flashes in the same hue, in a
lighter shade. A button left on the menu setting is drawn hatched, in the menu color.
These colors follow the chosen map, so the variation, like the key colors.

### Different colors per variation (song parts)

A rackspace can hold several Kontrol Lights Map: one per variation that needs its own
colors. The extension picks the map from the active variation.

1. Insert one Kontrol Lights Map per variation concerned.
2. Put the **variation name** in its handle (or its displayed name): for example
   `Map Verse` and `Map Chorus` for the "Verse" and "Chorus" variations. You can also
   use the number: `Map V2` targets the 2nd variation.
3. A map whose name targets no variation (for example `Map`) is the default map for
   all other variations.

Colors change as soon as the variation changes, so also at every song part. The
"Leave the lights to Komplete Kontrol" box follows the same rule: it only applies to
its map's variation. The diagnostics tell which map was chosen.

While editing, the keyboard shows the open map, even if it targets another variation.
Change variation (or use "redraw zones") to go back to the normal display. The
editor's colors are an approximation of the keyboard's.

---

## 4. Color chart

The keyboard offers **17 hues** (16 colors and white) in **4 shades**, so 68 colors.
Each color has a name you can use everywhere: in a MIDI In block's name, in GPScript
and in Kontrol Lights Map (the name shows when the mouse is over a color).

![Color chart](docs/palette.svg)

**How to write a name:** the hue, then optionally the shade.
`blue` (bright shade by default), `blue light`, `blue medium`, `blue dark`.
French names work too: `bleu`, `bleu clair`, `bleu moyen`, `bleu sombre`.
The shade can also be a digit: `blue 0` (dark) to `blue 3` (light).
Case and accents are ignored.

| Hue | English | Français | Light | Bright | Medium | Dark |
|---|---|---|---|---|---|---|
| 1 | red | rouge | 7 | 6 | 5 | 4 |
| 2 | orange | orange | 11 | 10 | 9 | 8 |
| 3 | amber | ambre | 15 | 14 | 13 | 12 |
| 4 | gold | doré | 19 | 18 | 17 | 16 |
| 5 | yellow | jaune | 23 | 22 | 21 | 20 |
| 6 | lime | lime | 27 | 26 | 25 | 24 |
| 7 | green | vert | 31 | 30 | 29 | 28 |
| 8 | mint | menthe | 35 | 34 | 33 | 32 |
| 9 | cyan | cyan | 39 | 38 | 37 | 36 |
| 10 | turquoise | turquoise | 43 | 42 | 41 | 40 |
| 11 | blue | bleu | 47 | 46 | 45 | 44 |
| 12 | plum | prune | 51 | 50 | 49 | 48 |
| 13 | violet | violet | 55 | 54 | 53 | 52 |
| 14 | purple | pourpre | 59 | 58 | 57 | 56 |
| 15 | magenta | magenta | 63 | 62 | 61 | 60 |
| 16 | fuchsia | fuchsia | 67 | 66 | 65 | 64 |
| 17 | white | blanc | 71 | 70 | 69 | 68 |

The numbers are the color numbers sent to the keyboard (hue × 4 + shade), usable
directly with `KK_SetKey` and `KK_SetRange`. 0 turns the key off.
Extra words accepted: `pink` / `rose` (fuchsia), `mauve` (violet), `indigo` (plum),
`aqua` (cyan), `marine` (blue), `deep` / `foncé` (dark), `pastel` / `pâle` (light).

The image colors are an approximation: the real look depends on the keyboard's LEDs.

---

## 5. Living with the Komplete Kontrol plugin

The Komplete Kontrol plugin (through NI Hardware Integration Agent) also writes to
the light guide. The extension resends its colors every 250 ms and reconnects within
half a second to take over again. A short flicker is possible when Komplete Kontrol
writes in turn.

In a rackspace where you prefer Komplete Kontrol's display, add to the rackspace script:

```
On Activate
   KK_SetYield(true)
End
```

The extension then leaves the lights alone in this rackspace and takes over again
in the next one.

Without a script: insert Kontrol Lights Map in this rackspace (with a handle) and
tick **Leave the lights to Komplete Kontrol**.

---

## 6. Diagnostics and troubleshooting

Menu **Extensions > Kontrol Lights: diagnostics**, then open the **Script Logger**
(Gig Performer's Window menu) to read the result. It shows:
- whether the keyboard is connected, and the Native Instruments USB interfaces Windows sees;
- the number of write errors and the last error;
- the knob and button USB messages, the MIDI input used and the top button lights;
- the rackspace blocks that have a handle and the range read for each MIDI In block;
- the Kontrol Lights Map found and the number of notes set.

| Symptom | What to check |
|---|---|
| "The extension is too old" | Use the latest `KontrolLights.dll` (SDK v62, Gig Performer 5) |
| "MK2 keyboard not found" | Keyboard plugged in and on; read the interface list in the diagnostics |
| "0 zone(s) shown" | Do the MIDI In blocks have a handle? |
| Lights get erased in some rackspaces | Komplete Kontrol plugin present: see section 5 |
| A knob (CC) is no longer received | See "Knobs and top buttons" below |
| Plugin colors don't come back at rackspace change | Does the Kontrol Lights Map block have a handle? |

### Keyboard in "MIDI mode" (all keys blue) without the Komplete Kontrol plugin

When no Komplete Kontrol plugin is loaded, the Native Instruments service puts the
keyboard back in MIDI mode: all keys turn blue again. The extension resends every
second the message that puts the keyboard back in light guide mode, which is enough
(checked on an S88 MK2 on Windows). If the keys still stay blue, the last resort is
to stop the Native Instruments services (Windows: `services.msc`, look for "NI Hardware
Service", "NI Host Integration Agent" and "NTK Daemon"; check the names on your machine).
Downside: the Komplete Kontrol plugin no longer drives the keyboard (buttons, screens,
navigation) while these services are stopped. MIDI notes still work.

### Knobs and top buttons

To drive the light guide, the extension puts the keyboard in the same mode as the
Komplete Kontrol software. In this mode, the keyboard no longer sends MIDI CCs for its
8 knobs: it sends them over USB. The extension reads them and passes them to
Gig Performer as MIDI CCs coming from the "Komplete Kontrol - 1" input
(knob 1 = CC 14 ... knob 8 = CC 21, channel 1, like the default MIDI template).
Gig Performer's MIDI Learn works as before.

- Other CC numbers: `KK_SetKnobCC(1, 74, 1)` (knob, CC, channel).
- Too slow or too fast: `KK_SetKnobSensitivity(2)` (smaller = faster, 4 by default).
- Starting value of a knob: `KK_SetKnobValue(1, 64)`.
- MIDI input that receives the CCs: detected automatically; otherwise `KK_SetKnobMidiDevice("Komplete Kontrol - 1")`.

The keyboard screens can't show the knob values in this mode: they are drawn by the
Native Instruments software only. Use Gig Performer widgets to see the values.

**Lights follow song parts (default):** in setlist mode, the lights of the 8 buttons
above the screens show the first 8 song parts of the current song: dim when the part
exists, bright when it is selected, off otherwise. The buttons still send their CCs, so
song part selection stays in the Rig Manager (and works with another keyboard too).
Turn it off with **Extensions > Kontrol Lights: button lights follow song parts, on / off** (saved).

The 8 buttons above the screens are sent as CCs: button 1 = CC 112 ...
button 8 = CC 119, channel 1, one value (127) on each press and nothing on release.
Their lights stay dimly lit at all times (white by default) and flash briefly on each
press. They use the same color chart as the keys.

- Other numbers: `KK_SetButtonCC(1, 80, 1)` (button, CC, channel).
- Toggle mode (one press = 127, next press = 0, light on at 127): `KK_SetButtonToggle(1, true)`.
- Turn a light on or off from a script: `KK_SetButtonLight(1, true)`.
- Idle and pressed colors of a button (0 = all): `KK_SetButtonColor(1, KK_ColorByName("blue dark"), KK_ColorByName("blue light"))`.

Settings without a script, in Gig Performer's **Extensions** menu (the result shows
in the Script Logger and is saved for next time):
- "top button color, next / previous" (the 17 colors of the chart);
- "idle button lights brighter / dimmer" (off, dark, medium, bright, light);
- "top buttons, switch single press / toggle";
- "button lights follow song parts, on / off".

The CCs are not passed on when "Leave the lights to Komplete Kontrol" is ticked
(or `KK_SetYield(true)`), since the keyboard then sends them itself.

Test without Gig Performer: install Python, then `pip install hidapi` and
`python tools/test_lightguide.py`. The script lists the keyboard's USB interfaces and
does a rainbow sweep.

---

## 7. GPScript functions

Usable in rackspace, song and gig scripts and in scriptlets.

| Function | Role |
|---|---|
| `KK_SetKeyByName(note, name)` | lights a key with a named color: `KK_SetKeyByName(60, "blue light")` |
| `KK_SetRangeByName(low, high, name)` | lights a range with a named color |
| `KK_ColorByName(name)` | returns the number of a named color (0 if the name is unknown) |
| `KK_SetKey(note, color)` | lights a key (MIDI note; 21 = A0, the lowest on the S88) |
| `KK_SetRange(low, high, color)` | lights a range, inclusive |
| `KK_Clear()` | turns everything off |
| `KK_Color(hue, shade)` | returns a color by numbers: hue 1 to 17, shade 0 (dark) to 3 (light) |
| `KK_IsConnected()` | true when the keyboard is detected |
| `KK_SetAutoZones(bool)` | turns automatic zones on or off (on by default) |
| `KK_RefreshZones()` | re-reads the MIDI In blocks and redraws |
| `KK_SetZoneColor(handle, color)` | forces the zone color of a MIDI In block in this rackspace: `KK_SetZoneColor("Bass", KK_ColorByName("blue light"))` |
| `KK_SetYield(bool)` | `true`: leaves the light guide to the Komplete Kontrol plugin in this rackspace |
| `KK_SetButtonCC(button, cc, channel)` | top button 1 to 8 → CC and channel (default CC 112 to 119, channel 1) |
| `KK_SetButtonToggle(button, bool)` | `true`: each press toggles between 127 and 0 |
| `KK_SetButtonColor(button, idle, active)` | idle and pressed colors of a top button (0 = all) |
| `KK_SetButtonLight(button, bool)` | turns a top button light on or off |
| `KK_SetKnobCC(knob, cc, channel)` | knob 1 to 8 → CC and channel (default CC 14 to 21, channel 1) |
| `KK_SetKnobSensitivity(n)` | knob sensitivity (4 by default, smaller = faster) |
| `KK_SetKnobValue(knob, value)` | starting value 0 to 127 of a knob |
| `KK_SetKnobsToMidi(bool)` | turns sending the knobs as CCs on or off (on by default) |
| `KK_SetKnobMidiDevice(name)` | MIDI input that receives these CCs (empty = automatic) |
| `KK_SetAutoClear(bool)` | turns everything off at every rackspace (when automatic zones are off) |

Example: `scripts/example_rackspace.gpscript`.

---

## 8. Build it yourself

**Extension** (root folder):
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release   # copies the DLL to the Extensions folder
```

**Plugin** (`plugin/` folder, JUCE 7.0.12 downloaded automatically):
```
cmake -S plugin -B build-plugin -DCMAKE_BUILD_TYPE=Release
cmake --build build-plugin --config Release
```

On Windows: Visual Studio 2022 and CMake. From Linux, add
`-DCMAKE_TOOLCHAIN_FILE=mingw-toolchain.cmake` (MinGW-w64); this is how the release
binaries were built.

## Code layout

| Folder | Contents |
|---|---|
| `src/` | Extension: `LibMain` (Gig Performer glue), `KontrolDevice` (USB HID), `Zones` (zone computation) |
| `plugin/` | Kontrol Lights Map VST3 plugin (JUCE) |
| `shared/` | Shared memory format between the extension and the plugin, palette, language |
| `scripts/` | Example GPScript |
| `tools/` | Python keyboard test, unit tests, generation of `docs/palette.svg` |
| `docs/` | Color chart image |

## Known limits
- The light guide USB protocol is not documented by Native Instruments; it comes from
  [SynthesiaKontrol](https://github.com/ojacques/SynthesiaKontrol). The knob, button
  and button light layout was found on a real S88 MK2.
- The keyboard screens are not driven (they belong to the Native Instruments software).
- The palette shown by the plugin is an approximation of the keyboard's colors.
- A MIDI In block's transpose is not taken into account: the zone shown is the note
  range accepted by the block.

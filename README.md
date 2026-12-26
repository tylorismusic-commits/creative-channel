# Creative Channel Suite

**Version 0.1.0 (in development)** · GPL-3.0-or-later · CLAP + LV2 · Linux

Creative Channel Suite is the third Suite channel strip: Suite Channel's
vertical strip with three swappable bays.

- **Colour** — pick any of Patina's five voicings (Valve, Console, Bus, Tape,
  Transformer) or the eleven Suite Rack colour modules (Reel, Ember, Dual
  Tape, Tape Sat, Valve Drive, Tube Drive, Fatten, Console Ch, Bloom, Density,
  Crush — formerly DuTape, Tape Head, Tube Driver, DaTube, Fattener, AC-1).
- **Compressor** — pick any of Comp Suite's ten models (76Blue, 76Black, 2A,
  3A, Xpress, VCA, Clean, Molot, Red, Easy), Focus Channel's continuous
  VCA/FET compressor (Channel Comp) or **Channel 4 Comp**, the console
  channel VCA compressor (soft knee, 1:1..∞:1, +4..-26 dB threshold,
  0.1..4 s release, REL auto release and FAST ATTK) with its own 500-series
  face and GR LED ladder.
- **EQ** — pick any of EQ Suite's eight models, the Focus Channel equaliser
  (Channel EQ) or Suite Channel's 4K console EQ (Dusk 4kE), under neutral
  names: Graphic 10, Passive Program, Suite 4kG, Classic 3-Band, AIR EQ,
  Console 4-Band, Stepped 3-Band, Parallel Passive, Channel EQ, Dusk 4kE.

Everything else is the fixed strip: input trim and polarity, a gate /
expander / ducker, the Focus de-esser and THD drive, an independent strip
HPF/LPF, DYN POST routing, the output fader with safety limiter, and one
strip-wide Off/2x/4x oversampler.  Suite Control sees the strip through the
same shared-memory peer link as Suite Channel Plus and Focus.

## Signal flow

```
Input / polarity -> Colour (picked) -> Gate -> Compressor (picked)
  -> De-esser -> THD -> strip HPF/LPF -> EQ (picked, incl. native filters)
  -> Output fader -> safety limiter
```

`DYN POST` moves gate + compressor + de-esser + THD after the EQ block.
The strip HPF/LPF stay with the EQ.  One oversampler wraps the whole chain,
so latency is 30 samples at 2x and 45 at 4x no matter which models are
picked; Off is zero-latency.

## Build

Requirements: Linux, C++20, CMake >= 3.16, `lv2`.  The CLAP headers,
hearth-dsp and the pinned model pool live under `third_party/`.

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

Install:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCLAP_DIR="$HOME/.clap" -DLV2_DIR="$HOME/.lv2"
cmake --build build -j"$(nproc)"
cmake --install build
```

This installs `~/.clap/CreativeChannelSuite.clap` and
`~/.lv2/creative-channel.lv2/`.

| Bay | Source | Models |
|---|---|---|
| EQ | `eq-suite` @ `73d4b77` | Graphic 10, Passive Program, Suite 4kG, Classic 3-Band, AIR EQ, Console 4-Band, Stepped 3-Band, Parallel Passive |
| EQ | `suite-control` @ `064798a` + `suite-channel` @ `74a95c0` + Dusk 4K core | Channel EQ, Dusk 4kE |
| Comp | `comp-suite` @ `14c04e2` + `suite-control` @ `064798a` + `hearth-dsp` @ `d0bc1d3` | 76Blue, 76Black, 2A, 3A, Xpress, VCA, Clean, Molot, Red, Easy, Channel Comp, Channel 4 Comp |
| Colour | `patina` @ `27fe8e3` + `hearth-dsp` @ `f77afef` | Valve, Console, Bus, Tape, Transformer, Reel, Ember, Dual Tape, Tape Sat, Valve Drive, Tube Drive, Fatten, Console Ch, Bloom, Density, Crush |

## Plugin header and presets

The editor opens with a plugin header in Comp Suite's style: the power button
(a blue power glyph in a dark socket), a preset bar (`‹ name › SAVE`), the
`CREATIVE CHANNEL SUITE` wordmark, and the Suite Control BUS and OS pills.
Clicking the preset name opens the **preset browser** with 19 factory presets
across Vocal, Drums, Bass, Guitars, Mix Bus and Utility, each stored with its
COLOUR / COMP / EQ picks and all parameters. An edited state shows `*` next to
the name. `SAVE` opens a name field in the header; Enter writes a user preset
to `~/.config/creativechannel/presets` (or `$XDG_CONFIG_HOME/creativechannel/presets`).
User presets appear under USER in the browser and right-clicking one deletes
it. The `‹` / `›` arrows step through factory and user presets.  The preset
sheet scrolls with the mouse wheel, Up/Down and PageUp/PageDown keys, or by
dragging its scrollbar.

## Editor and REAPER mixer strip

![Creative Channel Suite — 3-bay 500-series rack + channel strip](docs/creative-channel.png)

![Creative Channel Suite with Suite 4kG, VCA and Console colour](docs/creative-channel-3bay.png)

![Creative Channel Suite with Dusk 4kE, VCA and Console colour](docs/creative-channel-4k.png)

![Creative Channel Suite with Passive Program (Pultec-style)](docs/creative-channel-pultec.png)

![Creative Channel Suite with Channel 4 Comp](docs/creative-channel-channel4comp.png)

![Creative Channel Suite with AIR EQ](docs/creative-channel-air.png)

![Creative Channel Suite with Xpress (PUMP-style) and Stepped 3-Band](docs/creative-channel-diode.png)

![Preset browser](docs/creative-channel-presets.png)

![Model picker sheet](docs/creative-channel-picker.png)

![REAPER embedded mixer strip at narrow width](docs/creative-channel-mcp-list.png)

![REAPER embedded mixer strip in grid mode](docs/creative-channel-mcp-grid.png)

The editor is a **three-bay 500-series rack** with a **channel strip on the
end**, 1128x760 at 1.0x:

- **Three rack bays** (COLOUR, COMPRESSOR, EQUALISER) each wear the faceplate
  and knob style of the hardware/source model they are standing in for.  The
  **COLOUR** module also carries the strip's **INPUT** controls (Input,
  Polarity, Colour In) at the top and the **DE-ESSER / THD** stage at the
  bottom; the **COMPRESSOR** module carries the **GATE** at the bottom; the
  **EQUALISER** module is the picked EQ.  Both console EQ models use the knob
  colours of their original plugins: **Suite 4kG** shows EQ Suite's band
  accents (LF grey, LMF blue, HMF green, HF pink, HPF/LPF near-white) and
  **Dusk 4kE** shows Suite Channel's 4K palette (LF amber, LMF blue, HMF
  green, HF red, HPF/LPF grey; the LF knob turns black in Black voicing).
  Bay knobs use the source panels' tick-ring, dark-skirt and coloured-cap
  construction.  Several modules follow 500-series hardware references in
  vertical control order and colour scheme (not exact clones):
  - **Graphic 10** — black face, blue legends, silver horizontal sliders with
    a red centre stripe, 16 kHz at the top down to 31 Hz at the bottom.
  - **Passive Program** — muted steel-blue face, cream legends, black knobs
    with white pointers, high-frequency section above the low section.
  - **AIR EQ** — bright blue face, white legends, colour-coded knobs in
    hardware order: AIR BAND, AIR GAIN (yellow), 2.5 kHz (orange), 650 Hz
    (red), 160 Hz (green), 40 Hz (steel blue), SUB (black).
  - **Stepped 3-Band** — black face, blue legends, white caps with blue
    rings, HIGH at the top then MID, LOW and the band-pass switch.
  - **Suite 4kG and Dusk 4kE** — vertical console order: filters/voicing at
    the top, then HIGH, HMF, LMF and LOW at the bottom, with the original
    plugins' band knob colours.
  - **76Blue** — brushed-silver face with the bright blue top stripe
    behind the nameplate.
  - **Xpress** — black face, white legends, black knobs with white pointers,
    cyan accent bus with coloured dots, cyan buttons (PUMP-style 500-series
    layout and palette).
  - Stepped multi-position controls on the modules (Pultec boost/atten/freq,
    550A frequency/gain, ratio/attack switches, AIR band, etc.) are drawn as
    **detented rotary knobs** with one tick per position: drag vertically or
    use the wheel to step, right-click to type, double-click to reset.  Only
    two-position switches stay as pills.
- **The end strip** is drawn in Suite Channel's faceplate language: charcoal
  gradient plate with corner screws, translucent black sections with legend-
  colour titles and underlines, tick-ring knobs with dark skirts and
  parameter-coloured caps (blue main, grey filters), flat pills lit in the
  active colour's accent, and a long fader with scale ticks, ribbed-grip
  thumb and gain marks.  It holds FILTERS / ROUTING (HPF, LPF, EQ MIX, EQ IN,
  DYN POST) and a tall OUTPUT section with the fader, LIMIT, stereo peak LED
  ladder and COMP / GATE / DE-ESS GR LED ladders.
- Knobs and faders drag; stepped pills click through values; double-click
  resets; right-click opens typed entry; the mouse wheel nudges a hovered
  control.

In REAPER, right-click the plug-in and choose **Show embedded UI in MCP** (or
**TCP**) for the dedicated mixer strip.  It mirrors the editor: **COLOUR**
(input, polarity, colour in, the picked colour model's controls, then
DE-ESSER / THD), **COMPRESSOR** (the picked compressor's controls, then GATE),
**EQUALISER** (the picked EQ model's controls), **FILTERS / ROUTING**
(HPF/LPF/EQ MIX in their own section) and **OUTPUT** with the long fader and
LED meters.  The header (power glyph, wordmark, BUS) stays fixed while the
modules scroll underneath it with clean clipping, so labels never slide into
the header or each other.  Narrow slots (under 140 px) use a single-column
list with large tick-ring knobs, labels and live values, and full-row pills
below 112 px; wider slots use two or three columns.  Each section and its
knobs take the active model's faceplate colours (including the console EQ
band colours), picker pills (Colour / Comp / EQ) cycle models on click
(right-click cycles backwards), and double-click opens the floating editor.
Pill, title and knob-label text is contrast-checked against its background,
so module names such as Density and 76Blue stay legible on every skin.

![MCP strip with Density colour and 76Blue compressor](docs/creative-channel-mcp-contrast.png)

## Parameter layout

- 0..38 — Suite Control strip contract (copied from Suite Channel Focus):
  Input, EQ In, Comp In, Comp threshold/makeup, Output, BUS, gate,
  oversampling, limiter, pickers.
- 39..69 — shared compressor controls, de-esser, THD, colour bypass, EQ mix.
- 70..165 — EQ Suite's 96 model controls (`eq` block, model-grouped).
- 166..208 — colour block controls (every colour control except the primary
  `color_amount` slot at index 4).
- 209..236 — Channel EQ (Focus) controls.
- 237..239 — Dusk 4kE extra controls; its 12 band controls reuse the
  reserved contract slots 9..20 and become visible only with Dusk 4kE
  loaded.
- 240..244 — Channel 4 Comp controls (ratio, threshold, release, fast
  attack, REL), visible only when that model is loaded.  Total: 245
  parameters.

Inactive models' parameters are stored and automated but hidden in CLAP
(`CLAP_PARAM_IS_HIDDEN`, rescanned on picker changes) and in the editor;
LV2 exposes every port.  The Suite Control peer uses the 128-slot v6 link to
publish a packed view of the active controls (the visible contract/backbone
controls plus the selected colour, compressor and EQ model controls, at most
~80 parameters) together with ParamMeta and formatted readout text, so Suite
Control can select any EQ model and edit the active model's controls.

## Model sources

Pinned copies live in `third_party/suite-pool/` (see `SOURCE.md`).  Displayed
names avoid manufacturer trademarks; the source column preserves attribution.

| Bay | Source | Displayed models |
|---|---|---|
| EQ | `eq-suite` @ `73d4b77` | Graphic 10, Passive Program, Suite 4kG, Classic 3-Band, AIR EQ, Console 4-Band, Stepped 3-Band, Parallel Passive |
| EQ | `suite-control` @ `064798a` + `suite-channel` @ `74a95c0` + Dusk 4K core | Channel EQ, Dusk 4kE |
| Comp | `comp-suite` @ `14c04e2` + `suite-control` @ `064798a` + `hearth-dsp` @ `d0bc1d3` | 76Blue, 76Black, 2A, 3A, Xpress, VCA, Clean, Molot, Red, Easy, Channel Comp, Channel 4 Comp |
| Colour | `patina` @ `27fe8e3` + `hearth-dsp` @ `f77afef` | Valve, Console, Bus, Tape, Transformer, Reel, Ember, Dual Tape, Tape Sat, Valve Drive, Tube Drive, Fatten, Console Ch, Bloom, Density, Crush |

## Licence

GPL-3.0-or-later.  See `LICENSE` and `THIRD_PARTY_NOTICES.md`.

# Creative Channel Suite

**Version 0.1.0 (in development)** · GPL-3.0-or-later · CLAP + LV2 · Linux

Creative Channel Suite is the third Suite channel strip: Suite Channel's
vertical strip with three swappable bays.

- **Colour** — pick any of Patina's five voicings or the eleven Suite Rack
  COLOUR modules (Reel, Ember, DuTape, Tape Head, Tube Driver, DaTube,
  Fattener, AC-1, Bloom, Density, Crush).
- **Compressor** — pick any of Comp Suite's ten models or Suite Channel
  Focus's continuous VCA/FET compressor.
- **EQ** — pick any of EQ Suite's eight models, with the model's own filters
  inside its panel.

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

## Editor and REAPER mixer strip

![Creative Channel Suite — 3-bay 500-series rack + channel strip](docs/creative-channel.png)

![Creative Channel Suite with Pultec, Red and Bus](docs/creative-channel-3bay.png)

![Creative Channel Suite with Massive Passive, Focus compressor and AC-1](docs/creative-channel-massive-focus.png)

![Model picker sheet](docs/creative-channel-picker.png)

![REAPER embedded mixer strip at narrow width](docs/creative-channel-mcp-list.png)

![REAPER embedded mixer strip in grid mode](docs/creative-channel-mcp-grid.png)

The editor is a **three-bay 500-series rack** with a **channel strip on the
end**, 1128x700 at 1.0x:

- **Three rack bays** (COLOUR, COMPRESSOR, EQUALISER) each wear the faceplate
  and knob style of the hardware/source model they are standing in for:
  Patina's cream / graphite / blue / tan / teal skins and Suite Rack's module
  colours for COLOUR, Comp Suite's ten model skins (76Blue brushed silver,
  76Black, 2A warm grey, 3A, Xpress, VCA blue-LED, Clean indigo, Molot olive,
  Red oxblood, Easy ocean) plus the blue-slate Focus strip for COMPRESSOR,
  and EQ Suite's eight hardware palettes for EQUALISER (API 560 silver
  graphic with ten horizontal red-capped band sliders and dB readouts,
  Pultec deep blue, SSL charcoal, Neve 1073 navy with red knobs, Maag, 88R,
  550A silver, Massive Passive champagne).  Bay knobs use the source panels'
  tick-ring, dark-skirt and coloured-cap construction.
- Controls are grouped the way the hardware/source panel groups them (LOW /
  HIGH on Pultec, LF / LMF / HMF / HF / FILTERS on SSL and 88R, four BAND
  rows on Massive Passive, INPUT / EQUALISER on 1073, and so on).
- Click a bay's **MODEL ▾** nameplate to open a picker sheet for that bay.
- **The end strip** is drawn in Suite Channel's faceplate language: charcoal
  gradient plate with corner screws, translucent black sections with legend-
  colour titles and underlines, tick-ring knobs with dark skirts and
  parameter-coloured caps (blue main, green gate, grey filters), flat pills
  lit in the active colour's accent, and a long fader with scale ticks, a
  ribbed-grip thumb and gain marks.  It holds PWR, BUS and OS in the header;
  INPUT; GATE; DE-ESSER / THD; FILTERS / ROUTING (HPF, LPF, EQ MIX, EQ IN,
  DYN POST); and OUTPUT with the fader, LIMIT, stereo LED ladder and
  comp/gate/de-ess GR LED bars.
- Knobs and faders drag; stepped pills click through values; double-click
  resets; right-click opens typed entry; the mouse wheel nudges a hovered
  control.

In REAPER, right-click the plug-in and choose **Show embedded UI in MCP** (or
**TCP**) for the dedicated mixer strip.  Narrow slots (under 140 px) use a
scrollable single-column list with large knobs, labels and live values; wider
slots switch to the three-column grid.  Controls and section tints follow the
active colour, compressor and EQ picks: picker pills (COLOUR / COMP / EQ)
cycle models on click (right-click cycles backwards), the knob rows rebuild
for the new model, and each bay's knobs take its faceplate colours.  Drag
knobs or the output fader, click toggles and selector pills, use the wheel to
scroll the narrow strip, and double-click anywhere to open the full editor in
a floating window.

## Status

DSP engine, parameter table, state, CLAP and LV2 plugins, the Cairo editor
(CLAP X11 GUI and LV2 X11 UI), the REAPER MCP/TCP embedded strip, TTL
metadata and tests are in place.  Still to come: factory and user presets,
LV2 presets and state, and the install script.  See `CHANGELOG.md`.

## Parameter layout

- 0..38 — Suite Control strip contract (copied from Suite Channel Focus):
  Input, EQ In, Comp In, Comp threshold/makeup, Output, BUS, gate,
  oversampling, limiter, pickers.
- 39..69 — shared compressor controls, de-esser, THD, colour bypass, EQ mix.
- 70..165 — EQ Suite's 96 model controls (`eq` block, model-grouped).
- 166..208 — colour block controls (every colour control except the primary
  `color_amount` slot at index 4).

Inactive models' parameters are stored and automated but hidden in CLAP
(`CLAP_PARAM_IS_HIDDEN`, rescanned on picker changes) and in the editor;
LV2 exposes every port.  The Suite Control peer publishes the first 128
parameters, which covers the whole contract and shared backbone.

## Model sources

Pinned copies live in `third_party/suite-pool/` (see `SOURCE.md`):

| Bay | Source | Models |
|---|---|---|
| EQ | `eq-suite` @ `73d4b77` | API 560, Pultec EQP-1A, SSL 4000 G, Neve 1073, Maag EQ4, Neve 88R, API 550A, Massive Passive |
| Comp | `comp-suite` @ `14c04e2` + `suite-control` @ `064798a` | 76Blue, 76Black, 2A, 3A, Xpress, VCA, Clean, Molot, Red, Easy, Focus |
| Colour | `patina` @ `27fe8e3` + `hearth-dsp` @ `f77afef` | Valve, Console, Bus, Tape, Transformer, Reel, Ember, DuTape, Tape Head, Tube Driver, DaTube, Fattener, AC-1, Bloom, Density, Crush |

## Licence

GPL-3.0-or-later.  See `LICENSE` and `THIRD_PARTY_NOTICES.md`.

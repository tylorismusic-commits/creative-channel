# Changelog

## 0.1.0 — in development (2026-12-25)

First slice of Creative Channel Suite, built against the pinned EQ Suite,
Comp Suite, Focus, Patina and Suite Rack model sources.

### Added

- Swappable-bay DSP engine: 16 colour models (Patina 5 + Suite Rack 11),
  11 compressor models (Comp Suite 10 + Focus), 8 EQ models (EQ Suite),
  with 10 ms crossfades on picker changes and one strip-wide Off/2x/4x
  oversampler (30 / 45 samples latency at 2x / 4x).
- Fixed backbone: input trim/polarity, gate/expander/ducker, Focus de-esser,
  THD, independent strip HPF/LPF, DYN POST routing, output fader, -0.2 dBFS
  safety limiter, PWR bypass, comp/gate/de-ess GR and peak metering.
- Union parameter table (209 parameters): Suite Control strip contract at
  indices 0..38, shared backbone and comp controls, 96 EQ block parameters
  adapted from EQ Suite's own table, 43 colour block parameters.  Inactive
  models' parameters are hidden and rescanned in CLAP; LV2 keeps all ports.
- Host state blob that stores every model block, including inactive ones.
- CLAP plugin (`CreativeChannelSuite.clap`): parameters, state, audio +
  sidechain ports, latency, picker-change rescan, deferred oversampling
  restart, Suite Control strip peer registration (first 128 parameters).
- LV2 plugin (`creative-channel.lv2`): control ports mirror the parameter
  ids, sidechain inputs, meter and latency outputs; TTL generated from the
  parameter table by `tools/gen_ttl.cpp`.
- Tests: per-model parity against EQ Suite (8), Comp Suite (10), Focus VCA
  and FET, Patina (5); chain, bypass, DYN POST, crossfade, oversampling
  latency, state round-trip, peer registry, TTL check, CLAP host smoke.

## 0.1.0 (continued)

### Added — editor and mixer strip

- Cairo editor panel (760x1180, fit-to-screen) with the three picker sheets
  (16 colour / 11 compressor / 8 EQ models), swapped model panels, knobs,
  stepped pills, toggles, output fader, GR and output meters, model notes,
  drag editing, double-click reset, mouse-wheel nudges and right-click typed
  entry.  CLAP X11 GUI runs the editor on its own thread; LV2 X11 UI shares
  the same panel via `creative_channel_ui.so` and the idle interface.
- REAPER MCP/TCP embedded strip (`cockos.reaper_embedui`): model-aware
  layout with a scrollable single-column list below 140 px and a three-column
  grid at 140 px and wider; picker pills cycle models, knobs/faders drag,
  toggles and selectors click, wheel scrolls the narrow strip; double-click
  opens the floating editor.  Exposed through the CLAP build and covered by
  the CLAP host test.
- `ccs_ui_preview` renders offscreen panel snapshots for layout review;
  `ccs_panel_test` drives pickers, drags, toggles, stepping and typed entry.

### Still to do

- Factory and user presets, LV2 presets and LV2 state.
- Install script and preset content.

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

### Still to do

- Cairo/X11 editor with the three model pickers, swapped bay panels and
  REAPER MCP/TCP embedded strip.
- Factory and user presets, LV2 presets.
- LV2 state and UI, install script and docs.

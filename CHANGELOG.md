# Changelog

## 0.1.0 — in development (2026-12-25)

### Fixed — Channel 4 Comp spacing and Suite Control peer view

- Channel 4 Comp face spacing: the REL button moved up clear of the
  RELEASE knob label, the COMP bar moved down slightly so the release
  time readout is no longer clipped, the IN button was made more compact,
  and the LED ladder shifted to keep the reference layout balanced.
- The Suite Control peer slot now publishes a packed view of the currently
  visible controls (at most ~80 of the 245 parameters, always inside the
  128-slot v6 limit), with full `ParamMeta`, owner-formatted readout text and
  metadata republished whenever a colour, compressor or EQ model changes.
  Suite Control can select all 10 EQ models (no more Brown/Black toggling
  between model 0 and 1) and edit the active EQ model's bands for every
  model, not only Dusk 4kE.
- Host track identity is refreshed periodically through the CLAP main-thread
  callback so later track info updates reach Suite Control.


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

### Changed — 3-bay 500-series rack editor

- Replaced the single-column editor with a three-bay 500-series rack
  (COLOUR / COMPRESSOR / EQUALISER) in a rack frame with brushed rails and
  threaded holes, plus an end channel strip for the fixed Suite Channel /
  Focus controls (INPUT, GATE, DE-ESSER / THD, FILTERS / ROUTING, OUTPUT,
  PWR / BUS / OS).  The editor is 1128x700 at 1.0x.
- Each bay now wears the faceplate palette of the selected model's
  hardware/source plugin and groups its controls like that model's panel:
  Patina and Suite Rack skins for COLOUR, Comp Suite's ten model skins and
  the blue-slate Focus strip for COMPRESSOR, and EQ Suite's eight model
  skins (including the API 560's ten vertical faders) for EQUALISER.
- The REAPER MCP/TCP embedded strip follows the same bay skins: knobs,
  pills and section tints take the active model's colours.
- Fixed `formatParamValue` returning On/Off for stepped parameters without
  option names (the compressor ratio shown as ratio again).

### Changed — hardware-style bays and Suite Channel end strip

- The end channel strip now follows Suite Channel's faceplate: charcoal
  gradient plate with screws, translucent black sections with legend-colour
  titles and underlines, tick-ring knobs with dark skirts and
  parameter-coloured caps (blue main, green gate, grey filters), flat
  accent-lit pills (accent follows the active colour) and a long fader with
  scale ticks, ribbed-grip thumb and gain marks.  The output bay uses a
  stereo LED ladder plus comp/gate/de-ess LED bars.
- Bay knobs use the source plugins' tick-ring, shadow, dark skirt and
  coloured cap construction instead of the previous value-ring knobs.
- API 560 now shows its ten bands as horizontal sliders with dB readouts
  stacked down the module.  More concise hardware legends across the bays
  (Pultec BOOST/ATTEN/FREQ/CUT FREQ/BW, Massive Passive MODE/FREQ/GAIN/
  SHELF/BW per band, 1073 XFMR/DRIVE, compressor THRESH/DIST/SAT etc.).
- The embedded MCP/TCP strip accent follows the active colour (orange for
  Valve by default) to match.

### Changed — Focus EQ, 4K EQ, rebalanced layout, embedded strip upgrade

- Added two EQ models (pool is now 10): **Focus EQ** (Suite Channel Focus's
  ISA-style four-band equaliser with LF/LMF/HMF/HF, per-band In, LMF/HMF x3,
  bell switches, Peak filter with x10, HPF/LPF with x3 and /3, ISA/Wide
  slope, All EQ; 28 parameters) and **4K EQ** (Suite Channel's Dusk console
  EQ with Brown / Black voicings, HPF/LPF and LF/LMF/HMF/HF with bell
  switches; its 12 band controls reuse the reserved contract slots 9..20 and
  three controls are appended).  Parameter count is now 240.
- Rebalanced the rack so the end strip is not cramped: the COLOUR module
  now shows **INPUT** (Input, Polarity, Colour In) at the top and
  **DE-ESSER / THD** at the bottom; the COMPRESSOR module shows the **GATE**
  at the bottom; the end strip keeps only FILTERS / ROUTING and a tall
  OUTPUT section with the long fader and five vertical LED ladders
  (OUT L/R, COMP, GATE, DE-ESS).
- Rebuilt the REAPER MCP/TCP embedded strip: it now follows the same module
  structure (COLOUR + DE-ESSER/THD, COMPRESSOR + GATE, EQUALISER, OUTPUT),
  uses the editor's tick-ring/skirt/cap knobs, flat accent pills, suite-style
  fader with gain marks and LED ladders, gives pill buttons a full row at
  very narrow widths, and supports all ten EQ models including Focus EQ and
  4K EQ.
- Fixed unreadable pill text on the 2A and VCA compressor skins and the gate
  Hold legend.

### Added — plugin header, presets, neutral module names, console EQ colours

- New Comp Suite-style plugin header above the rack: power button drawn as
  Comp Suite's blue power glyph in a dark socket, preset bar (`‹ name ›
  SAVE`), `CREATIVE CHANNEL SUITE` wordmark and subtitle, and BUS/OS pills.
  The old strip-internal header was removed and the strip starts directly
  with FILTERS / ROUTING, giving the OUTPUT fader even more height.
- Preset browser with 19 factory presets in Vocal, Drums, Bass, Guitars, Mix
  Bus and Utility, each storing its COLOUR / COMP / EQ picks and all
  parameters.  Edited states show `*`; `‹`/`›` step through presets.  `SAVE`
  opens a name field in the header and writes a user preset to
  `~/.config/creativechannel/presets`; user presets show under USER and can
  be deleted with right-click.  Factory presets are validated by a test.
- Module display names changed to neutral, non-trademarked names (pickers,
  notes, host parameter labels and LV2 TTL): EQ — Graphic 10, Passive
  Program, Console G, Classic 3-Band, AIR EQ, Console 4-Band, Stepped 3-Band,
  Parallel Passive, Channel EQ, 4K Console; Comp — FET Blue, FET Black,
  Opto 2, Opto 3, Diode, Bus VCA, Clean, Colour Comp, Red VCA, Drum Comp,
  Channel Comp; Colour — Valve, Console, Bus, Tape, Transformer, Reel, Ember,
  Dual Tape, Tape Sat, Valve Drive, Tube Drive, Fatten, Console Ch, Bloom,
  Density, Crush.
- Console G and 4K Console knobs now use the exact band colours of their
  original plugins: Console G follows EQ Suite's accents (LF grey, LMF blue,
  HMF green, HF pink, HPF/LPF near-white); 4K Console follows Suite Channel's
  4K palette (LF amber — black in Black voicing — LMF blue, HMF green, HF red,
  HPF/LPF grey).  Applied in both the editor and the embedded strip.

### Fixed — MCP/TCP embedded strip

- Section backgrounds and titles now scroll with their controls and all
  content is clipped below the fixed header, so nothing slides under the
  header or overlaps while scrolling.
- HPF/LPF/EQ MIX moved out of the EQUALISER module into their own FILTERS /
  ROUTING section (with EQ IN and DYN POST), removing the cramped labels.
- Grid-mode knobs are taller with clear space between the tick ring and the
  label; slots narrower than 215 px use two columns; pills take one per row
  below 112 px.
- Embedded header uses the same Comp Suite-style power glyph and opaque band.

### Changed — 500-series reference styling and console EQ order

- SSL-family EQs are no longer upside down: Console G and 4K Console now
  stack FILTERS/voicing at the top, then HF, HMF, LMF and LF at the bottom
  (matching the console strips and the SSL 500-series module reference).
- Graphic 10: black face, blue legends, silver horizontal sliders with a red
  centre stripe, 16 kHz at the top down to 31 Hz at the bottom.
- Passive Program: muted steel-blue face, cream legends, black knobs with
  white pointers, HIGH section above LOW.
- AIR EQ: bright blue face, white legends, band-coloured knobs in hardware
  order (AIR BAND, AIR GAIN yellow, 2.5 kHz orange, 650 Hz red, 160 Hz green,
  40 Hz steel blue, SUB black).
- Stepped 3-Band: black face, blue legends, white caps with blue rings,
  HIGH top -> MID -> LOW -> band-pass.
- FET Blue: bright blue top stripe behind the nameplate over the silver face.
- Diode: black face, white legends, black knobs with white pointers, cyan
  accent bus with coloured dots and cyan buttons (PUMP-style reference).
- Embedded MCP/TCP EQUALISER now uses the same block order as the editor for
  every EQ model (including HF-first console EQs and the AIR EQ order).

### Fixed — stepped module controls are rotary knobs

- Multi-position stepped controls on the modules now render as detented
  rotary knobs with one tick mark per position instead of flat pills:
  Pultec boost/atten/frequency and bandwidth selectors, 550A frequency/gain
  controls, EQ mode/frequency switches, compressor ratio, 76 attack/release
  steps, distortion, attack mode, stereo mode, drum type, character,
  saturation, the AIR band selector and the gate mode switch.  Drag vertically
  (or wheel) to step them, right-click for typed entry, double-click to reset.
  Two-position switches (bell, shelf, x3, band in, etc.) remain pills.

### Changed — module names aligned with their source plugins; MCP legibility

- Models pulled from EQ Suite and Comp Suite now use the names those plugins
  display: Comp Suite — 76Blue, 76Black, 2A, 3A, Xpress, VCA, Clean, Molot,
  Red, Easy; EQ Suite — Graphic 10, Passive Program, Classic 3-Band, AIR EQ,
  Console 4-Band, Stepped 3-Band, Parallel Passive.  The two console EQs are
  shown as **Suite 4kG** (G-series) and **Dusk 4kE** (Dusk 4K core), and the
  Focus-derived models as Channel EQ and Channel Comp.
- REAPER embedded strip legibility: larger pill fonts with minimum 8.6 px,
  taller pills and extra space between section titles and the first row,
  titles clipped to their section width, and picker pills showing just the
  model name at narrow widths.

### Added — Channel 4 Comp

- **Channel 4 Comp** is now a twelfth compressor model in Creative Channel
  Suite (and a new module in Suite Rack), built on the new
  `hearth-dsp` `Channel4Comp`: stereo-linked feed-forward console-channel VCA
  with a soft knee, RMS-weighted detector, continuous 1:1..infinity:1 ratio,
  +4..-26 dB threshold, 0.1..4 s release, program-dependent REL auto release
  and FAST ATTK (3 ms versus 30 ms).  There is no make-up stage, as on the
  console channel strip.
- The bay has a dedicated charcoal 500-series face with grey metal knobs,
  pale buttons and a five-LED GR ladder (20 / 14 / 10 / 6 / 3 dB), plus a
  `COMP IN` toggle.
- Parameters appended at indices 240..244 (`c4c_ratio`, `c4c_threshold`,
  `c4c_release`, `c4c_fast`, `c4c_rel`), hidden unless comp model 11 is
  selected; parameter total is now 245.

### Fixed — preset browser scrolling, Channel 4 Comp face, MCP contrast

- The preset browser sheet now scrolls in the editor: the CLAP and LV2 X11
  event loops forward wheel buttons 4/5 to the panel (previously they were
  treated as left clicks), the scrollbar can be dragged, and Up / Down /
  PageUp / PageDown scroll the list.  Clicking blank space inside the sheet
  no longer dismisses it.
- Channel 4 Comp now closely follows the 500-series console channel dynamics
  reference: charcoal brushed face, CHANNEL 4 / E-DYN nameplate with the
  black round model selector, light grey knobs with white pointers and dot
  rings, grey square FAST ATTK / REL / IN buttons, white COMP and
  GATE / EXP bars, dual-column 20/14/10/6/3 dB LED ladder, and green
  RANGE / THRESH / RELEASE / HOLD knobs with the GATE IN and FAST ATK
  controls in the lower expander section; REL/Fast/In labels and scale end
  marks match the hardware layout.
- REAPER MCP/TCP embedded strip text is now contrast-checked against each
  pill and card background, fixing invisible module names such as Density
  (orange on orange) and 76Blue (dark on dark) and their section titles and
  knob labels.

### Still to do

- LV2 presets and LV2 state.
- Install script and extra preset content.

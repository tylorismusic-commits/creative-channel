# suite-pool — pinned model sources

Creative Channel Suite borrows the model engines of the Suite plugins by
vendoring pinned, unmodified copies of the header-only DSP files.  Inactive
models are not tracked; re-syncing is a deliberate task followed by a parity
test run.

| Directory | Source repo | Commit | Files |
|---|---|---|---|
| `eq/` | `tylorismusic-commits/eq-suite` | `73d4b77921efd61ca562882c2562cdfbad0fd9ab` | `src/dsp/**`, `src/params.hpp`, `src/value_text.hpp` → `eq/` |
| `comp/` | `tylorismusic-commits/comp-suite` | `14c04e2da83971a55ecd6094e525c8101f58db0b` | `src/dsp/*.hpp` → `comp/` |
| `focus/` | `tylorismusic-commits/suite-control` | `064798ae9b4df479b174160c96817ea350c281f7` | `channel-focus/src/dsp/{controls,comp_vca,comp_fet,deesser,gate,focus_eq}.hpp` → `focus/` |
| `suite-channel/` | `tylorismusic-commits/suite-channel` | `74a95c092385727ed0e49f00d53a1d40997e5901` | `src/dsp/{controls,eq4k}.hpp` → `suite-channel/dsp/` |
| `patina/` | `tylorismusic-commits/patina` | `27fe8e3a0bb91871288db7baec5104c4c9fe71d0` | `src/dsp/{controls,saturation}.hpp` → `patina/dsp/` |

Local modifications to vendored files (kept minimal):

- `patina/dsp/saturation.hpp`: the include `"dsp/controls.hpp"` became
  `"controls.hpp"` so the two Patina files can sit together without an
  extra include directory.
- `suite-channel/dsp/{controls,eq4k}.hpp`: the namespace `suite` was renamed
  `sch` so the Suite Channel controls struct can coexist with Focus's
  `suite::Controls` (both are `suite` upstream and have different fields).

`third_party/dusk-4k/` is the vendored Dusk Audio 4K EQ 2 core from Suite
Channel's `third_party/dusk-4k` (originally `dusk-audio/dusk-audio-plugins`
@ `51537da6219f9d3f344b012da0cdc1ff19820a42`, GPL-3.0; see its
`PROVENANCE.txt` and `LICENSE`).  `eq4k.hpp` wraps it; `FourKEQDSP.cpp` is
compiled into the CLAP, LV2 and DSP-test targets.

The eleven Suite Rack colour modules (`reel`, `ember`, `du_tape`, `tapehead`,
`tubedriver`, `datube`, `fattener`, `ac1`, `bloom`, `density`, `crush`) and the
shared `hearth-dsp` utilities are consumed through the `third_party/hearth-dsp`
submodule (pinned at `f77afef438e651f0a1bc328ad90e089beade9e19`).

All sources are GPL-3.0-or-later by the same author.  JClones-derived modules
retain their notices from the source repositories.

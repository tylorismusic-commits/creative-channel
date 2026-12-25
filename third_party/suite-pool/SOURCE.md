# suite-pool — pinned model sources

Creative Channel Suite borrows the model engines of the Suite plugins by
vendoring pinned, unmodified copies of the header-only DSP files.  Inactive
models are not tracked; re-syncing is a deliberate task followed by a parity
test run.

| Directory | Source repo | Commit | Files |
|---|---|---|---|
| `eq/` | `tylorismusic-commits/eq-suite` | `73d4b77921efd61ca562882c2562cdfbad0fd9ab` | `src/dsp/**`, `src/params.hpp`, `src/value_text.hpp` → `eq/` |
| `comp/` | `tylorismusic-commits/comp-suite` | `14c04e2da83971a55ecd6094e525c8101f58db0b` | `src/dsp/*.hpp` → `comp/` |
| `focus/` | `tylorismusic-commits/suite-control` | `064798ae9b4df479b174160c96817ea350c281f7` | `channel-focus/src/dsp/{controls,comp_vca,comp_fet,deesser,gate}.hpp` → `focus/` |
| `patina/` | `tylorismusic-commits/patina` | `27fe8e3a0bb91871288db7baec5104c4c9fe71d0` | `src/dsp/{controls,saturation}.hpp` → `patina/dsp/` |

Local modifications to vendored files (kept minimal):

- `patina/dsp/saturation.hpp`: the include `"dsp/controls.hpp"` became
  `"controls.hpp"` so the two Patina files can sit together without an
  extra include directory.

The eleven Suite Rack colour modules (`reel`, `ember`, `du_tape`, `tapehead`,
`tubedriver`, `datube`, `fattener`, `ac1`, `bloom`, `density`, `crush`) and the
shared `hearth-dsp` utilities are consumed through the `third_party/hearth-dsp`
submodule (pinned at `f77afef438e651f0a1bc328ad90e089beade9e19`).

All sources are GPL-3.0-or-later by the same author.  JClones-derived modules
retain their notices from the source repositories.

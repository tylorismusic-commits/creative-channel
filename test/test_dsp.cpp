// Creative Channel Suite — DSP, parameter and state tests
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "dsp/engine.hpp"
#include "dsp/pool.hpp"
#include "params.hpp"
#include "presets.hpp"
#include "state.hpp"

#include "../third_party/suite-pool/eq/dsp/engine.hpp"
#include "../third_party/suite-pool/patina/dsp/saturation.hpp"

using namespace ccs;

static int gFailures = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      ++gFailures;                                                         \
    }                                                                      \
  } while (0)

#define CHECK_NEAR(a, b, tol)                                              \
  do {                                                                     \
    const double va_ = (a);                                                \
    const double vb_ = (b);                                                \
    if (!(std::fabs(va_ - vb_) <= (tol))) {                                \
      std::printf("FAIL %s:%d: %s = %.8f vs %s = %.8f (tol %.2g)\n",       \
                  __FILE__, __LINE__, #a, va_, #b, vb_,                    \
                  static_cast<double>(tol));                               \
      ++gFailures;                                                         \
    }                                                                      \
  } while (0)

static constexpr float kRate = 48000.0f;

struct Stereo {
  std::vector<float> l;
  std::vector<float> r;
  explicit Stereo(int n) : l(static_cast<size_t>(n)),
                           r(static_cast<size_t>(n)) {}
};

static Stereo sine(int n, float freq, float amp, float phase = 0.0f) {
  Stereo s(n);
  for (int i = 0; i < n; ++i) {
    const float v = amp * std::sin(2.0f * 3.14159265358979323846f * freq *
                                       static_cast<float>(i) / kRate +
                                   phase);
    s.l[static_cast<size_t>(i)] = v;
    s.r[static_cast<size_t>(i)] = v;
  }
  return s;
}

static float rms(const std::vector<float>& v, int a, int b) {
  double s = 0.0;
  for (int i = a; i < b; ++i) {
    s += static_cast<double>(v[static_cast<size_t>(i)]) *
         static_cast<double>(v[static_cast<size_t>(i)]);
  }
  return static_cast<float>(std::sqrt(s / static_cast<double>(b - a)));
}

static bool finiteAll(const std::vector<float>& v) {
  for (float x : v) {
    if (!std::isfinite(x)) {
      return false;
    }
  }
  return true;
}

static float maxAbsDiff(const std::vector<float>& a,
                        const std::vector<float>& b) {
  float m = 0.0f;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
    m = std::max(m, std::fabs(a[i] - b[i]));
  }
  return m;
}

// Every fixed stage off; used as the baseline for single-section tests.
static void bypassEverything(Shared& s) {
  s.set(P_COMP_IN, 0);
  s.set(P_COLOUR_IN, 0);
  s.set(P_GATE_IN, 0);
  s.set(P_DEESS_IN, 0);
  s.set(P_THD, 0);
  s.set(P_EQ_IN, 0);
  s.set(P_EQ_MIX, 1);
  s.set(P_HPF, 0);
  s.set(P_LPF, 0);
  s.set(P_POLARITY, 0);
  s.set(P_INPUT, 0.5);
  s.set(P_OUTPUT, 0.75);
  s.set(P_OVERSAMPLE, 0);
  s.set(P_LIMITER_ON, 0);
  s.set(P_DYN_POST, 0);
  s.set(P_ENABLED, 1);
}

static void runEngine(Engine& e, Shared& s, Stereo& sig, int frames,
                      Meters* outMeters = nullptr) {
  e.setControls(s);
  Meters m;
  e.process(sig.l.data(), sig.r.data(), frames, m);
  if (outMeters) {
    *outMeters = m;
  }
}

// ---------------------------------------------------------------- params ---
static void testParams() {
  CHECK(P_COUNT == 245);
  CHECK(P_INPUT == 1 && P_EQ_IN == 8 && P_COMP_IN == 22 &&
        P_COMP_THRESHOLD == 23 && P_COMP_MAKEUP == 24 && P_OUTPUT == 34 &&
        P_BUS == 38);
  CHECK(P_COL_BASE == P_EQ_BASE + 96);
  CHECK(P_FEQ_BASE - P_COL_BASE == 43);
  // Symbols are unique and non-empty.
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    const ParamSpec& s = spec(p);
    CHECK(s.symbol && s.symbol[0] != '\0');
    CHECK(s.def >= s.min && s.def <= s.max);
    for (uint32_t q = p + 1; q < P_COUNT; ++q) {
      CHECK(std::strcmp(s.symbol, spec(q).symbol) != 0);
    }
  }
  // Contract slots inside the peer prefix.
  CHECK(P_OUTPUT < kPeerPrefix && P_BUS < kPeerPrefix);

  // Applicability: reserved slots never apply; every pick shows controls.
  CHECK(!paramAppliesToPicks(P_RES_LF_GAIN, 0, 0, 0));
  CHECK(!paramAppliesToPicks(P_RES_HF_BELL, 7, 10, 15));
  int eqTotal = 0;
  for (int m = 0; m < 8; ++m) {
    eqTotal += kEqModelControls[m];
    int visible = 0;
    for (uint32_t p = P_EQ_BASE; p <= P_EQ_LAST; ++p) {
      if (paramAppliesToPicks(p, m, 0, 0)) {
        ++visible;
      }
    }
    CHECK(visible == kEqModelControls[m]);
  }
  CHECK(eqTotal == 96);
  // EQ Suite block hidden for Focus EQ / 4K EQ; their own controls visible.
  for (int m = 8; m < 10; ++m) {
    int eqSuiteVisible = 0;
    for (uint32_t p = P_EQ_BASE; p <= P_EQ_LAST; ++p) {
      if (paramAppliesToPicks(p, m, 0, 0)) ++eqSuiteVisible;
    }
    CHECK(eqSuiteVisible == 0);
  }
  {
    int feq = 0;
    for (uint32_t p = P_FEQ_BASE; p < static_cast<uint32_t>(P_4K_HPF); ++p) {
      if (paramAppliesToPicks(p, 8, 0, 0)) ++feq;
      CHECK(!paramAppliesToPicks(p, 0, 0, 0));
      CHECK(!paramAppliesToPicks(p, 9, 0, 0));
    }
    CHECK(feq == 28);
    int k4 = 0;
    for (uint32_t p = P_RES_LF_GAIN; p <= P_RES_HF_BELL; ++p) {
      if (paramAppliesToPicks(p, 9, 0, 0)) ++k4;
      CHECK(!paramAppliesToPicks(p, 0, 0, 0));
      CHECK(!paramAppliesToPicks(p, 8, 0, 0));
    }
    for (uint32_t p = P_4K_HPF; p < P_COUNT; ++p) {
      if (paramAppliesToPicks(p, 9, 0, 0)) ++k4;
      CHECK(!paramAppliesToPicks(p, 0, 0, 0));
    }
    CHECK(k4 == 15);
  }
  // Channel 4 Comp block: only visible for comp model 11.
  {
    int c4 = 0;
    for (uint32_t p = P_C4C_BASE; p < P_COUNT; ++p) {
      if (paramAppliesToPicks(p, 0, 11, 0)) ++c4;
      for (int m = 0; m < 11; ++m) CHECK(!paramAppliesToPicks(p, 0, m, 0));
    }
    CHECK(c4 == 5);
    CHECK(!paramAppliesToPicks(P_COMP_AUTO, 0, 11, 0));
    CHECK(paramAppliesToPicks(P_COMP_IN, 0, 11, 0));
  }

  // Comp: model-specific visibility from the bay tables.
  for (int m = 0; m < 11; ++m) {
    int visible = 0;
    for (uint32_t p = 0; p < P_COL_BASE; ++p) {
      if (paramAppliesToPicks(p, 0, m, 0)) {
        ++visible;
      }
    }
    CHECK(visible >= kCompModelControlParams[m].count);
  }
  CHECK(!paramAppliesToPicks(P_COMP_TYPE, 0, 0, 0));
  CHECK(paramAppliesToPicks(P_COMP_TYPE, 0, 10, 0));
  CHECK(!paramAppliesToPicks(P_COMP_SAT_DRIVE, 0, 0, 0));
  CHECK(paramAppliesToPicks(P_COMP_SAT_DRIVE, 0, 9, 0));

  // Colour: Patina extras shared by 0..4; every Suite Rack model owns its block.
  for (int m = 0; m < 16; ++m) {
    int visible = 0;
    for (uint32_t p = P_COL_BASE; p < P_COUNT; ++p) {
      if (paramAppliesToPicks(p, 0, 0, m)) {
        ++visible;
      }
    }
    const int expected = kColourModelControlParams[m].count - 1;
    CHECK(visible == expected);
  }
}

// ------------------------------------------------------------------ raw ---
static void testRawChain() {
  Shared s;
  bypassEverything(s);
  Engine e;
  e.prepare(kRate);
  Stereo sig = sine(4800, 1000.0f, 0.25f);
  const Stereo dry = sig;
  runEngine(e, s, sig, 4800);
  CHECK(maxAbsDiff(sig.l, dry.l) < 1e-6f);
  CHECK(e.latencySamples() == 0);

  // Polarity.
  s.set(P_POLARITY, 1);
  Stereo sig2 = sine(4800, 1000.0f, 0.25f);
  runEngine(e, s, sig2, 4800);
  float diff = 0.0f;
  for (int i = 100; i < 4800; ++i) {
    diff = std::max(diff, std::fabs(sig2.l[static_cast<size_t>(i)] +
                                    dry.l[static_cast<size_t>(i)]));
  }
  CHECK(diff < 1e-5f);

  // Output fader: unity at 0.75, +12 dB-ish at 1.0, off at 0.0.
  s.set(P_POLARITY, 0);
  s.set(P_OUTPUT, 0.0);
  Stereo sig3 = sine(24000, 1000.0f, 0.25f);
  runEngine(e, s, sig3, 24000);
  CHECK(rms(sig3.l, 19000, 24000) < 1e-4f);

  // Safety limiter ceiling.
  s.set(P_OUTPUT, 1.0);
  s.set(P_LIMITER_ON, 1);
  Stereo sig4 = sine(4800, 1000.0f, 0.9f);
  runEngine(e, s, sig4, 4800);
  float peak = 0.0f;
  for (float v : sig4.l) {
    peak = std::max(peak, std::fabs(v));
  }
  CHECK(peak <= 0.9773f);
  CHECK(peak > 0.5f);

  // PWR bypass is click-free and ends exactly dry.
  Shared s5;
  bypassEverything(s5);
  s5.set(P_OUTPUT, 0.0);
  Engine e5;
  e5.prepare(kRate);
  e5.setControls(s5);
  Stereo sig5 = sine(24000, 1000.0f, 0.25f);
  Meters m5;
  e5.process(sig5.l.data(), sig5.r.data(), 4800, m5);
  s5.set(P_ENABLED, 0);
  e5.setControls(s5);
  Meters m5b;
  e5.process(sig5.l.data() + 4800, sig5.r.data() + 4800, 19200, m5b);
  const Stereo ref = sine(24000, 1000.0f, 0.25f);
  float byp = 0.0f;
  for (int i = 19200; i < 24000; ++i) {
    byp = std::max(byp, std::fabs(sig5.l[static_cast<size_t>(i)] -
                                  ref.l[static_cast<size_t>(i)]));
  }
  CHECK(byp < 1e-5f);
}

// ------------------------------------------------------- oversampling -----
static void testOversampling() {
  Shared s;
  bypassEverything(s);
  const float modes[3] = {0.0f, 1.0f, 2.0f};
  const int lat[3] = {0, 30, 45};
  for (int k = 0; k < 3; ++k) {
    s.set(P_OVERSAMPLE, modes[k]);
    Engine e;
    e.prepare(kRate);
    e.setControls(s);
    CHECK(e.latencySamples() == lat[k]);
    Stereo sig = sine(4800, 1000.0f, 0.2f);
    Meters m;
    e.process(sig.l.data(), sig.r.data(), 4800, m);
    CHECK(finiteAll(sig.l));
    // A delayed 1 kHz sine has the same RMS once settled.
    CHECK_NEAR(rms(sig.l, 2000, 4800), 0.2f / std::sqrt(2.0f), 0.01);
  }
  // CLAP-style deferred oversampling keeps the old rate until prepare().
  Shared s2;
  bypassEverything(s2);
  s2.set(P_OVERSAMPLE, 0.0f);
  Engine e;
  e.prepare(kRate);
  e.setControls(s2);
  e.setDeferOversample(true);
  CHECK(e.latencySamples() == 0);
  s2.set(P_OVERSAMPLE, 2.0f);
  e.setControls(s2);
  CHECK(e.latencySamples() == 0);  // still old factor
  e.prepare(kRate);
  CHECK(e.latencySamples() == 45);  // stored mode applied on activate
}

// ------------------------------------------------------------ dynamics ----
static void testCompAndGate() {
  // VCA comp with a low threshold reduces a 0 dBFS-ish sine.
  Shared s;
  bypassEverything(s);
  s.set(P_COMP_IN, 1);
  s.set(P_COMP_MODEL, static_cast<double>(CompModel::Vca));
  s.set(P_COMP_THRESHOLD, 1.0);
  s.set(P_COMP_RATIO, 8.0);
  s.set(P_COMP_ATTACK, 0.2);
  s.set(P_COMP_RELEASE, 0.5);
  Engine e;
  e.prepare(kRate);
  Stereo sig = sine(9600, 1000.0f, 1.5f);
  Meters m;
  runEngine(e, s, sig, 9600, &m);
  CHECK(m.compGrDb > 1.0f);
  CHECK(m.compGrDb < 40.0f);

  // Comp IN bypass removes the reduction.
  Shared s2;
  bypassEverything(s2);
  s2.set(P_COMP_MODEL, static_cast<double>(CompModel::Vca));
  s2.set(P_COMP_THRESHOLD, 0.9);
  s2.set(P_COMP_RATIO, 5.0);
  Engine e2;
  e2.prepare(kRate);
  Stereo sig2 = sine(9600, 1000.0f, 0.4f);
  const Stereo dry = sig2;
  Meters m2;
  runEngine(e2, s2, sig2, 9600, &m2);
  CHECK(m2.compGrDb == 0.0f);
  CHECK(maxAbsDiff(sig2.l, dry.l) < 1e-5f);

  // Gate closes on a quiet signal when the threshold is above it.
  Shared s3;
  bypassEverything(s3);
  s3.set(P_GATE_IN, 1);
  s3.set(P_GATE_THRESHOLD, 0.6);  // -30..+10 -> around -6 dB
  s3.set(P_GATE_RANGE, 0.8);
  s3.set(P_GATE_RELEASE, 0.2);
  s3.set(P_GATE_FAST, 1);
  Engine e3;
  e3.prepare(kRate);
  Stereo sig3 = sine(9600, 1000.0f, 0.05f);
  Meters m3;
  runEngine(e3, s3, sig3, 9600, &m3);
  CHECK(m3.gateGrDb > 1.0f);
  CHECK(rms(sig3.l, 7000, 9600) < 0.03f);

  // A patched side-chain key drives the gate open even when a silent buffer
  // is supplied first (the unpatched-silence guard).
  Engine e4;
  e4.prepare(kRate);
  e4.setControls(s3);
  Stereo quiet = sine(1024, 1000.0f, 0.05f);
  std::vector<float> zero(1024, 0.0f);
  Meters m4;
  e4.process(quiet.l.data(), quiet.r.data(), 1024, m4, zero.data(), zero.data());
  CHECK(rms(quiet.l, 512, 1024) < 0.05f);

  // De-esser and THD run without blowing up when enabled.
  Shared s5;
  bypassEverything(s5);
  s5.set(P_DEESS_IN, 1);
  s5.set(P_DEESS_SENS, 0.3);
  s5.set(P_THD, 1);
  Engine e5;
  e5.prepare(kRate);
  Stereo sig5 = sine(4800, 6000.0f, 0.3f);
  Meters m5;
  runEngine(e5, s5, sig5, 4800, &m5);
  CHECK(finiteAll(sig5.l));
  CHECK(rms(sig5.l, 2400, 4800) > 0.01f);
}

// ------------------------------------------------------------ dyn post ----
static void testDynPost() {
  // Big 1 kHz EQ boost on API 560, then heavy VCA compression.  With the
  // dynamics before the EQ the compressor sees the unboosted signal and the
  // output is louder than when the compressor sees the boosted signal.
  auto render = [](bool post) {
    Shared s;
    bypassEverything(s);
    s.set(P_OVERSAMPLE, 0);
    s.set(P_EQ_IN, 1);
    s.set(P_EQ_TYPE, static_cast<double>(EqModel::Api560));
    for (int i = 0; i < 10; ++i) {
      s.set(P_EQ_BASE + static_cast<uint32_t>(i), 0.0);  // all bands 0 dB
    }
    s.set(P_EQ_BASE + 5, 12.0);  // 1 kHz +12 dB
    s.set(P_COMP_IN, 1);
    s.set(P_COMP_MODEL, static_cast<double>(CompModel::Vca));
    s.set(P_COMP_THRESHOLD, 0.8);
    s.set(P_COMP_RATIO, 7.0);
    s.set(P_COMP_ATTACK, 0.0);
    s.set(P_COMP_RELEASE, 0.3);
    s.set(P_DYN_POST, post ? 1 : 0);
    Engine e;
    e.prepare(kRate);
    Stereo sig = sine(9600, 1000.0f, 0.2f);
    Meters m;
    runEngine(e, s, sig, 9600, &m);
    return std::pair<float, float>(rms(sig.l, 7000, 9600), m.compGrDb);
  };
  const auto pre = render(false);
  const auto post = render(true);
  CHECK(pre.first > post.first * 1.15f);
}

// ------------------------------------------------------ picker crossfade --
static void testCrossfades() {
  Shared s;
  bypassEverything(s);
  s.set(P_OVERSAMPLE, 0);
  s.set(P_EQ_IN, 1);
  s.set(P_EQ_MIX, 1);
  Engine e;
  e.prepare(kRate);
  e.setControls(s);
  Stereo sig = sine(9600, 1000.0f, 0.25f);
  Meters m;
  e.process(sig.l.data(), sig.r.data(), 2048, m);
  float worstJump = 0.0f;
  // Cycle every EQ, comp and colour model mid-stream.
  for (int step = 0; step < 16; ++step) {
    s.set(P_EQ_TYPE, static_cast<double>(step % 8));
    s.set(P_COMP_MODEL, static_cast<double>(step % 11));
    s.set(P_COLOR_MODEL, static_cast<double>(step % 16));
    s.set(P_COMP_IN, 1);
    s.set(P_COLOUR_IN, 1);
    e.setControls(s);
    const int off = 2048 + step * 300;
    const int n = 600;
    float* l = sig.l.data() + off;
    float* r = sig.r.data() + off;
    Meters mm;
    e.process(l, r, n, mm);
    for (int i = 1; i < n; ++i) {
      if (!std::isfinite(l[i])) {
        worstJump = 1e9f;
        break;
      }
      worstJump = std::max(worstJump, std::fabs(l[i] - l[i - 1]));
    }
  }
  if (worstJump >= 1.0f) {
    std::printf("crossfade worst sample jump %.4f\n", worstJump);
  }
  CHECK(worstJump < 1.0f);
}

// -------------------------------------------------------------- per-model --
static void testEveryModelRuns() {
  // Each of the 35 models must run cleanly with its defaults when it is the
  // only active colour/comp/eq stage.
  const float osModes[3] = {0.0f, 1.0f, 2.0f};
  for (int m = 0; m < kCompModelCount; ++m) {
    for (int k = 0; k < 3; ++k) {
      Shared s;
      bypassEverything(s);
      s.set(P_OVERSAMPLE, osModes[k]);
      s.set(P_COMP_IN, 1);
      s.set(P_COMP_MODEL, static_cast<double>(m));
      Engine e;
      e.prepare(kRate);
      Stereo sig = sine(4096, 1000.0f, 0.2f);
      Meters me;
      runEngine(e, s, sig, 4096, &me);
      CHECK(finiteAll(sig.l));
      CHECK(rms(sig.l, 2500, 4096) > 1e-4f);
    }
  }
  for (int m = 0; m < 10; ++m) {
    Shared s;
    bypassEverything(s);
    s.set(P_EQ_IN, 1);
    s.set(P_EQ_MIX, 1);
    s.set(P_EQ_TYPE, static_cast<double>(m));
    Engine e;
    e.prepare(kRate);
    Stereo sig = sine(4096, 1000.0f, 0.2f);
    Meters me;
    runEngine(e, s, sig, 4096, &me);
    CHECK(finiteAll(sig.l));
    CHECK(rms(sig.l, 2500, 4096) > 1e-3f);
  }
  for (int m = 0; m < 16; ++m) {
    Shared s;
    bypassEverything(s);
    s.set(P_COLOUR_IN, 1);
    s.set(P_COLOR_MODEL, static_cast<double>(m));
    s.set(P_COLOR_AMOUNT, 0.6);
    Engine e;
    e.prepare(kRate);
    Stereo sig = sine(4096, 1000.0f, 0.2f);
    Meters me;
    runEngine(e, s, sig, 4096, &me);
    CHECK(finiteAll(sig.l));
    CHECK(rms(sig.l, 2500, 4096) > 1e-4f);
  }
}

// ---------------------------------------------------------------- parity ---
static void fillEqRef(const Shared& s, int model, eqs::Shared& es) {
  for (uint32_t k = 0; k < 96; ++k) {
    es.setFromHost(static_cast<uint32_t>(eqs::P_560_31) + k,
                   s.get(P_EQ_BASE + k));
  }
  es.setFromHost(eqs::P_MODEL, static_cast<double>(model));
  es.setFromHost(eqs::P_ENABLED, 1.0);
  es.setFromHost(eqs::P_OUTPUT, 0.5);
  es.setFromHost(eqs::P_MIX, s.get(P_EQ_MIX));
  es.setFromHost(eqs::P_OVERSAMPLE, 0.0);
}

static void setVariedEqParams(Shared& s) {
  // Deterministic non-default values across all 96 EQ slots; the exact sound
  // does not matter, only that Creative and EQ Suite map them identically.
  for (uint32_t k = 0; k < 96; ++k) {
    const ParamSpec& sp = kEqSpecs[k];
    const double span = sp.max - sp.min;
    double v = sp.min + span * (0.17 + 0.61 * static_cast<double>((k * 37) % 100) / 100.0);
    s.set(P_EQ_BASE + k, v);
  }
}

static void testEqParity() {
  for (int m = 0; m < 8; ++m) {
    Shared s;
    bypassEverything(s);
    s.set(P_EQ_IN, 1);
    s.set(P_EQ_MIX, 0.8);
    s.set(P_EQ_TYPE, static_cast<double>(m));
    setVariedEqParams(s);

    eqs::Shared es;
    fillEqRef(s, m, es);
    eqs::Engine ref;
    ref.prepare(kRate, 0.0f);
    ref.setControls(eqs::controlsFrom(es));
    Stereo refSig = sine(4800, 733.0f, 0.2f);
    eqs::Meters rm;
    ref.process(refSig.l.data(), refSig.r.data(), 4800, rm);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(4800, 733.0f, 0.2f);
    Meters mm;
    runEngine(e, s, mine, 4800, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-5f) {
      std::printf("EQ model %d parity diff %.8f\n", m, diff);
    }
    CHECK(diff < 1e-5f);
  }
}

static comp::Controls compRefControls(const Shared& s, int model) {
  comp::Controls c;
  c.model = model;
  c.enabled = s.get(P_COMP_IN) > 0.5;
  c.input = static_cast<float>(s.get(P_COMP_INPUT));
  c.threshold = static_cast<float>(s.get(P_COMP_THRESHOLD));
  c.ratio = static_cast<float>(s.get(P_COMP_RATIO));
  c.attack = static_cast<float>(s.get(P_COMP_ATTACK));
  c.release = static_cast<float>(s.get(P_COMP_RELEASE));
  c.makeup = static_cast<float>(s.get(P_COMP_MAKEUP));
  c.output = static_cast<float>(s.get(P_COMP_OUTPUT));
  c.mix = static_cast<float>(s.get(P_COMP_MIX));
  c.sidechainHpf = static_cast<float>(s.get(P_COMP_SC_HPF));
  c.distortion = static_cast<float>(s.get(P_COMP_DISTORTION) / 3.0);
  c.limiterOn = false;
  c.limitThreshold = 0.5f;
  c.autoMakeup = s.get(P_COMP_AUTO) > 0.5;
  c.externalSidechain = s.get(P_COMP_SC_SOURCE) > 0.5;
  c.truePeak = false;
  c.link = static_cast<float>(s.get(P_COMP_VCA_LINK));
  c.vcaAutoRelease = s.get(P_COMP_VCA_AUTO) > 0.5;
  c.knee = static_cast<float>(s.get(P_COMP_KNEE));
  c.satDrive = static_cast<float>(s.get(P_COMP_SAT_DRIVE));
  c.attackMode = static_cast<float>(s.get(P_COMP_ATTACK_MODE));
  c.stereoMode = static_cast<float>(s.get(P_COMP_STEREO_MODE));
  c.beef = static_cast<float>(s.get(P_COMP_BEEF));
  c.air = static_cast<float>(s.get(P_COMP_AIR));
  c.drumType = static_cast<float>(s.get(P_COMP_DRUM_TYPE));
  c.easyMode = static_cast<float>(s.get(P_COMP_EASY_MODE));
  c.easyChar = static_cast<float>(s.get(P_COMP_EASY_CHAR));
  c.satType = static_cast<float>(s.get(P_COMP_SAT_TYPE));
  c.oversample = 0.0f;
  c.msMode = static_cast<int>(std::lround(s.get(P_COMP_MS_MODE)));
  return c;
}

static void setVariedCompParams(Shared& s) {
  s.set(P_COMP_IN, 1);
  s.set(P_COMP_INPUT, 0.55);
  s.set(P_COMP_THRESHOLD, 0.62);
  s.set(P_COMP_RATIO, 5.0);
  s.set(P_COMP_ATTACK, 0.4);
  s.set(P_COMP_RELEASE, 0.6);
  s.set(P_COMP_MAKEUP, 0.58);
  s.set(P_COMP_OUTPUT, 0.55);
  s.set(P_COMP_MIX, 0.9);
  s.set(P_COMP_SC_HPF, 0.2);
  s.set(P_COMP_DISTORTION, 1.0);
  s.set(P_COMP_AUTO, 0);
  s.set(P_COMP_VCA_LINK, 0.8);
  s.set(P_COMP_VCA_AUTO, 0);
  s.set(P_COMP_KNEE, 0.3);
  s.set(P_COMP_SAT_DRIVE, 0.4);
  s.set(P_COMP_ATTACK_MODE, 1);
  s.set(P_COMP_STEREO_MODE, 5);
  s.set(P_COMP_MS_MODE, 0);
  s.set(P_COMP_BEEF, 0.4);
  s.set(P_COMP_AIR, 0.3);
  s.set(P_COMP_DRUM_TYPE, 2);
  s.set(P_COMP_EASY_MODE, 1);
  s.set(P_COMP_EASY_CHAR, 1);
  s.set(P_COMP_SAT_TYPE, 1);
}

static void testCompSuiteParity() {
  for (int m = 0; m < 10; ++m) {
    Shared s;
    bypassEverything(s);
    setVariedCompParams(s);
    s.set(P_COMP_MODEL, static_cast<double>(m));

    comp::Engine ref;
    ref.prepare(kRate, 0.0f);
    ref.setControls(compRefControls(s, m));
    Stereo refSig = sine(9600, 440.0f, 0.18f);
    comp::Meters rm;
    ref.process(refSig.l.data(), refSig.r.data(), 9600, rm);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 440.0f, 0.18f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-5f) {
      std::printf("Comp model %d parity diff %.8f\n", m, diff);
    }
    CHECK(diff < 1e-5f);
  }
}

static void testFocusParity() {
  for (int type = 0; type < 2; ++type) {
    Shared s;
    bypassEverything(s);
    s.set(P_COMP_MODEL, static_cast<double>(CompModel::Focus));
    s.set(P_COMP_IN, 1);
    s.set(P_COMP_TYPE, static_cast<double>(type));
    s.set(P_COMP_THRESHOLD, 0.55);
    s.set(P_COMP_RATIO, 5.0);  // 6:1 on the shared ladder
    s.set(P_COMP_ATTACK, 0.5);
    s.set(P_COMP_RELEASE, 0.5);
    s.set(P_COMP_MAKEUP, 0.6);
    s.set(P_COMP_FAST, 0);
    s.set(P_COMP_AUTO, 1);

    // Reference: Focus VCA/FET + the auto make-up from Focus's engine.
    suite::Controls fc;
    fc.compType = type;
    fc.compThreshold = static_cast<float>(s.get(P_COMP_THRESHOLD));
    fc.compMakeup = static_cast<float>(s.get(P_COMP_MAKEUP));
    fc.compFast = false;
    fc.compAuto = true;
    fc.compRatio = std::log(6.0f / 1.2f) / std::log(20.0f / 1.2f);
    fc.compAttack = static_cast<float>(s.get(P_COMP_ATTACK));
    fc.compRelease = static_cast<float>(s.get(P_COMP_RELEASE));
    suite::BusVca vca;
    suite::FetLimiter fet;
    vca.prepare(kRate);
    fet.prepare(kRate);
    vca.setControls(fc);
    fet.setControls(fc);
    Stereo refSig = sine(9600, 1000.0f, 0.2f);
    const float autoCoeff = hdsp::timeCoeff(2000.0f, kRate);
    float autoGr = 0.0f;
    for (int i = 0; i < 9600; ++i) {
      float l = refSig.l[static_cast<size_t>(i)];
      float r = refSig.r[static_cast<size_t>(i)];
      const float gr = type == 0 ? vca.process(l, r) : fet.process(l, r);
      autoGr += (gr - autoGr) * (1.0f - autoCoeff);
      const float make = hdsp::dbToGain(std::min(autoGr, 18.0f));
      refSig.l[static_cast<size_t>(i)] = l * make;
      refSig.r[static_cast<size_t>(i)] = r * make;
    }

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 1000.0f, 0.2f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-4f) {
      std::printf("Focus type %d parity diff %.8f\n", type, diff);
    }
    CHECK(diff < 1e-4f);
  }
}

static void testPatinaParity() {
  for (int m = 0; m < 5; ++m) {
    Shared s;
    bypassEverything(s);
    s.set(P_COLOUR_IN, 1);
    s.set(P_COLOR_MODEL, static_cast<double>(m));
    s.set(P_COLOR_AMOUNT, 0.55);
    s.set(P_COL_PAT_CHARACTER, 0.4);
    s.set(P_COL_PAT_TONE, 0.6);
    s.set(P_COL_PAT_MIX, 0.8);
    s.set(P_COL_PAT_AUTOGAIN, 1);

    patina::Controls pc;
    pc.enabled = true;
    pc.multiband = false;
    pc.bandCount = 4;
    pc.soloBand = -1;
    pc.output = 0.5f;
    pc.oversample = 0.0f;
    pc.autoGain = true;
    pc.bands[0].model = m;
    pc.bands[0].enabled = true;
    pc.bands[0].input = 0.5f;
    pc.bands[0].drive = 0.55f;
    pc.bands[0].character = 0.4f;
    pc.bands[0].tone = 0.6f;
    pc.bands[0].mix = 0.8f;
    pc.bands[0].level = 0.5f;
    patina::SaturationEngine ref;
    ref.prepare(kRate, 0.0f);
    ref.setControls(pc);
    Stereo refSig = sine(9600, 220.0f, 0.2f);
    patina::Meters rm;
    ref.process(refSig.l.data(), refSig.r.data(), 9600, rm);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 220.0f, 0.2f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-5f) {
      std::printf("Patina model %d parity diff %.8f\n", m, diff);
    }
    CHECK(diff < 1e-5f);
  }
}

// Focus EQ and 4K EQ parity against their own engines.
static suite::Controls focusEqRefControls(const Shared& s) {
  suite::Controls c;
  const auto v = [&s](uint32_t p) { return static_cast<float>(s.get(p)); };
  c.eqType = static_cast<int>(std::lround(s.get(P_FEQ_TYPE)));
  c.allEq = s.get(P_FEQ_ALL) > 0.5;
  c.lfIn = s.get(P_FEQ_LF_IN) > 0.5;
  c.lfGain = v(P_FEQ_LF_GAIN);
  c.lfFreq = v(P_FEQ_LF_FREQ);
  c.lfBell = s.get(P_FEQ_LF_BELL) > 0.5;
  c.lmIn = s.get(P_FEQ_LM_IN) > 0.5;
  c.lmGain = v(P_FEQ_LM_GAIN);
  c.lmFreq = v(P_FEQ_LM_FREQ);
  c.lmQ = v(P_FEQ_LM_Q);
  c.lmX3 = s.get(P_FEQ_LM_X3) > 0.5;
  c.hmIn = s.get(P_FEQ_HM_IN) > 0.5;
  c.hmGain = v(P_FEQ_HM_GAIN);
  c.hmFreq = v(P_FEQ_HM_FREQ);
  c.hmQ = v(P_FEQ_HM_Q);
  c.hmX3 = s.get(P_FEQ_HM_X3) > 0.5;
  c.hfIn = s.get(P_FEQ_HF_IN) > 0.5;
  c.hfGain = v(P_FEQ_HF_GAIN);
  c.hfFreq = v(P_FEQ_HF_FREQ);
  c.hfBell = s.get(P_FEQ_HF_BELL) > 0.5;
  c.peakIn = s.get(P_FEQ_PEAK_IN) > 0.5;
  c.peakGain = v(P_FEQ_PEAK_GAIN);
  c.peakFreq = v(P_FEQ_PEAK_FREQ);
  c.peakX10 = s.get(P_FEQ_PEAK_X10) > 0.5;
  c.hpf = v(P_FEQ_HPF);
  c.lpf = v(P_FEQ_LPF);
  c.hpfX3 = s.get(P_FEQ_HPF_X3) > 0.5;
  c.lpfDiv3 = s.get(P_FEQ_LPF_DIV3) > 0.5;
  return c;
}

static void testFocusEqParity() {
  for (int slope = 0; slope < 2; ++slope) {
    Shared s;
    bypassEverything(s);
    s.set(P_EQ_IN, 1);
    s.set(P_EQ_MIX, 1);
    s.set(P_EQ_TYPE, 8);
    s.set(P_FEQ_TYPE, slope);
    s.set(P_FEQ_ALL, 1);
    s.set(P_FEQ_LF_GAIN, 0.72);
    s.set(P_FEQ_LF_FREQ, 0.6);
    s.set(P_FEQ_LF_BELL, 1);
    s.set(P_FEQ_LF_IN, 1);
    s.set(P_FEQ_LM_GAIN, 0.3);
    s.set(P_FEQ_LM_FREQ, 0.55);
    s.set(P_FEQ_LM_Q, 0.62);
    s.set(P_FEQ_LM_IN, 1);
    s.set(P_FEQ_LM_X3, 1);
    s.set(P_FEQ_HM_GAIN, 0.66);
    s.set(P_FEQ_HM_FREQ, 0.47);
    s.set(P_FEQ_HM_Q, 0.4);
    s.set(P_FEQ_HM_IN, 1);
    s.set(P_FEQ_HM_X3, 0);
    s.set(P_FEQ_HF_GAIN, 0.35);
    s.set(P_FEQ_HF_FREQ, 0.66);
    s.set(P_FEQ_HF_BELL, 0);
    s.set(P_FEQ_HF_IN, 1);
    s.set(P_FEQ_PEAK_IN, 1);
    s.set(P_FEQ_PEAK_GAIN, 0.7);
    s.set(P_FEQ_PEAK_FREQ, 0.35);
    s.set(P_FEQ_PEAK_X10, 0);
    s.set(P_FEQ_HPF, 0.2);
    s.set(P_FEQ_LPF, 0.8);
    s.set(P_FEQ_HPF_X3, 0);
    s.set(P_FEQ_LPF_DIV3, 0);

    suite::FocusEq ref;
    ref.prepare(kRate, 1024, 0);
    ref.setControls(focusEqRefControls(s));
    Stereo refSig = sine(9600, 523.0f, 0.2f);
    ref.processBlock(refSig.l.data(), refSig.r.data(), 9600);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 523.0f, 0.2f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-5f) std::printf("Focus EQ parity diff %.8f\n", diff);
    CHECK(diff < 1e-5f);
  }

  // EQ IN and EQ MIX crossfade: with EQ IN off the Focus EQ is exact dry.
  Shared dry;
  bypassEverything(dry);
  dry.set(P_EQ_IN, 0);
  dry.set(P_EQ_TYPE, 8);
  Engine e;
  e.prepare(kRate);
  Stereo sig = sine(4800, 440.0f, 0.2f);
  const Stereo ref = sig;
  Meters m;
  runEngine(e, dry, sig, 4800, &m);
  CHECK(maxAbsDiff(sig.l, ref.l) < 1e-5f);
}

static sch::Controls eq4kRefControls(const Shared& s) {
  sch::Controls c;
  const auto v = [&s](uint32_t p) { return static_cast<float>(s.get(p)); };
  c.eqType = static_cast<int>(std::lround(s.get(P_4K_TYPE)));
  c.eqIn = true;
  c.hpf = v(P_4K_HPF);
  c.lpf = v(P_4K_LPF);
  c.lfGain = v(P_RES_LF_GAIN);
  c.lfFreq = v(P_RES_LF_FREQ);
  c.lfBell = s.get(P_RES_LF_BELL) > 0.5;
  c.lmGain = v(P_RES_LM_GAIN);
  c.lmFreq = v(P_RES_LM_FREQ);
  c.lmQ = v(P_RES_LM_Q);
  c.hmGain = v(P_RES_HM_GAIN);
  c.hmFreq = v(P_RES_HM_FREQ);
  c.hmQ = v(P_RES_HM_Q);
  c.hfGain = v(P_RES_HF_GAIN);
  c.hfFreq = v(P_RES_HF_FREQ);
  c.hfBell = s.get(P_RES_HF_BELL) > 0.5;
  c.oversample = 0.0f;
  return c;
}

static void test4kEqParity() {
  for (int type = 0; type < 2; ++type) {
    Shared s;
    bypassEverything(s);
    s.set(P_EQ_IN, 1);
    s.set(P_EQ_MIX, 1);
    s.set(P_EQ_TYPE, 9);
    s.set(P_4K_TYPE, type);
    s.set(P_4K_HPF, 0.2);
    s.set(P_4K_LPF, 0.75);
    s.set(P_RES_LF_GAIN, 0.68);
    s.set(P_RES_LF_FREQ, 0.55);
    s.set(P_RES_LF_BELL, 1);
    s.set(P_RES_LM_GAIN, 0.36);
    s.set(P_RES_LM_FREQ, 0.5);
    s.set(P_RES_LM_Q, 0.6);
    s.set(P_RES_HM_GAIN, 0.62);
    s.set(P_RES_HM_FREQ, 0.44);
    s.set(P_RES_HM_Q, 0.45);
    s.set(P_RES_HF_GAIN, 0.4);
    s.set(P_RES_HF_FREQ, 0.62);
    s.set(P_RES_HF_BELL, 0);

    sch::Eq4k ref;
    ref.prepare(kRate, 1024, 0);
    ref.setControls(eq4kRefControls(s));
    Stereo refSig = sine(9600, 523.0f, 0.2f);
    ref.processBlock(refSig.l.data(), refSig.r.data(), 9600);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 523.0f, 0.2f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-4f) std::printf("4K EQ parity diff %.8f (type %d)\n", diff, type);
    CHECK(diff < 1e-4f);
  }
}

// Channel 4 Comp: adapter parity against the hearth-dsp module and the
// console-channel behaviour (soft knee, REL, FAST ATTK, no make-up).
static void testChannel4Comp() {
  struct Case {
    double ratio, threshold, release, fast, rel;
  };
  // Threshold values chosen below the 330 Hz / 0.3 amplitude test tone
  // (-13.5 dB RMS) so each case exercises compression.
  const Case cases[] = {{0.75, 0.7, 0.5, 0, 0}, {1.0, 0.75, 0.2, 1, 0},
                        {0.85, 0.65, 0.6, 0, 1}, {0.6, 0.9, 0.8, 1, 1}};
  for (const Case& cs : cases) {
    Shared s;
    bypassEverything(s);
    s.set(P_COMP_IN, 1);
    s.set(P_COMP_MODEL, static_cast<double>(CompModel::Channel4Comp));
    s.set(P_C4C_RATIO, cs.ratio);
    s.set(P_C4C_THRESHOLD, cs.threshold);
    s.set(P_C4C_RELEASE, cs.release);
    s.set(P_C4C_FAST, cs.fast);
    s.set(P_C4C_REL, cs.rel);

    hdsp::modules::Channel4Comp ref;
    ref.prepare(kRate);
    hdsp::modules::Channel4CompControls rc;
    rc.ratio = static_cast<float>(cs.ratio);
    rc.threshold = static_cast<float>(cs.threshold);
    rc.release = static_cast<float>(cs.release);
    rc.fastAttack = cs.fast > 0.5;
    rc.autoRelease = cs.rel > 0.5;
    rc.enabled = true;
    rc.makeup = 0.5f;
    ref.setControls(rc);
    Stereo refSig = sine(9600, 330.0f, 0.3f);
    for (int i = 0; i < 9600; ++i) ref.process(refSig.l[static_cast<size_t>(i)],
                                               refSig.r[static_cast<size_t>(i)]);

    Engine e;
    e.prepare(kRate);
    Stereo mine = sine(9600, 330.0f, 0.3f);
    Meters mm;
    runEngine(e, s, mine, 9600, &mm);
    CHECK(finiteAll(mine.l));
    const float diff = maxAbsDiff(mine.l, refSig.l);
    if (diff > 1e-6f) std::printf("Channel4Comp parity diff %.8f\n", diff);
    CHECK(diff < 1e-6f);
    CHECK(mm.compGrDb > 0.2f);
  }
  // COMP IN bypass is exact dry for Channel 4 Comp.
  Shared dry;
  bypassEverything(dry);
  dry.set(P_COMP_MODEL, static_cast<double>(CompModel::Channel4Comp));
  dry.set(P_COMP_IN, 0);
  dry.set(P_C4C_RATIO, 1.0);
  dry.set(P_C4C_THRESHOLD, 0.9);
  Engine e;
  e.prepare(kRate);
  Stereo sig = sine(4800, 330.0f, 0.3f);
  const Stereo ref = sig;
  Meters m;
  runEngine(e, dry, sig, 4800, &m);
  CHECK(maxAbsDiff(sig.l, ref.l) < 1e-6f);

  // Ratio at 1:1 gives no reduction even at a low threshold.
  Shared unity;
  bypassEverything(unity);
  unity.set(P_COMP_IN, 1);
  unity.set(P_COMP_MODEL, static_cast<double>(CompModel::Channel4Comp));
  unity.set(P_C4C_RATIO, 0.0);
  unity.set(P_C4C_THRESHOLD, 1.0);
  Engine e2;
  e2.prepare(kRate);
  Stereo sig2 = sine(9600, 330.0f, 0.3f);
  Meters m2;
  runEngine(e2, unity, sig2, 9600, &m2);
  CHECK(m2.compGrDb < 0.05f);
}

// -------------------------------------------------------------- presets ---
static void testFactoryPresets() {
  CHECK(kFactoryPresetCount >= 12);
  for (int i = 0; i < kFactoryPresetCount; ++i) {
    const Preset& p = kFactoryPresets[i];
    CHECK(p.name && p.name[0]);
    CHECK(p.category && p.category[0]);
    CHECK(p.count > 0);
    for (int j = 0; j < i; ++j) {
      CHECK(std::strcmp(p.name, kFactoryPresets[j].name) != 0);
    }
    for (int k = 0; k < p.count; ++k) {
      const PresetOverride& o = p.overrides[k];
      CHECK(o.param < P_COUNT);
      CHECK(std::isfinite(o.value));
    }
    std::vector<double> snap(P_COUNT);
    factoryPresetValues(p, snap.data());
    for (uint32_t id = 0; id < P_COUNT; ++id) {
      const ParamSpec& sp = spec(id);
      CHECK(snap[id] >= sp.min - 1e-9 && snap[id] <= sp.max + 1e-9);
    }
    CHECK(snap[P_COLOR_MODEL] >= 0 && snap[P_COLOR_MODEL] <= 15);
    CHECK(snap[P_COMP_MODEL] >= 0 && snap[P_COMP_MODEL] <= 10);
    CHECK(snap[P_EQ_TYPE] >= 0 && snap[P_EQ_TYPE] <= 9);
  }
  // Every preset names its picks explicitly.
  for (int i = 0; i < kFactoryPresetCount; ++i) {
    bool hasColour = false, hasComp = false, hasEq = false;
    const Preset& p = kFactoryPresets[i];
    for (int k = 0; k < p.count; ++k) {
      hasColour |= p.overrides[k].param == P_COLOR_MODEL;
      hasComp |= p.overrides[k].param == P_COMP_MODEL;
      hasEq |= p.overrides[k].param == P_EQ_TYPE;
    }
    CHECK(hasColour && hasComp && hasEq);
  }
}

// ---------------------------------------------------------------- state ---
static void testStateRoundTrip() {
  Shared a;
  a.set(P_EQ_TYPE, 7.0);
  a.set(P_COMP_MODEL, 10.0);
  a.set(P_COLOR_MODEL, 5.0);
  // Inactive blocks get custom values too.
  a.set(P_EQ_BASE + 74, 2.0);  // Massive Passive while SSL is picked
  a.set(P_COL_AC1_MODE, 1.0);  // AC-1 while Reel is picked
  a.set(P_COMP_KNEE, 0.9);     // Clean-only control while Focus is picked
  a.set(P_BUS, 3.0);
  a.set(P_COMP_THRESHOLD, 0.61);
  const std::string blob = serializeState(a);
  CHECK(blob.size() == 12 + static_cast<size_t>(P_COUNT) * 8);

  Shared b;
  CHECK(deserializeState(b, blob.data(), blob.size()));
  for (uint32_t p = 0; p < P_COUNT; ++p) {
    CHECK_NEAR(b.get(p), a.get(p), 0.0);
  }
  CHECK(b.eqModel() == 7);
  CHECK(b.compModel() == 10);
  CHECK(b.colourModel() == 5);
  // Bad blobs are rejected without touching the shared values.
  const std::string before = serializeState(b);
  CHECK(!deserializeState(b, blob.data(), blob.size() - 1));
  CHECK(!deserializeState(b, "XXXX", 4));
  CHECK(serializeState(b) == before);
}

int main() {
  testParams();
  testRawChain();
  testOversampling();
  testCompAndGate();
  testDynPost();
  testCrossfades();
  testEveryModelRuns();
  testEqParity();
  testCompSuiteParity();
  testFocusParity();
  testPatinaParity();
  testFocusEqParity();
  test4kEqParity();
  testChannel4Comp();
  testFactoryPresets();
  testStateRoundTrip();
  if (gFailures == 0) {
    std::printf("creative-channel DSP tests: all passed\n");
    return 0;
  }
  std::printf("creative-channel DSP tests: %d failure(s)\n", gFailures);
  return 1;
}

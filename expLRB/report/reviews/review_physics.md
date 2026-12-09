# Independent physics review — `expLRB` INTEREST Wave 15 report and figures

Scope: physics/methodology review only (no code changes). Reviewed documents:
`report/PLAN.md`, `AGENTS.md`, `PROJECT_MEMORY.md`, the English report
`report/interest_wave15/` (`main.tex` + `Chapters/*.tex`), and the figures in
`report/figures/` and `report/interest_wave15/Plots/`.

Verifiable data available locally: `output/timing/phase_stack.csv`,
`output/timing/chunk_times.csv`, `output/plots/analysis/lrb_dosimetric_audit.csv`
(header only, no rows), plus a handful of **20-event test** `output/root/*.root`
files. The full merged production trees (4/20 × 10⁶ events) are **not present
locally**, so a few quoted numbers (proton ×1.18, α ×1.09, ⟨ICSD⟩ 1011–1039, the
per-preset Z≥3 Edep) were checked only against the report's own tables and the
plotting code, not against the raw trees. This limitation is stated where it
matters.

---

## Summary

The physics model (²⁰Ne at 50 MeV/u, EM_Opt4 outside / DNA_Opt6 inside cells,
region-dependent cuts, species/genealogy-resolved scoring) is described
accurately and the qualitative conclusions are, for the most part, defensible:
the electromagnetic transport of the primary ion in the fine-cut cellular
region dominates the computation, and the light-particle channels (p, α) and
ICSD respond weakly to the hadronic list, whereas the rare Z≥3 channel is
statistics-limited and cannot rank the eight lists.

However, several claims are **overstated or inconsistent with the figures and
data**, and there are **methodological defects in the timing study** that
undermine specific quantitative statements in §Computation time:

1. **Figure↔text mismatch (stacked phase histogram).** The text and caption say
   "for each hadronic list there are two bars (Had and EM)", but the shipped
   figure (`PhaseStack_monolayer.pdf`, built from `phase_stack.csv`) has **one
   bar per list plus a single EM-only column** — exactly as `PLAN.md` specifies
   ("8 адронных листов + один столбец EM-only"). The prose is wrong.
2. **Wrong environment variable name.** The report states the timer is enabled by
   `EXP_LRB_TIMING`; the code uses **`EXP_TIMING`** (`include/Timing.hh:35`).
3. **Per-1e6 normalization of one-time phases is an artifact.** The
   `physics_init` and `geometry+packing` segments in the stacked histogram are
   one-time *per-process* costs measured on a **1000-event** run
   (`phase_stack.csv`, `events=1000`), then multiplied by 10³ to "per 10⁶
   primaries". They therefore depend on the assumed chunk size and are *not*
   comparable to the per-event `calc` segment. In production (50 000-event
   chunks) the same init cost per 10⁶ primaries is ~20× smaller (~0.01 vs the
   quoted ~0.5 core·h).
4. **The "dose almost insensitive to the list" claim is only true where the
   electromagnetic (identical) physics dominates.** In the one scenario where
   the dose is ~100% hadronic (filtered monolayer cells) the spread is **×1.09**
   — the *largest* in the table — yet it is headlined as "essentially
   unchanged"/"almost insensitive".
5. **`n_had` is mislabeled as "hadronic interactions".** The counter increments
   once per **track created by a hadronic process** (`src/TrackingAction.cc:50-54`,
   `include/RunAction.hh:31-33`), i.e. it counts secondary tracks (including
   hadronic δ-rays), not interaction vertices. "0.48 interactions per event"
   can overstate the interaction rate by the cascade multiplicity.
6. **The suspension no-filter timing panel is quantitatively unreliable and
   contradicts its own text.** `plot_timing.C:41` hard-codes
   `kEventsPerChunk = 50000`, but the heavy suspension no-filter scenarios
   (`ftf_bic`, `shielding`, `ftfp_bert_hp`, `qbbc`, part of `qgsp_bert_hp`)
   were re-run with **10 000-event chunks** (`PROJECT_MEMORY.md` §12.5). The
   figure therefore shows a spurious ×4.7 spread (284–1327 core·h/10⁶), while
   the text claims the lists "differ only weakly". The re-chunked presets are
   systematically *under*-estimated, so the true ordering is likely inverted.
7. **Missing systematic caveats.** The report does not disclose (a) that the
   DNA heavy-ion transport was build-dependent and only physically correct on
   the *ref09* build used for production (`PROJECT_MEMORY.md` §9), (b) the
   deuteron/triton DNA gap that silently zeroes their direct ionisations
   (`PROJECT_MEMORY.md` §2, English report Outlook item ii), or (c) that the
   per-family neutron dose is identically zero by construction (neutral
   particle gives no EM edep) — a caveat the Russian report does state.

None of these overturn the central qualitative messages, but items 1–6 require
correction before the numbers are quoted externally.

---

## Figure-by-figure assessment

### `DoseShare.pdf` — "Dose share by particle family | Monolayer, no filter, cells, hadronic"
Rendered values: Primary EM (²⁰Ne) 98.49 %, Hadronic Total 1.51 %, α 0.25 %,
p 0.03 %, ³He 0.06 %, d 0.02 %, t 0.02 %, Heavy (Z≥3) 1.12 %, n 0.00 %,
Other & γ 0.00 %. Species sum (1.50 %) ≈ Hadronic Total (1.51 %) — internally
consistent, and the Z≥3 fraction (~1.1 %) matches `tab:spread`
(148…157 / 13782…13859).

- Correct and physically sensible: in the *no-filter* case the primary EM
  channel dominates because the ion is not stripped before the sample.
- **Presentation:** the y-axis is linear, so every hadronic family except Heavy
  is invisible (0.00–0.25 %). A log scale or inset is needed to read the
  decomposition. The "n" and "Other" 0.00 % bars are drawn but carry no
  information.
- **Text mismatch:** the accompanying prose (`Campaign_and_results.tex:28-34`)
  describes the *filtered* case ("primary stopped, target reached mainly by α
  and protons") while the figure is the *no-filter* case. The filtered dose
  decomposition is never shown as a figure, although it is the headline
  scenario (48.3–52.7 MeV/10⁶). At minimum this should be labelled or a second
  panel added.
- The per-family neutron dose is identically zero (neutral → no EM edep); the
  English report does not explain this (the Russian `report.tex:949-952` does).

### `ICSD_Breakdown.pdf` — "ICSD in Target Volume | Monolayer, filter, cells"
x = cluster size ν (0…10 000), y = "Normalized frequency per hit target" (log).
Curves: Total (EM+Hadronic, black), Hadronic fragments (red), Primary ²⁰Ne EM
(blue dashed).

- Physically correct: in the filtered case the black Total is completely hidden
  behind the red hadronic curve (primary stopped), and the blue primary-EM
  component is a small low-ν bump. This is a good qualitative demonstration of
  *which* component builds the ICSD.
- **Caption/claim mismatch:** the report uses this figure to support "ICSD is
  nearly invariant with respect to the hadronic list
  (`Campaign_and_results.tex:74-76`)". This figure is **one list** (a
  composition breakdown), not a list comparison. The "invariance" claim is only
  supported by the `Grid_Configs` ICSD panel, and there only in *shape*
  (see below).
- **Normalization ambiguity:** the ICSD mean (⟨ICSD⟩ = 1011–1039) is quoted "in
  the nucleus" but the denominator (per hit nucleus vs per event vs per primary)
  is not stated; the figure is explicitly per *hit target*. State the
  denominator.
- `PROJECT_MEMORY.md` §6 note 6 warns that `ICSD_Target_*` is clipped at 10 000
  (truncating the no-filter primary peak) while `BioData` `Ions_*` are not.
  The report does not mention this truncation.

### `HadronVertexZ.pdf` — "Hadronic vertices vs z | Monolayer, filter, cells"
x = z (0…30 mm), y = vertices per 10⁶ primaries (log). Peaks at z ≈ 6 mm
(narrow, ~10³), z ≈ 12–14 mm (block, ~10⁴) and z ≈ 23–25 mm (~6×10³), with a
low background between.

- **Geometry cross-check passes:** mapping the tract (Ta 4 µm / Fe 3 µm /
  Al 5 µm + 6 mm air + Al 5 µm + 6 mm air + Al 5 µm + Al 1.815 mm + 10 mm air +
  PE 1.2 mm) places the second Al electrode at ~6 mm, the third electrode + Al
  filter at ~12–14 mm, and the polyethylene tube wall at ~24–25 mm. The three
  observed peaks align with these layers, so the figure correctly identifies
  where secondary fragments are produced.
- **Overstatement:** the prose lists peaks "at the beam-line layers (Ta/Fe/Al
  electrodes, the extra filter and the tube wall)". The Ta/Fe/first electrode
  (all within ~0.05 mm at z≈0) are **not resolved** as a peak; only the
  ~6 mm, ~12–14 mm and ~24–25 mm structures are visible.
- **Consistency item:** the integral of this histogram should equal `n_had`
  per event × 10⁶ (both are filled at the same `creator->GetProcessType()==
  fHadronic` test, `TrackingAction.cc:50-54`). With the reported
  `n_had = 0.48/event`, the integral should be ~4.8×10⁵/10⁶ primaries; the
  visible peak heights (~10⁴) summed over plausible bin widths appear lower.
  This should be reconciled (state the bin width, the dataset and the integral).

### `Grid_Configs_monolayer.pdf` and `Grid_Configs_suspension.pdf` — "8 lists × 9 panels"
Axis conventions (from `plot.C:2457-2497`):

| Panel | x | y | normalization |
|---|---|---|---|
| Total E_dep / event | E_dep [MeV] (log) | dN/d(ln E_dep) per primary | per primary |
| Hadronic E_dep / event | E_dep [MeV] (log) | dN/d(ln E_dep) per primary | per primary |
| Fragment E_dep by element | element (Z) | E_dep [MeV per primary] | per primary (log-y with a ~10⁻⁷ floor) |
| ICSD in target | ν (log) | "frequency per hit target" | **normalized to unit integral** |
| Entrance: all secondary hadrons | E_kin [MeV] (log) | dN/d(ln E) per primary | per primary |
| Heavy (Z≥3) E_kin/A | E_kin/A [MeV/u] (log) | dN/d(ln E/A) per primary | per primary |
| Fragment entrances by species | species | entrances per primary | per primary |
| Hadronic vertex z | z [mm] (log) | vertices per primary | per primary |
| Dose by particle family | family | dose [Gy per 10⁶ prim] | per 10⁶ primaries |

- **Base identification is correct:** in the *monolayer* grid the "Dose by
  particle family" panel has EM (primary) low and Had high → filtered case,
  matching the caption "monolayer, Al filter". In the *suspension* grid EM
  dominates → no-filter, matching "suspension, no filter". Good.
- **Overlap is convincing:** across all nine panels the eight curves lie
  almost on top of one another; the clearest structure is the Z≥3 entrance
  panel where a few curves separate at the extremes. Qualitatively this
  supports the "weak list dependence" message **for the abundant channels**.
- **Caveats the caption should carry:**
  - The ICSD panel is normalized to unit integral, so it compares **shape
    only** — it cannot support any statement about absolute ICSD yield.
  - The log-y panels have a hard floor (values clamped to ~10⁻⁷/10⁻⁶, per
    `PROJECT_MEMORY.md` §12.4); a curve "falling to the floor" means
    "below sensitivity", not zero. The caption does not say this.
  - These are the **4×10⁶-event axis-campaign** trees (`Campaign_and_results.tex:8-9`),
    while the production baseline trees are 20×10⁶ (`PROJECT_MEMORY.md` §11).
    Which dataset underlies the *single-scenario* figures (DoseShare, ICSD,
    HadronVertexZ) is not stated.

### `PhaseStack_monolayer.pdf` — "Computation time by phase: monolayer, filter, cells"
y = "allocated core·h per 10⁶ primaries", stacked segments = physics
initialization (orange), geometry+packing (green), calculation (blue). Categories:
8 lists + **one** "EM-only" column. Source: `phase_stack.csv`.

Recomputed from the CSV (×10⁶/3600), per list: init / geom / calc / total in
core·h/10⁶:

| list | init | geom | calc | total |
|---|---|---|---|---|
| QGSP_BIC_HP | 0.53 | 0.145 | 8.52 | 9.19 |
| QGSP_BIC | 0.08 | 0.145 | 8.54 | 8.76 |
| QGSP_BERT_HP | 0.50 | 0.145 | 8.40 | 9.05 |
| FTF_BIC | 0.08 | 0.144 | 8.45 | 8.67 |
| Shielding | 0.50 | 0.146 | 8.52 | 9.17 |
| FTFP_BERT_HP | 0.47 | 0.145 | 8.51 | 9.12 |
| QBBC | 0.11 | 0.144 | 9.55 | 9.81 |
| INCLXX_HP | 0.31 | 0.146 | 8.37 | 8.82 |
| EM-only | 0.01 | 0.144 | 8.09 | 8.24 |

- Confirms the qualitative story: init is small and HP-list-dependent; geom is
  list-independent; calc (~8–9.5 core·h) dominates and depends weakly on the
  list; the EM-only total (8.24) is close to the list totals.
- **Text is wrong** about "two bars per list" (see Summary item 1): the figure
  has one EM-only column.
- **`calc` is not quite "almost identical":** QBBC = 9.55 vs the HP cluster
  ~8.4–8.5, i.e. ~+13 %. The measurement is a **single 1000-event run per list**
  (`phase_stack.csv`), with no repetitions and no uncertainty band, so a 13 %
  excursion cannot be classified as physics or noise. INCLXX_HP init (0.31) and
  QBBC init (0.11) also break the "HP ≈ 0.5 / non-HP ≈ 0.08" dichotomy.
- **Metric mislabel / cross-figure inconsistency:** the y-axis says "allocated
  core·h", but these values are *consumed* CPU core·h from `std::clock()`. The
  `Timing_Cells` figures use a different "allocated" quantity
  (`cpus × wall`, `plot_timing.C:132`). For the same filtered monolayer the two
  figures give ~8.8 vs ~10.7 core·h/10⁶. The report mixes the two definitions
  without noting it; the ~20 % gap is the parallel-efficiency/allocation
  overhead.

### `Timing_Cells_monolayer.pdf` and `Timing_Cells_suspension.pdf`
Two panels each (WITH/WITHOUT filter), 8 presets, y = "core·h per 10⁶ prim."
(from `chunk_times.csv`).

Recomputed from the CSV:

| base | range (core·h/10⁶) | note |
|---|---|---|
| monolayer, filter, cells | 10.4–11.3 | 10.7 quoted; ratio to no-filter 7.2 |
| monolayer, no filter, cells | 76.2–77.0 | 76.7 quoted |
| suspension, filter, cells | 4.1–4.8 | |
| suspension, no filter, cells | 284–1327 | **artifact** (mixed chunk sizes) |

- The **monolayer 10.7 vs 76.7** claim is reproduced exactly and is internally
  consistent (same threads=10, same 50 000-event chunks).
- **Suspension no-filter is broken**: chunk counts for the re-chunked presets are
  n=100 (`ftf_bic`, `shielding`, `ftfp_bert_hp`), n=52 (`qbbc`), n=28
  (`qgsp_bert_hp`) vs n=20 for the rest, because those presets were re-run with
  10 000-event chunks (`PROJECT_MEMORY.md` §12.5) while `plot_timing.C`
  assumes 50 000 for all. This produces the spurious 284 (Shielding) … 1327
  (QGSP_BIC) spread. The prose "Within each case the eight hadronic lists differ
  only weakly" (`Computation_time.tex:50-51`) is **contradicted by the figure**
  and by §12.5 (which says those models produce more secondaries and were slower).
- The report's parenthetical "(measurement limited by node/size inhomogeneity)"
  under-describes a systematic normalization error, not mere noise.

---

## Findings (evidence)

**F1 — Stacked histogram bars (text ⇄ figure mismatch).**
`Computation_time.tex:17-18`: "For each hadronic list there are two bars: the
list itself (Had) and a pure-EM baseline…"; caption line 26: "Each hadronic
list is shown with its pure-EM baseline." The actual
`PhaseStack_monolayer.pdf` shows 8 list bars + 1 EM-only bar, matching
`phase_stack.csv` (9 rows, one `EM` mode) and `PLAN.md` ("8 адронных листов +
один столбец EM-only"). Also `Abstract.tex:24-26` implies a per-list EM
baseline. → Text/caption must be fixed; the abstract wording relaxed.

**F2 — Wrong env var.** `Computation_time.tex:4-5`: "enabled by the environment
variable `EXP_LRB_TIMING`". Code: `include/Timing.hh:35`
`std::getenv("EXP_TIMING")`; also `PROJECT_MEMORY.md`/`AGENTS.md` use
`EXP_TIMING`. → Word error.

**F3 — One-time phases inflated by the per-1e6 normalization.**
`phase_stack.csv` was produced with `events=1000`; `physics_init` (~1.9 s HP)
and `geometry+packing` (~0.52 s) are paid once per process. The figure scales
them by 10⁶/1000 = 10³. In production (`EVENTS_PER_JOB=50000`) the same HP init
costs ~1.9 s × 20 = 38 s = **0.011 core·h/10⁶**, i.e. ~47× smaller than the
quoted ~0.5. Geometry similarly ~0.003 vs 0.145. → The init/geometry segments
are chunk-size-dependent and not comparable to `calc`; report them as absolute
per-job costs or fix the chunk size explicitly.

**F4 — "Dose insensitive to the list" rests on EM dominance.**
From `tab:spread`/`tab:base-spread`: dose spread is ×1.00–1.01 in all
EM-dominated bases (no-filter; all `nocells`), and **×1.08–1.09** in the two
filtered-`cells` bases where the dose is ~99.95 % hadronic
(`report.tex:918`). `Abstract.tex:24-27` and `Conclusion.tex:11` state the dose
is "almost insensitive" without this qualifier. → Qualify: insensitive only
where EM (identical across lists) dominates; the hadronic-dominated dose moves
by ~9 %.

**F5 — `n_had` is secondary-track count, not interaction count.**
`src/TrackingAction.cc:50-54` increments `AddHadInteraction()` and fills
`HadronVertexZ` for **every track whose creator process is hadronic**
(`include/RunAction.hh:31-33`). `Computation_time.tex:69-71` calls these
"hadronic interactions". A single ²⁰Ne breakup spawns many secondaries, so the
interaction rate is overstated. → Rename to "hadronic secondary tracks".

**F6 — Suspension no-filter timing artifact (see above).** Evidence:
`chunk_times.csv` chunk counts per preset, `plot_timing.C:41`
(`kEventsPerChunk = 50000.0`), `collect_times.sh:10` comment "per 50000-event
chunk". → Fix the normalization (use per-chunk events) or exclude the
re-chunked presets, and correct the "differ only weakly" sentence.

**F7 — Missing systematic caveats.**
- Geant4 build: the DNA heavy-ion transport is unphysical on ref01
  (deposit exceeds unrestricted stopping) and physical on ref09
  (`PROJECT_MEMORY.md` §9); production ran on ref09. The English report states
  no build, and the Russian `report.tex:341` names **ref-01**, which is the
  buggy build for heavy-ion DNA. This directly affects the primary-ion ICSD.
- Deuteron/triton have no DNA model → their direct ionisations return 0
  (`PROJECT_MEMORY.md` §2); only their δ-rays enter the ICSD. The English report
  mentions the audit only in the Outlook, not as a caveat on current ICSD.
- Neutron family Edep ≡ 0 by construction (not stated in English).

**F8 — Filtered-case Z≥3 source attribution.** The heavy fragments in the
filtered geometry are produced predominantly by **²⁰Ne projectile fragmentation
in the Al filter and the polyethylene wall** (the dominant `HadronVertexZ`
peaks), with only minor Fe/Ta contribution (Ta 4 µm, Fe 3 µm at the very front).
Any narrative implying Fe/Ta spallation dominance (`PROJECT_MEMORY.md` §12
expectation) is not what the geometry supports.

---

## Statistical / robustness concerns

- **Z≥3 significance not derived.** `Campaign_and_results.tex:64-71` and
  `report.tex:926-928` state "8–27 events per list", "30–50 % relative error"
  and "≈1.5σ". Two problems:
  1. The relative error for 27 events is 1/√27 ≈ 19 %, so "30–50 %" is only
     right for the low-count end.
  2. "1.5σ" is asserted, not shown. A naive two-Poisson estimate with n₁≈8,
     n₂≈27 gives σ(ln r)×√(1/8+1/27)=0.40, ln(4.1)=1.41 → ≈3.5σ for that pair;
     even accounting for taking the max/min of **eight** lists (multiplicity),
     1.5σ looks like an under-estimate of the discrepancy, not an over-estimate.
     Either way the number must be computed and the multiplicity handled.
- **×4.1 is a ratio of summed Edep, not of counts.** It mixes the number of
  events with the per-event energy, so it is not a clean "yield ratio". Present
  event counts and mean Edep/event separately with Poisson intervals.
- **No uncertainty on the timing/preset comparisons.** `phase_stack.csv` is one
  1000-event run per list; `chunk_times.csv` aggregates many chunks but the
  per-preset spread and node heterogeneity are not propagated. The ~10–13 %
  inter-list differences in `calc`/init are within plausible run-to-run noise.
- **Multiple-comparison framing.** "8 lists × 8 bases" with several rare
  channels invites cherry-picked extremes (e.g. the ×12.4 suspension-filtered
  Z≥3). The report flags these as orientational, which is correct, but the
  `tab:base-spread` footnote should also state that the min/max ratio over 8
  noisy samples is biased high.
- **Binning.** The `HadronVertexZ` peak heights depend on bin width, which is
  not stated; the integral (an invariant) is the right quantity to compare with
  `n_had`.

**What statistics would be conclusive.** For two equal lists with N Z≥3 events
each, σ(ln r) ≈ √(2/N). To resolve a factor r at 3σ need
N ≥ 2(3/ln r)²:

| true ratio r | N events/list | ≈ primaries (filtered monolayer) |
|---|---|---|
| 4 (current apparent) | ~9 | ~1.5×10⁶ |
| 2 | ~38 | ~6×10⁶ |
| 1.5 | ~110 | ~2×10⁷ |

So the current filtered-monolayer statistics (8–27 events/list; 4×10⁶
primaries) is only marginal for a factor-2 discrimination and inadequate for
×1.5. To *rank* the eight lists simultaneously, multiply by ~1.5–2 for the
multiplicity, i.e. **~10⁷–10⁸ primaries per list** in the filtered-cells base,
or use hadronic-interaction biasing in the filter/wall. Listing these numbers
in the report would make the "statistics-limited" claim quantitative.

---

## Suggested checks

1. **Phase-stack accounting.** Recompute `PhaseStack_monolayer` reporting
   `physics_init`, `geometry+packing` as **absolute per-job seconds** (and
   `calc` as per-event), or state the chunk size used for the per-10⁶ scaling.
   Confirm the intended metric is *consumed CPU* and relabel the axis
   accordingly. Cross-check against `Timing_Cells` (same scenario, different
   metric) and explain the ~20 % gap.
2. **Fix the suspension no-filter timing.** Add per-chunk event counts to
   `chunk_times.csv` (or normalize by the actual `EVENTS_PER_JOB`), regenerate
   `Timing_Cells_suspension`, and re-state whether the eight lists differ
   weakly. Flag the re-chunked presets explicitly.
3. **Recompute the Z≥3 significance** with Poisson intervals per list and a
   stated multiplicity treatment; report event counts and mean Edep/event, not
   just the summed-Edep ratio. Add the "required statistics" table.
4. **Reconcile `n_had` with the `HadronVertexZ` integral** and rename
   "interactions" → "hadronic secondary tracks".
5. **State the dataset per figure** (4×10⁶ axis-campaign vs 20×10⁶ production)
   and reproduce one production number (e.g. the 48.3–52.7 range and the
   Z≥3 counts) from the merged trees to close the local-verification gap.
6. **Add the missing caveats** (build ref09, d/t DNA gap, neutron-Edep≡0,
   `ICSD_Target_*` 10⁴ clamp, grid log-y floor = clamp).
7. **Add a filtered-case dose-share panel** or relabel the current one, since
   the headline "primary stopped, dose from α/p" claim has no supporting figure.

---

## Key issues and the evidence to resolve them

| # | Issue | Evidence | Resolution |
|---|---|---|---|
| 1 | Text/caption claim "two bars per list (Had + EM)"; figure has one bar/list + one EM-only | `PhaseStack_monolayer.pdf`; `phase_stack.csv` (9 rows, one `EM`); `PLAN.md` | Fix prose/caption; relax abstract wording |
| 2 | Env var named `EXP_LRB_TIMING` | `Computation_time.tex:4`; `include/Timing.hh:35` | Replace with `EXP_TIMING` |
| 3 | Init/geometry "per 10⁶" inflated ×~20–50 by 1000-event measurement | `phase_stack.csv` (`events=1000`); one-time phases per process | Report per-job seconds or state chunk size |
| 4 | "Dose almost insensitive" ignores the ×1.09 hadronic-dominated case | `tab:spread`/`tab:base-spread`; `report.tex:918` (99.95 % hadronic) | Qualify by EM-dominance |
| 5 | `n_had` called "hadronic interactions" | `src/TrackingAction.cc:50-54`; `RunAction.hh:31-33` | Rename to secondary tracks |
| 6 | Suspension no-filter timing spread is a chunk-size artifact and contradicts text | `chunk_times.csv` chunk counts; `plot_timing.C:41`; `PROJECT_MEMORY.md` §12.5 | Fix normalization / exclude re-chunked presets / fix sentence |
| 7 | "≈1.5σ" for Z≥3 not derived; "30–50 %" wrong at high count | `Campaign_and_results.tex:64-71`; `report.tex:926-928` | Compute Poisson CIs + multiplicity; add required-statistics table |
| 8 | Missing build/DNA/neutron/ICSD-clamp caveats | `PROJECT_MEMORY.md` §2, §6, §9; `report.tex:949-952` | Add to Physics/Scoring and Conclusion |
| 9 | Two timing figures use different "core·h" definitions (consumed CPU vs allocated cpus×wall) | `Timing.hh`; `plot_timing.C:132`; ~8.8 vs ~10.7 core·h/10⁶ | Unify metric or explain the difference |
| 10 | Single-list ICSD/HadronVertexZ figures quoted as evidence of cross-list behaviour | `ICSD_Breakdown.pdf`, `HadronVertexZ.pdf` | Rely on grid panels for cross-list claims; or overlay lists |

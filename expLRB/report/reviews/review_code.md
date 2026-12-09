# Independent code review — `expLRB` (Geant4 11.4 / ROOT)

Scope: review only. No physics, geometry, materials, cut or scoring changes were made.
Targets: hadronic physics-list switching, scoring + track genealogy, multi-thread
correctness, architecture (append-only scoring / UI vs messengers), and
bugs/UB/races/leaks.

Reviewer inputs: `AGENTS.md`, `PROJECT_MEMORY.md`, `RUNNING.md`, `report/PLAN.md`,
`main.cc`, `src/*.cc`, `include/*.hh` (excluding `include/nanoflann.hpp`),
plus the installed Geant4 11.4 sources under
`/home/mvologzhin/programms/geant4-v11.4-ref01/geant4/source` for API verification.

---

## Summary

The application is well structured and the central invariants hold. The two features
most at risk were checked against the Geant4 source and against running code, not just
inferred:

* **Hadronic list switching really happens and is wired correctly.** All 14 constructor
  classes referenced by `PhysicsList::BuildHadronicConstructors` exist and are registered
  (`G4_DECLARE_PHYSCONSTR_FACTORY`); `/physics/setHadronic` rebuilds the constructor set
  and the effect is observable in the run output (`hInelastic Shielding` vs
  `hInelastic INCLXX`). `ConstructParticle()` is re-invoked at `/run/initialize`
  (`G4RunManagerKernel::InitializePhysics` → `physicsList->Construct()`), so constructors
  built *after* the pre-init switch still get their particles.
* **Append-only scoring is intact.** With `standard` the `BioData` tree has exactly the
  35 historical scalar columns `0..34`, with the 5 vector branches `Frag_*` appended at
  `35..39`. `minimal` yields the 8 dose-core columns + 4 ICSD histograms. `plot.C`
  hard-errors on missing *core* branches and treats species/sub-channels/fragments/ICSD
  as optional — no hidden fallback (matches the project rule).
* **MT ntuple merging works.** Two-thread runs merge cleanly into a single file with the
  correct entry count; `G4AccumulableManager` is a `G4ThreadLocalSingleton`, so the
  dose/`n_had` accumulables are per-thread and merged via `Merge()`.

No crash, data-corruption, or race was reproduced. The findings below are latent
correctness/robustness issues, mostly around the *scoring-profile resolution path*,
the *timing instrumentation*, and *diagnostic parsing*. The most impactful ones require
an unusual (but documented) macro workflow to trigger.

Severity scale: **High** (can crash or silently corrupt output in a documented
workflow), **Medium** (wrong report/metadata or latent misalignment), **Low**
(robustness / diagnostics), **Info**.

---

## Findings

### F1 — Scoring-profile resolution can desync master vs worker tree schema (High impact, Medium likelihood)

`report/reviews` evidence: `main.cc:45-59`, `main.cc:130-143`,
`src/BioDetectorConstruction.cc:357-360`, `src/ScoringProfile.cc:136-148`,
PROJECT_MEMORY grabla #8.

`main.cc` resolves the scoring profile only from (a) CLI `--profile`, or
(b) the *single* `--mac` file scanned by `ScanMacroProfile`. The profile is then
**locked** via `ForceActiveScoringProfile` (`ScoringProfile.cc:143-148`). The master
`RunAction` schema is frozen at `SetUserInitialization` time (grabla #8), while worker
`RunAction`s are built later.

`ScanMacroProfile` does **not** follow `/control/execute` or the documented
`override = path.mac` file (`RUNNING.md` §1). Because `RunMessenger`/`BioDetectorConstruction`
route `/bio/score/profile` to the *unforced* `SetActiveScoringProfile`
(`BioDetectorConstruction.cc:357-360`), the lock is the only thing preventing a
master/worker schema mismatch:

* Generated macros always embed `/bio/score/profile …`, so the scan finds it, locks it,
  and a later `/bio/score/profile` (e.g. inside an `override`) is *silently ignored*.
  This is safe but means an `override` that intends to change the profile has no effect —
  a surprising no-op.
* A **hand-written** macro (or a profile line that lives only in an `override`/nested
  `/control/execute`) leaves the profile **unlocked**. The command then mutates the active
  profile *after* the master schema was built → the worker schema differs from the master’s
  → likely `G4RootPNtupleManager::AddNtupleRow ... adding row failed`, or silent column
  misalignment for schemes that happen to have equal column counts.

Recommendation: resolve the profile from the *effective* macro (follow `override`/nested
`execute`), and/or make `SetActiveScoringProfile` refuse to change (or hard-error) once
the master `RunAction` has been constructed — never silently ignore a requested profile.

### F2 — Timing phases `physics_init` and `write` are emitted once *per thread* without a thread discriminator (Medium)

Evidence: `include/Timing.hh:52-83`, `src/PhysicsList.cc:181`, `src/RunAction.cc:141`,
observed run output.

`Timing::Scope t_physinit("physics_init", …)` wraps `PhysicsList::ConstructProcess()`,
which Geant4 calls on the master **and on every worker thread**. The `write` scope in
`RunAction::EndOfRunAction` likewise runs on every thread. For `--threads 2` the emitted
lines were:

```
phase=physics_init wall_s=1.830 cpu_s=1.795 threads=2   (master — the real cost)
phase=physics_init wall_s=0.011 cpu_s=0.020 threads=1   (worker)
phase=physics_init wall_s=0.014 cpu_s=0.023 threads=1   (worker)
phase=write        … (x3)
```

The line format (`Timing.hh:59`) has no thread id; only the `threads=` field differs.
Any aggregator that sums or averages over `phase == physics_init` will over-count, and
the campaign/report phase numbers depend on the assembler picking the master line
(`scripts/collect_phases.sh` referenced in PROJECT_MEMORY §12.6 **does not exist** in
`scripts/`). This affects the timing report, not physics. Recommendation: tag the line
with the thread id (or an `is_master` flag) and document that only the master's
`physics_init`/`calc` are authoritative.

### F3 — `EventAction` column cache is a process-wide lazy static bound to the active profile (Medium, latent)

Evidence: `src/EventAction.cc:33-75` (`Columns()`), `src/ScoringProfile.cc:222-243`.

`Columns()` is a function-local `static` initialised on the first `EndOfEventAction`,
caching the result of `ActiveColumnIndex(...)` for the whole process. Initialisation is
thread-safe (C++11 magic static), so there is no data race. However, it silently binds the
*schema index mapping* to whatever `GetActiveScoringProfile()` is at first event: if the
profile were ever changed after the `RunAction`s are built (F1), the cache would return
indices for the wrong schema instead of failing loudly. Tied to F1; fixing F1 removes it.

### F4 — `EnergyLossMessenger` argument loop silently accepts malformed input (Low–Medium, diagnostics)

Evidence: `src/EnergyLossMessenger.cc:107-128`.

```cpp
while (ss >> token) {
    if (token == "region") { ss >> regionName; }
    else if (ss >> tUnit) { thickness = G4UIcommand::ConvertToDouble(token.c_str())
                                        * G4UIcommand::ValueOf(tUnit.c_str()); }
}
```

The loop has no validation that `tUnit` is a length unit, no check of `ConvertToDouble`
success, and `region` need not be last. A stray/garbage token, a unitless thickness, or a
failed conversion yields `thickness = 0` (silently disabling the integral) or consumes the
next token wrongly. The command only prints diagnostics, so impact is low, but it is a
read-only tool exactly where users will not suspect a silent no-op.

### F5 — `CellHit::operator delete` dereferences a possibly-null thread-local allocator (Low)

Evidence: `include/CellHit.hh:114-123`.

`operator new` guards with `if (!CellHitsAllocator) … = new G4Allocator<CellHit>` (116-119),
but `operator delete` calls `CellHitsAllocator->FreeSingle(...)` unconditionally (121-123).
The allocator is `G4ThreadLocal`; allocating and deleting happen inside the same per-thread
event loop in practice, so the null path is not reached today, but a hit freed on a thread
whose allocator was never set would dereference null (UB). Cheap to make symmetric.

### F6 — Batch exit status ignores macro command failures; output directory is not ensured (Low, operational)

Evidence: `main.cc:207` (`UImanager->ApplyCommand(...)` return value discarded);
`src/RunAction.cc:120` / `RunAction.hh:45-52`.

`/control/execute` errors do not change the process exit code (only a Geant4 *fatal*
`G4Exception` aborts), so a partially failed batch run can look successful to
`submit.sh`/HTCondor. Separately, `/bio/output/fileName <path>` accepts a path whose parent
directory may not exist; `G4RootAnalysisManager` then cannot create the file. Neither is a
correctness bug for well-formed production macros, but both are easy footguns in the
cluster pipeline.

### F7 — `standard` and `full` profiles are currently identical (Info)

Evidence: `src/ScoringProfile.cc:32-54`.

Both enable the same 8 groups. `full` is documented as the umbrella for future additive
groups, so this is intentional today, but it means `full` provides no distinct output and
there is no test that would catch a divergence the wrong way. Adding a group only to `full`
(not `standard`) is correct append-only behaviour; adding a column to `standard` would
shift indices and must not happen.

### F8 — `noexcept` volume resolvers dereference volume pointers without null checks (Low)

Evidence: `src/BioSensitiveDetector.cc:41-70` (`ResolveVolumeIndex`, marked `noexcept`,
dereferences `touchable->GetVolume(d)` and `GetVolume(0..2)`), and
`src/BioSensitiveDetector.cc:124-125` (WholeCell entrance path dereferences
`pre->GetPhysicalVolume()`). Geant4 guarantees non-null for `d <= depth`, so this is a
latent UB-on-terminate rather than an active bug.

### F9 — Hadronic switching: verified correct (Info / positive result)

Evidence: `src/PhysicsList.cc:102-159` and `:58-61`, `src/PhysicsListMessenger.cc:10-14`;
Geant4 sources `…/hadron_elastic|hadron_inelastic|stopping|ions/src/*.cc`;
`G4RunManagerKernel::SetupPhysics` / `InitializePhysics`.

* All 14 referenced classes exist and are registered: `G4HadronElasticPhysics{,HP,VI,XS}`,
  `G4StoppingPhysics`, `G4IonPhysics`, `G4HadronPhysics{QGSP_BIC_HP,FTFP_BERT_HP,QGSP_BIC,
  QGSP_BERT_HP,FTF_BIC,Shielding,INCLXX}`, `G4HadronInelasticQBBC`. The INCLXX registry
  name is correctly `G4HadronPhysicsINCLXX` (no `_HP`).
* `SetHadronicPhysics` only rebuilds when the name actually changes (`PhysicsList.cc:58-61`),
  and `BuildHadronicConstructors` clears + rebuilds (`:104`).
* `ConstructParticle()` runs again at `/run/initialize`, so constructors created *after* the
  pre-init switch are not left particle-less.
* Observed in a 3-event smoke run: the preset actually changes
  (`hInelastic Shielding : threshold …` vs `hInelastic INCLXX : threshold …`), confirming
  switching is not a no-op.

### F10 — `packing` is nested inside `geometry`, so `geometry` includes packing time (Info)

Evidence: `src/DetectorConstruction.cc:57` (`geometry` scope) and
`src/BioDetectorConstruction.cc:213` (`packing` scope). The phase-stack docs present these as
separable; a reader of the bare `geometry` number gets geometry+packing. Document the nesting.

### F11 — `DetectorConstruction::ChangeGeometry` mutates solids without notifying the run manager (Low)

Evidence: `src/DetectorConstruction.cc:136-147`, commands `AvailableForStates(PreInit, Idle)`
(`DetectorMessenger.cc:26-40`). In the `Idle` path the world `G4Box` half-lengths are edited
in place and `G4RunManager::GeometryHasBeenModified()` is never called, so voxel navigation
may use stale data. Macros set the world size in PreInit, so the risky path is only
interactive tweaking after `/run/initialize`.

---

## Tests

Environment: Geant4 `geant4-v11.4-ref01`, build already up to date
(`scripts/build.sh` → no recompile). All runs local, `--events ≤ 100`, small cell counts;
no full-scale macros, no cluster jobs.

| # | Command (abridged) | Result |
|---|---|---|
| T1 | `scripts/build.sh` | up-to-date, no recompile |
| T2 | `expLRB -m config/macros/test_dedx.mac --events 20 --threads 2 --seed 12345 -o /tmp/dedx_out.root` (with `EXP_TIMING`) | exit 0; 20 events; tree has 40 leaves = cols `0..34` + `Frag_* 35..39`; timing lines shown in F2 |
| T3 | `expLRB -m /tmp/smoke_cells.mac --events 20 --threads 2 --seed 777` (300 cells, QGSP_BIC_HP, `standard`, target `nucleus`) | exit 0; “Packed cells: 300”; profile line correct; no fatal (only Geant4 warnings `Run0111`/`Run0132`) |
| T4 | `test_dedx.mac --profile minimal` | exit 0; `BioData` = 8 dose-core columns; 4 ICSD histograms only |
| T5 | Same macro with `/physics/setHadronic Shielding` vs `INCLXX_HP` (`/tmp/dedx_{shield,inclxx}.mac`, 3 events, 1 thread) | both exit 0; distinct constructor banners → switching is real (F9) |
| T6 | `root` inspection of `/tmp/dedx_out.root`, `/tmp/min_out.root` | leaves/objects as reported above; no leftover `*_t<id>.root` worker files after MT merge |

Not exercised (out of the allowed envelope): hadronic interaction statistics
(`n_had` was 0 for the tiny EM-dominated smoke samples), ICSD with populated clusters
(the 20-event, 300-cell sample had no nucleus hits), and the `override`-driven profile
path (F1) — deliberately not forced into a crash.

---

## Open questions

1. **Entrance-spectrum double counting for `Nucleus`.** `BioSensitiveDetector.cc:107-140`
   applies the outgoing-direction filter (`localPos.dot(localDir) < 0`) for
   `Cytoplasm`/`WholeCell` but explicitly not for `Nucleus` (“no daughter volumes”).
   The reasoning appears sound (exiting the nucleus is handled by the *cytoplasm* SD, so the
   nucleus SD sees only entries), but this is worth an explicit data audit: compare the
   `SpecIn_*` entry count against the number of boundary entries recorded in a
   `Nucleus`-target run.
2. **Deuteron/triton direct ionisation.** `CalculateIonizations` returns 0 for d/t
   (no DNA model → `G4hIonisation` → subtype `fIonisation`), so their direct collisions land
   only in the `Ions_NonDNA*` channels and their ICSD contribution comes solely from their
   δ-electrons (PROJECT_MEMORY §2). Confirmed in code; a quantitative audit is still open.
3. **`Frag_*` semantics for non-hadronic-heavy recoils.** `TrackingAction` assigns fragment
   `(Z,A)` only for `OriginChannel::HadronicCascade` tracks
   (`TrackingAction.cc:116-140`, `BioSensitiveDetector.cc:221-229`); δ-rays inherit the
   parent’s `(Z,A)`. Whether a nuclear-recoil-from-EM track can exist is a physics question
   left to the domain owner.
4. **`GeometryHasBeenModified()` at Idle** (F11): is changing the world size after
   `/run/initialize` a supported workflow anywhere in the pipeline? If not, consider
   restricting those commands to `PreInit`.

---

## Top-5 findings

1. **F1 — Scoring-profile resolution can desync master/worker tree schema (High).**
   `main.cc:45-59/130-143` scans only the top-level `--mac`; `override`/nested
   `/control/execute` are not followed, and `/bio/score/profile` is silently ignored once
   locked (`ScoringProfile.cc:143-148`). A hand-written or override-driven profile can
   produce master≠worker schemas → `AddNtupleRow … failed` (or silent misalignment).
2. **F2 — Timing `physics_init`/`write` emitted per thread with no thread id (Medium).**
   `PhysicsList.cc:181`, `RunAction.cc:141`, `Timing.hh:52-83`. Master + each worker emit a
   line; naive aggregation over the phase name over-counts. `collect_phases.sh` (referenced
   in the docs) does not exist, so the assembler must know to keep the master line.
3. **F3 — `EventAction::Columns()` process-wide lazy static binds indices to the active
   profile (Medium, latent).** `EventAction.cc:33-75`. Safe today because the profile is
   locked before the run; becomes a silent misalignment if F1 occurs. Fix with F1.
4. **F6 — Batch exit status ignores macro failures; output directory not ensured (Low,
   operational).** `main.cc:207`, `RunAction.cc:120`. A partially failed batch can still
   report success to the scheduler, and a non-existent output directory fails the file write.
5. **F4 — `EnergyLossMessenger` argument parsing silently accepts malformed input (Low).**
   `EnergyLossMessenger.cc:107-128`: no unit/`ConvertToDouble` validation, `region` may be
   consumed by the thickness branch — a read-only diagnostic tool that can silently no-op.

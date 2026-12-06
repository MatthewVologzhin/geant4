// LrbTiming.hh — phase timers for expLRB (no physics impact).
//
// Measures, per phase, BOTH:
//   * wall_s  — elapsed wall-clock time (CLOCK_MONOTONIC-like: steady_clock);
//   * cpu_s   — process CPU time (user+sys across ALL threads: std::clock()).
// The cpu_s value is the objective "core-busy" metric: for a multi-threaded run
// it is the total core work (cpu_s ~ threads * wall_s when fully parallel), and
// it is largely independent of node contention (unlike wall_s, which grows when
// nodes are oversubscribed). threads records the requested/observed thread count
// so parallel efficiency (cpu_s / (threads*wall_s)) can be derived.
//
// Enabled only when the environment var EXP_LRB_TIMING=<file> is set; each Mark()
// appends one machine-readable line:
//   [expLRB timing] phase=<name> wall_s=<w> cpu_s=<c> threads=<t> n_events=<N>
//
// Phases emitted by the application:
//   physics_ctor  — construction of the PhysicsList object (registrations).
//   physics_init  — PhysicsList::ConstructProcess (EM/DNA/HP tables, cuts).
//   geometry      — DetectorConstruction::Construct (world + beam tract).
//   packing       — KD-tree packing of cells (inside geometry).
//   total         — whole macro execution (init + run + write).
//   calc          — BeginOfRunAction .. EndOfRunAction (the transport itself).
//   write         — analysis->Write()+CloseFile().
#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>

namespace LrbTiming {

inline const char* PathEnv() {
    const char* p = std::getenv("EXP_LRB_TIMING");
    return (p && *p) ? p : nullptr;
}
inline bool Enabled() { return PathEnv() != nullptr; }

inline std::mutex& Mtx() { static std::mutex m; return m; }

struct Sample { double wall; double cpu; };

// wall from a monotonic clock; cpu = process CPU time (all threads).
inline Sample Now() {
    const double wall = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const double cpu = static_cast<double>(std::clock()) / static_cast<double>(CLOCKS_PER_SEC);
    return {wall, cpu};
}

inline void Mark(const char* phase, double wall_s, double cpu_s,
                 long n_events = 0, int threads = 0, long n_had = 0) {
    const char* path = PathEnv();
    if (!path) return;
    std::lock_guard<std::mutex> lk(Mtx());
    if (FILE* f = std::fopen(path, "a")) {
        std::fprintf(f,
            "[expLRB timing] phase=%s wall_s=%.3f cpu_s=%.3f threads=%d n_events=%ld n_had=%ld\n",
            phase, wall_s, cpu_s, threads, n_events, n_had);
        std::fclose(f);
    }
}

// Scoped timer: on destruction appends one line. No-op when disabled.
class Scope {
public:
    explicit Scope(const char* phase, long n_events = 0, int threads = 0)
        : fPhase(phase), fN(n_events), fThreads(threads), fStart(Now()) {}
    ~Scope() {
        if (!Enabled()) return;
        const Sample e = Now();
        Mark(fPhase, e.wall - fStart.wall, e.cpu - fStart.cpu, fN, fThreads);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    const char* fPhase;
    long fN;
    int fThreads;
    Sample fStart;
};

}  // namespace LrbTiming

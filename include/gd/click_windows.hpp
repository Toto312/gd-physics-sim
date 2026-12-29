#pragma once

#include "gd/replay.hpp"
#include "gd/simulation.hpp"

#include <cstddef>
#include <vector>

namespace gd {

struct ClickWindowOptions {
    int tickOffset = 0;         // Offset applied to replay inputs (e.g., -1 for 1-based bots like ClickWindows)
    int maxTicks = 0;           // 0 = auto (until level completion or replay end + 480)
    int maxSearchTicks = 40;    // Max ticks to sweep backward & forward around each input
    int lookaheadTicks = 0;     // 0 = verify full survival to baseline end; >0 = verify survival for N ticks after input
    bool includeReleases = false; // If true, also compute windows for button release events
    bool shiftPair = false;     // If true, shifting a press also shifts its matching release by the same delta
};

struct ClickWindow {
    size_t inputIndex = 0;
    int originalTick = 0;
    bool isPush = true;
    PlayerButton button = PlayerButton::Jump;
    bool isPlayer2 = false;

    float playerX = 0.0f;
    float playerY = 0.0f;
    GameMode mode = GameMode::Cube;
    bool upsideDown = false;

    int earliestTick = 0;
    int latestTick = 0;
    bool unboundedEarly = false;
    bool unboundedLate = false;

    int earlyMargin() const { return originalTick - earliestTick; }
    int lateMargin() const { return latestTick - originalTick; }
    int windowTicks() const { return (latestTick >= earliestTick) ? (latestTick - earliestTick + 1) : 0; }
    double windowMs() const { return static_cast<double>(windowTicks()) * (1000.0 / 240.0); }
    int centeredTick() const { return (earliestTick + latestTick) / 2; }
    bool isFramePerfect240() const { return windowTicks() == 1; }
    bool isFramePerfect60() const { return windowTicks() <= 4; }
};

struct ClickWindowReport {
    bool baselineSurvived = false;
    bool baselineCompleted = false;
    int baselineTicks = 0;
    float baselineFinalX = 0.0f;

    std::vector<ClickWindow> windows;

    int framePerfects240 = 0;
    int framePerfects60 = 0;
    int tightestWindowTicks = 0;
    size_t tightestInputIndex = 0;
    double elapsedMs = 0.0;
};

struct RecenterResult {
    Replay centeredReplay;
    ClickWindowReport beforeReport;
    ClickWindowReport afterReport;
    int inputsMoved = 0;
};

// Computes exact offline 240 Hz click windows for every press (and optionally release) in a replay.
// Uses Simulation::captureState / restoreState checkpoints so long levels analyze in milliseconds.
ClickWindowReport analyzeClickWindows(
    const Level& level,
    const Replay& replay,
    const ClickWindowOptions& options = {}
);

// Iteratively moves each click toward the center of its safe window while preserving 100% survival.
RecenterResult recenterReplay(
    const Level& level,
    const Replay& replay,
    const ClickWindowOptions& options = {}
);

} // namespace gd

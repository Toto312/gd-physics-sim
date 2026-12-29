#include "gd/click_windows.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <thread>
#include <unordered_map>

namespace gd {

namespace {

float computeLevelEndX(const Level& lvl) {
    float maxX = 0.0f;
    for (const auto& o : lvl.objects) {
        if (o.position.x > maxX) maxX = o.position.x;
    }
    return maxX + 340.0f;
}

// Finds the matching release index for a press (same button & player2)
int findMatchingRelease(const std::vector<InputEvent>& inputs, size_t pressIdx) {
    if (pressIdx >= inputs.size() || !inputs[pressIdx].isPush) {
        return -1;
    }
    const auto& ev = inputs[pressIdx];
    for (size_t j = pressIdx + 1; j < inputs.size(); ++j) {
        if (inputs[j].button == ev.button && inputs[j].isPlayer2 == ev.isPlayer2) {
            return inputs[j].isPush ? -1 : static_cast<int>(j);
        }
    }
    return -1;
}

// Finds valid [minTick, maxTick] bounds for moving input i without inverting same-button ordering
void computeOrderBounds(
    const std::vector<InputEvent>& inputs,
    size_t idx,
    bool shiftPair,
    int maxSearch,
    int& outMinTick,
    int& outMaxTick
) {
    const auto& ev = inputs[idx];
    int orig = ev.tick;
    int lo = std::max(0, orig - maxSearch);
    int hi = orig + maxSearch;

    // Previous event on same (button, player2)
    for (size_t j = idx; j-- > 0;) {
        if (inputs[j].button == ev.button && inputs[j].isPlayer2 == ev.isPlayer2) {
            lo = std::max(lo, inputs[j].tick + 1);
            break;
        }
    }

    int relIdx = (shiftPair && ev.isPush) ? findMatchingRelease(inputs, idx) : -1;
    size_t nextStart = (relIdx >= 0) ? static_cast<size_t>(relIdx + 1) : (idx + 1);

    // Next event on same (button, player2)
    for (size_t j = nextStart; j < inputs.size(); ++j) {
        if (inputs[j].button == ev.button && inputs[j].isPlayer2 == ev.isPlayer2) {
            int maxAllowed = inputs[j].tick - 1;
            if (relIdx >= 0) {
                int holdLen = inputs[static_cast<size_t>(relIdx)].tick - orig;
                maxAllowed = inputs[j].tick - 1 - holdLen;
            }
            hi = std::min(hi, maxAllowed);
            break;
        }
    }

    outMinTick = std::min(orig, lo);
    outMaxTick = std::max(orig, hi);
}

// Re-indexes nextInputIdx inside a SimulationState for a freshly modified input vector
size_t firstInputIndexAtOrAfter(const std::vector<InputEvent>& inputs, int tick) {
    auto it = std::lower_bound(inputs.begin(), inputs.end(), tick,
                               [](const InputEvent& e, int t) { return e.tick < t; });
    return static_cast<size_t>(it - inputs.begin());
}

} // namespace

ClickWindowReport analyzeClickWindows(
    const Level& level,
    const Replay& replay,
    const ClickWindowOptions& options
) {
    auto t0 = std::chrono::steady_clock::now();

    ClickWindowReport report;
    auto baseInputs = replay.shiftedInputs(options.tickOffset);

    float levelEndX = computeLevelEndX(level);
    int maxTicks = options.maxTicks;
    if (maxTicks <= 0) {
        if (!baseInputs.empty()) {
            maxTicks = std::max(maxTicks, baseInputs.back().tick + 480);
        }
        if (replay.duration > 0.0f) {
            maxTicks = std::max(maxTicks, static_cast<int>(std::ceil(replay.duration * 240.0f)) + 240);
        }
        if (maxTicks <= 0) maxTicks = 2400;
    }

    // 1) Collect which input indices we want to analyze & compute checkpoint ticks
    std::vector<size_t> targetIndices;
    std::unordered_map<int, std::vector<size_t>> checkpointRequests;
    std::unordered_map<size_t, int> inputCheckpointTick;
    std::unordered_map<size_t, int> inputMinTick;
    std::unordered_map<size_t, int> inputMaxTick;

    for (size_t i = 0; i < baseInputs.size(); ++i) {
        if (!options.includeReleases && !baseInputs[i].isPush) {
            continue;
        }
        targetIndices.push_back(i);
        int lo = 0, hi = 0;
        computeOrderBounds(baseInputs, i, options.shiftPair, options.maxSearchTicks, lo, hi);
        inputMinTick[i] = lo;
        inputMaxTick[i] = hi;
        int ckTick = std::max(0, lo - 1);
        inputCheckpointTick[i] = ckTick;
        checkpointRequests[ckTick].push_back(i);
    }

    // 2) Run baseline simulation ONCE, capturing checkpoints & player state at each input
    Simulation sim(level);
    sim.setInputs(baseInputs);

    std::unordered_map<int, SimulationState> checkpoints;
    if (checkpointRequests.count(0) != 0) {
        checkpoints[0] = sim.captureState();
    }

    struct InputSnap {
        float x = 0.0f, y = 0.0f;
        GameMode mode = GameMode::Cube;
        bool upsideDown = false;
    };
    std::unordered_map<size_t, InputSnap> inputSnaps;
    std::unordered_map<int, std::vector<size_t>> snapAtTick;
    for (size_t i : targetIndices) {
        snapAtTick[baseInputs[i].tick].push_back(i);
    }

    bool reachedEnd = false;
    for (int t = 0; t < maxTicks; ++t) {
        if (auto it = snapAtTick.find(t); it != snapAtTick.end()) {
            for (size_t idx : it->second) {
                const Player& p = (baseInputs[idx].isPlayer2 && sim.isDualMode()) ? sim.player2() : sim.player1();
                inputSnaps[idx] = InputSnap{p.position.x, p.position.y, p.mode, p.isUpsideDown};
            }
        }
        if (t > 0 && checkpointRequests.count(t) != 0) {
            checkpoints[t] = sim.captureState();
        }

        sim.stepTick();
        if (sim.isDead()) {
            break;
        }
        if (!level.isPlatformer && levelEndX > 400.0f && sim.player1().position.x >= levelEndX) {
            reachedEnd = true;
            break;
        }
    }

    report.baselineTicks = sim.tickIndex();
    report.baselineFinalX = sim.player1().position.x;
    report.baselineSurvived = !sim.isDead();
    report.baselineCompleted = reachedEnd;

    if (sim.isDead() && options.lookaheadTicks <= 0) {
        // Baseline died before reaching end: still analyze clicks that occurred before death
        // using survival up to baselineTicks - 1
    }
    int survivalTargetTick = report.baselineSurvived ? report.baselineTicks : std::max(0, report.baselineTicks - 1);

    // 3) Sweep earliest & latest valid tick for every target input (parallel across CPU cores)
    std::vector<size_t> activeTargets;
    activeTargets.reserve(targetIndices.size());
    for (size_t idx : targetIndices) {
        if (baseInputs[idx].tick < survivalTargetTick) {
            activeTargets.push_back(idx);
        }
    }

    report.windows.resize(activeTargets.size());
    unsigned int hwThreads = std::thread::hardware_concurrency();
    size_t numWorkers = std::min<size_t>(
        activeTargets.size(),
        std::max<size_t>(1, hwThreads > 0 ? hwThreads : 1)
    );
    // Avoid thread overhead for tiny synthetic tests
    if (activeTargets.size() < 8) {
        numWorkers = 1;
    }

    std::atomic<size_t> nextJob{0};

    auto workerFn = [&]() {
        Simulation workerSim(level);
        std::vector<InputEvent> modInputs;
        modInputs.reserve(baseInputs.size());

        auto survivesWithShift = [&](size_t idx, int newTick) -> bool {
            int ckTick = inputCheckpointTick.at(idx);
            auto ckIt = checkpoints.find(ckTick);
            if (ckIt == checkpoints.end()) {
                return false;
            }

            modInputs = baseInputs;
            int delta = newTick - modInputs[idx].tick;
            modInputs[idx].tick = newTick;
            if (options.shiftPair && modInputs[idx].isPush) {
                int relIdx = findMatchingRelease(baseInputs, idx);
                if (relIdx >= 0) {
                    modInputs[static_cast<size_t>(relIdx)].tick =
                        std::max(newTick + 1, modInputs[static_cast<size_t>(relIdx)].tick + delta);
                }
            }
            std::stable_sort(modInputs.begin(), modInputs.end(), [](const InputEvent& a, const InputEvent& b) {
                return a.tick < b.tick;
            });

            workerSim.setInputs(modInputs);
            SimulationState st = ckIt->second;
            st.nextInputIdx = firstInputIndexAtOrAfter(modInputs, st.tickIndex);
            workerSim.restoreState(st);

            int endTick = survivalTargetTick;
            if (options.lookaheadTicks > 0) {
                endTick = std::min(survivalTargetTick, newTick + options.lookaheadTicks);
            }

            while (workerSim.tickIndex() < endTick) {
                workerSim.stepTick();
                if (workerSim.isDead()) {
                    return false;
                }
                if (!level.isPlatformer && levelEndX > 400.0f && workerSim.player1().position.x >= levelEndX) {
                    return true;
                }
            }
            return !workerSim.isDead();
        };

        while (true) {
            size_t job = nextJob.fetch_add(1, std::memory_order_relaxed);
            if (job >= activeTargets.size()) {
                break;
            }
            size_t idx = activeTargets[job];

            ClickWindow cw;
            cw.inputIndex = idx;
            cw.originalTick = baseInputs[idx].tick;
            cw.isPush = baseInputs[idx].isPush;
            cw.button = baseInputs[idx].button;
            cw.isPlayer2 = baseInputs[idx].isPlayer2;
            if (auto it = inputSnaps.find(idx); it != inputSnaps.end()) {
                cw.playerX = it->second.x;
                cw.playerY = it->second.y;
                cw.mode = it->second.mode;
                cw.upsideDown = it->second.upsideDown;
            }

            int loBound = inputMinTick.at(idx);
            int hiBound = inputMaxTick.at(idx);
            cw.earliestTick = cw.originalTick;
            cw.latestTick = cw.originalTick;

            for (int t = cw.originalTick - 1; t >= loBound; --t) {
                if (survivesWithShift(idx, t)) {
                    cw.earliestTick = t;
                } else {
                    break;
                }
            }
            if (cw.earliestTick == cw.originalTick - options.maxSearchTicks && loBound == cw.earliestTick) {
                cw.unboundedEarly = true;
            }

            for (int t = cw.originalTick + 1; t <= hiBound; ++t) {
                if (survivesWithShift(idx, t)) {
                    cw.latestTick = t;
                } else {
                    break;
                }
            }
            if (cw.latestTick == cw.originalTick + options.maxSearchTicks && hiBound == cw.latestTick) {
                cw.unboundedLate = true;
            }

            report.windows[job] = cw;
        }
    };

    if (numWorkers <= 1) {
        workerFn();
    } else {
        std::vector<std::thread> threads;
        threads.reserve(numWorkers);
        for (size_t w = 0; w < numWorkers; ++w) {
            threads.emplace_back(workerFn);
        }
        for (auto& th : threads) {
            th.join();
        }
    }

    report.tightestWindowTicks = std::numeric_limits<int>::max();
    for (const auto& cw : report.windows) {
        int w = cw.windowTicks();
        if (cw.isFramePerfect240()) ++report.framePerfects240;
        if (cw.isFramePerfect60())  ++report.framePerfects60;
        if (w < report.tightestWindowTicks) {
            report.tightestWindowTicks = w;
            report.tightestInputIndex = cw.inputIndex;
        }
    }

    if (report.windows.empty()) {
        report.tightestWindowTicks = 0;
    }

    auto t1 = std::chrono::steady_clock::now();
    report.elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return report;
}

RecenterResult recenterReplay(
    const Level& level,
    const Replay& replay,
    const ClickWindowOptions& options
) {
    RecenterResult res;
    res.beforeReport = analyzeClickWindows(level, replay, options);

    Replay working = replay;
    working.framerate = 240.0;
    working.inputs = replay.shiftedInputs(options.tickOffset);

    ClickWindowOptions stepOpts = options;
    stepOpts.tickOffset = 0;

    // Iteratively center each click in chronological order while preserving survival
    for (size_t k = 0; k < res.beforeReport.windows.size(); ++k) {
        size_t idx = res.beforeReport.windows[k].inputIndex;
        if (idx >= working.inputs.size()) continue;

        auto curReport = analyzeClickWindows(level, working, stepOpts);
        // Find window entry matching idx
        const ClickWindow* cw = nullptr;
        for (const auto& w : curReport.windows) {
            if (w.inputIndex == idx) {
                cw = &w;
                break;
            }
        }
        if (!cw || cw->windowTicks() <= 1) continue;

        int targetTick = cw->centeredTick();
        if (targetTick == cw->originalTick) continue;

        int delta = targetTick - working.inputs[idx].tick;
        working.inputs[idx].tick = targetTick;
        if (options.shiftPair && working.inputs[idx].isPush) {
            int relIdx = findMatchingRelease(working.inputs, idx);
            if (relIdx >= 0) {
                working.inputs[static_cast<size_t>(relIdx)].tick =
                    std::max(targetTick + 1, working.inputs[static_cast<size_t>(relIdx)].tick + delta);
            }
        }
        ++res.inputsMoved;
    }

    std::stable_sort(working.inputs.begin(), working.inputs.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });

    res.afterReport = analyzeClickWindows(level, working, stepOpts);
    res.centeredReplay = std::move(working);
    return res;
}

} // namespace gd

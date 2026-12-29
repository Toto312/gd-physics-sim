#include "gd/level_loader.hpp"
#include "gd/replay.hpp"
#include "gd/simulation.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

void printUsage() {
    std::cout
        << "GD 2.2091 Replay Runner & Tick-by-Tick Validator\n"
        << "Usage:\n"
        << "  gd_replay --level <level.txt|level.gmd> --replay <macro.gdr|.gdr2|.json|.txt> [options]\n"
        << "  gd_replay --local <CCLocalLevels.dat> <name|index> --replay <macro.gdr> [options]\n\n"
        << "Options:\n"
        << "  --ticks N             Max 240 Hz ticks to simulate (default: auto from replay/level)\n"
        << "  --offset K            Shift replay input ticks by K (default: 0)\n"
        << "  --auto-align          Search tick offset in [-4..+4] against --compare trace\n"
        << "  --compare <trace.csv> Compare simulated (x, y, yVelocity) tick-by-tick against GD trace\n"
        << "  --tol <float>         Max allowed error in units/vel (default: 0.01)\n"
        << "  --dump-trace <out.csv>Write simulated tick-by-tick trace CSV\n"
        << "  --export-gdr2 <out>   Export loaded replay as official GDR2 binary\n";
}

float computeLevelMaxX(const gd::Level& lvl) {
    float maxX = 0.0f;
    for (const auto& obj : lvl.objects) {
        if (obj.position.x > maxX) maxX = obj.position.x;
    }
    return maxX;
}

} // namespace

int main(int argc, char** argv) {
    std::string levelPath;
    std::string localDatPath;
    std::string localSelector;
    std::string replayPath;
    std::string comparePath;
    std::string dumpTracePath;
    std::string exportGdr2Path;

    int maxTicks = 0;
    int tickOffset = 0;
    bool autoAlign = false;
    float tolerance = 0.01f;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage();
            return 0;
        } else if (arg == "--level" && i + 1 < argc) {
            levelPath = argv[++i];
        } else if (arg == "--local" && i + 2 < argc) {
            localDatPath = argv[++i];
            localSelector = argv[++i];
        } else if (arg == "--replay" && i + 1 < argc) {
            replayPath = argv[++i];
        } else if (arg == "--ticks" && i + 1 < argc) {
            maxTicks = std::stoi(argv[++i]);
        } else if (arg == "--offset" && i + 1 < argc) {
            tickOffset = std::stoi(argv[++i]);
        } else if (arg == "--auto-align") {
            autoAlign = true;
        } else if (arg == "--compare" && i + 1 < argc) {
            comparePath = argv[++i];
        } else if (arg == "--tol" && i + 1 < argc) {
            tolerance = std::stof(argv[++i]);
        } else if (arg == "--dump-trace" && i + 1 < argc) {
            dumpTracePath = argv[++i];
        } else if (arg == "--export-gdr2" && i + 1 < argc) {
            exportGdr2Path = argv[++i];
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            printUsage();
            return 1;
        }
    }

    if (levelPath.empty() && localDatPath.empty()) {
        printUsage();
        return 1;
    }

    try {
        gd::LoadedLevel loaded;
        if (!localDatPath.empty()) {
            bool isNum = !localSelector.empty() &&
                         std::all_of(localSelector.begin(), localSelector.end(), ::isdigit);
            loaded = isNum
                ? gd::loadLocalLevelByIndex(localDatPath, std::stoi(localSelector))
                : gd::loadLocalLevelByName(localDatPath, localSelector);
        } else {
            loaded = gd::loadLevelFromFile(levelPath);
        }

        gd::Replay replay;
        if (!replayPath.empty()) {
            replay = gd::loadReplayFromFile(replayPath);
        }

        if (!exportGdr2Path.empty()) {
            gd::saveGdr2(replay, exportGdr2Path);
            std::cout << "Exported GDR2 replay to: " << exportGdr2Path << "\n";
        }

        std::vector<gd::TraceFrame> refTrace;
        if (!comparePath.empty()) {
            refTrace = gd::loadReferenceTraceCsv(comparePath);
            if (autoAlign) {
                tickOffset = gd::findBestTickOffset(loaded.level, replay, refTrace, -4, 4, tolerance);
                std::cout << "Auto-aligned input tick offset: " << tickOffset << "\n";
            }
        }

        if (maxTicks <= 0) {
            int inferred = 0;
            if (!replay.inputs.empty()) {
                inferred = std::max(inferred, replay.inputs.back().tick + 480);
            }
            if (replay.duration > 0.0f) {
                inferred = std::max(inferred, static_cast<int>(std::ceil(replay.duration * 240.0f)) + 240);
            }
            if (!refTrace.empty()) {
                inferred = std::max(inferred, refTrace.back().tick + 16);
            }
            if (inferred <= 0) {
                inferred = 2400;
            }
            maxTicks = inferred;
        }

        float levelEndX = computeLevelMaxX(loaded.level) + 340.0f;

        std::cout << "Level:  " << loaded.name << " (" << loaded.level.objects.size() << " physics objs)\n";
        if (!replayPath.empty()) {
            std::cout << "Replay: " << replayPath
                      << " [GDR v" << replay.formatVersion
                      << ", bot=" << (replay.botName.empty() ? "unknown" : replay.botName)
                      << ", fps=" << replay.framerate
                      << ", inputs=" << replay.inputs.size()
                      << ", offset=" << tickOffset << "]\n";
        }

        gd::Simulation sim(loaded.level);
        if (!replay.inputs.empty()) {
            sim.setInputs(replay.shiftedInputs(tickOffset));
        }

        bool needTrace = !comparePath.empty() || !dumpTracePath.empty();
        std::vector<gd::TickSnapshot> trace;
        if (needTrace) {
            trace.reserve(static_cast<size_t>(maxTicks));
        }

        auto t0 = std::chrono::steady_clock::now();
        bool reachedEnd = false;
        for (int i = 0; i < maxTicks; ++i) {
            sim.stepTick();
            if (needTrace) {
                trace.push_back(gd::TickSnapshot{
                    sim.tickIndex(),
                    sim.totalTime(),
                    sim.player1().position.x,
                    sim.player1().position.y,
                    sim.player1().isPlatformer
                        ? sim.player1().platformerXVelocity
                        : static_cast<double>(sim.player1().playerSpeed) * sim.player1().speedMultiplier,
                    sim.player1().yVelocity,
                    sim.player1().isOnGround,
                    sim.player1().isOnSlope,
                    sim.player1().isUpsideDown,
                    sim.isDead(),
                    sim.isDualMode(),
                    sim.player2().position.x,
                    sim.player2().position.y,
                    sim.player2().yVelocity,
                    sim.player2().isUpsideDown,
                });
            }
            if (sim.isDead()) {
                break;
            }
            if (!loaded.level.isPlatformer && levelEndX > 400.0f && sim.player1().position.x >= levelEndX) {
                reachedEnd = true;
                if (comparePath.empty()) {
                    break;
                }
            }
        }
        auto t1 = std::chrono::steady_clock::now();
        double elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

        float pct = (levelEndX > 0.0f)
            ? std::clamp((sim.player1().position.x / levelEndX) * 100.0f, 0.0f, 100.0f)
            : 0.0f;

        std::cout << std::fixed << std::setprecision(3)
                  << "Result: "
                  << (sim.isDead() ? "DIED" : (reachedEnd ? "COMPLETED (100%)" : "ALIVE"))
                  << " at tick " << sim.tickIndex()
                  << " (t=" << sim.totalTime() << "s"
                  << ", x=" << sim.player1().position.x
                  << ", y=" << sim.player1().position.y
                  << ", vy=" << sim.player1().yVelocity
                  << ", ~" << std::setprecision(1) << pct << "%)"
                  << " in " << std::setprecision(2) << elapsedMs << " ms\n";

        if (!dumpTracePath.empty()) {
            gd::saveTraceCsv(trace, dumpTracePath);
            std::cout << "Saved trace CSV (" << trace.size() << " ticks) to: " << dumpTracePath << "\n";
        }

        if (!comparePath.empty()) {
            auto report = gd::compareWithReferenceTrace(trace, refTrace, tolerance, 0);
            std::cout << std::fixed << std::setprecision(6)
                      << "\n=== Tick-by-Tick Validation Report (tol=" << tolerance << ") ===\n"
                      << "Compared ticks: " << report.comparedTicks
                      << " | Matched: " << report.matchedTicks << "\n"
                      << "Max |errX|:     " << report.maxErrX << " (tick " << report.maxErrXTick << ")\n"
                      << "Max |errY|:     " << report.maxErrY << " (tick " << report.maxErrYTick << ")\n"
                      << "Max |errVy|:    " << report.maxErrVy << " (tick " << report.maxErrVyTick << ")\n"
                      << "Status:         " << (report.passed() ? "PASS" : "DIVERGED") << "\n";

            if (!report.passed()) {
                std::cout << "First divergence at tick " << report.firstDivergenceTick << ":\n"
                          << "  tick |      simX      refX    |errX| |      simY      refY    |errY| |     simVy     refVy   |errVy|\n";
                for (const auto& s : report.divergenceContext) {
                    std::cout << std::setw(6) << s.tick << " | "
                              << std::setw(9) << std::setprecision(3) << s.simX << " "
                              << std::setw(9) << s.refX << " "
                              << std::setw(9) << std::setprecision(5) << s.errX << " | "
                              << std::setw(9) << std::setprecision(3) << s.simY << " "
                              << std::setw(9) << s.refY << " "
                              << std::setw(9) << std::setprecision(5) << s.errY << " | "
                              << std::setw(9) << std::setprecision(4) << s.simVy << " "
                              << std::setw(9) << s.refVy << " "
                              << std::setw(9) << std::setprecision(5) << s.errVy
                              << (s.tick == report.firstDivergenceTick ? "  <-- FIRST" : "")
                              << "\n";
                }
                return 2;
            }
        }

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}

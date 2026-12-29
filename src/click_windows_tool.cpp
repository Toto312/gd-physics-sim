#include "gd/click_windows.hpp"
#include "gd/level_loader.hpp"
#include "gd/replay.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

void printUsage() {
    std::cout
        << "GD 2.2091 Offline Click Windows & Frame-Perfect Analyzer\n"
        << "Usage:\n"
        << "  gd_click_windows --level <level.txt|level.gmd> --replay <macro.gdr2> [options]\n"
        << "  gd_click_windows --local <CCLocalLevels.dat> <name|index> --replay <macro.gdr2> [options]\n\n"
        << "Options:\n"
        << "  --offset K              Shift replay input ticks by K (e.g. -1 for ClickWindows)\n"
        << "  --max-search N          Max ticks to search early/late per click (default: 40)\n"
        << "  --lookahead N           Verify survival for N ticks after each click (default: 0 = full level)\n"
        << "  --releases              Also analyze button release windows (useful for Ship/Wave/Robot)\n"
        << "  --shift-pair            Shift press+release pair together when sweeping a press\n"
        << "  --recenter              Automatically re-center every click inside its safe window\n"
        << "  --export-centered <out> Export re-centered replay to GDR2 file (implies --recenter)\n"
        << "  --csv <out.csv>         Export full click window table to CSV\n";
}

const char* modeStr(gd::GameMode m) {
    switch (m) {
        case gd::GameMode::Cube:   return "Cube";
        case gd::GameMode::Ship:   return "Ship";
        case gd::GameMode::Ball:   return "Ball";
        case gd::GameMode::Ufo:    return "UFO";
        case gd::GameMode::Wave:   return "Wave";
        case gd::GameMode::Robot:  return "Robot";
        case gd::GameMode::Spider: return "Spider";
        case gd::GameMode::Swing:  return "Swing";
    }
    return "Cube";
}

void printReport(const gd::ClickWindowReport& r, const std::string& label) {
    std::cout << "\n=== " << label << " ===\n"
              << "Baseline: " << (r.baselineCompleted ? "COMPLETED (100%)" : (r.baselineSurvived ? "SURVIVED" : "DIED"))
              << " at tick " << r.baselineTicks << " (x=" << std::fixed << std::setprecision(1) << r.baselineFinalX << ")"
              << " | Analyzed " << r.windows.size() << " inputs in " << std::setprecision(2) << r.elapsedMs << " ms\n"
              << "Frame-Perfects (240 Hz, 1 tick): " << r.framePerfects240
              << " | <=60 Hz FP (<=4 ticks): " << r.framePerfects60
              << " | Tightest window: " << r.tightestWindowTicks << " tick(s) ("
              << std::setprecision(2) << (r.tightestWindowTicks * (1000.0 / 240.0)) << " ms)\n\n";

    std::cout << "  #  |  tick | act | mode   |      x | [early..late ] | -E / +L | width |    ms  | flags\n"
              << "-----+-------+-----+--------+--------+----------------+---------+-------+--------+--------\n";
    for (const auto& w : r.windows) {
        std::cout << std::setw(4) << w.inputIndex << " | "
                  << std::setw(5) << w.originalTick << " | "
                  << (w.isPush ? "DN " : "UP ") << " | "
                  << std::left << std::setw(6) << modeStr(w.mode) << std::right << " | "
                  << std::setw(6) << std::setprecision(0) << w.playerX << " | ["
                  << std::setw(5) << w.earliestTick << ".." << std::setw(5) << w.latestTick << "] | "
                  << "-" << std::setw(2) << w.earlyMargin() << "/+" << std::setw(2) << w.lateMargin() << " | "
                  << std::setw(5) << w.windowTicks() << " | "
                  << std::setw(6) << std::setprecision(2) << w.windowMs() << " | ";
        if (w.isFramePerfect240())      std::cout << "FP-240!";
        else if (w.isFramePerfect60())  std::cout << "FP-60";
        else if (w.unboundedEarly && w.unboundedLate) std::cout << "open";
        std::cout << "\n";
    }
}

void saveCsv(const gd::ClickWindowReport& r, const std::string& path) {
    std::ofstream ofs(path);
    if (!ofs) throw std::runtime_error("Failed to open CSV output: " + path);
    ofs << "index,tick,isPush,mode,x,y,earliestTick,latestTick,earlyMargin,lateMargin,windowTicks,windowMs,centeredTick\n";
    ofs << std::fixed << std::setprecision(3);
    for (const auto& w : r.windows) {
        ofs << w.inputIndex << ',' << w.originalTick << ',' << (w.isPush ? 1 : 0) << ','
            << modeStr(w.mode) << ',' << w.playerX << ',' << w.playerY << ','
            << w.earliestTick << ',' << w.latestTick << ','
            << w.earlyMargin() << ',' << w.lateMargin() << ','
            << w.windowTicks() << ',' << w.windowMs() << ',' << w.centeredTick() << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
    std::string levelPath, localDat, localSel, replayPath, csvPath, exportCenteredPath;
    gd::ClickWindowOptions opts;
    bool doRecenter = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            printUsage();
            return 0;
        } else if (a == "--level" && i + 1 < argc) {
            levelPath = argv[++i];
        } else if (a == "--local" && i + 2 < argc) {
            localDat = argv[++i];
            localSel = argv[++i];
        } else if (a == "--replay" && i + 1 < argc) {
            replayPath = argv[++i];
        } else if (a == "--offset" && i + 1 < argc) {
            opts.tickOffset = std::stoi(argv[++i]);
        } else if (a == "--max-search" && i + 1 < argc) {
            opts.maxSearchTicks = std::stoi(argv[++i]);
        } else if (a == "--lookahead" && i + 1 < argc) {
            opts.lookaheadTicks = std::stoi(argv[++i]);
        } else if (a == "--releases") {
            opts.includeReleases = true;
        } else if (a == "--shift-pair") {
            opts.shiftPair = true;
        } else if (a == "--recenter") {
            doRecenter = true;
        } else if (a == "--export-centered" && i + 1 < argc) {
            exportCenteredPath = argv[++i];
            doRecenter = true;
        } else if (a == "--csv" && i + 1 < argc) {
            csvPath = argv[++i];
        } else {
            std::cerr << "Unknown argument: " << a << "\n";
            printUsage();
            return 1;
        }
    }

    if ((levelPath.empty() && localDat.empty()) || replayPath.empty()) {
        printUsage();
        return 1;
    }

    try {
        gd::LoadedLevel loaded;
        if (!localDat.empty()) {
            bool isNum = !localSel.empty() && std::all_of(localSel.begin(), localSel.end(), ::isdigit);
            loaded = isNum
                ? gd::loadLocalLevelByIndex(localDat, std::stoi(localSel))
                : gd::loadLocalLevelByName(localDat, localSel);
        } else {
            loaded = gd::loadLevelFromFile(levelPath);
        }

        auto replay = gd::loadReplayFromFile(replayPath);
        std::cout << "Level: " << loaded.name << " (" << loaded.level.objects.size() << " physics objs) | "
                  << "Replay: " << replayPath << " (" << replay.inputs.size() << " inputs, fps=" << replay.framerate << ")\n";

        if (doRecenter) {
            auto res = gd::recenterReplay(loaded.level, replay, opts);
            printReport(res.beforeReport, "Original Replay Click Windows");
            printReport(res.afterReport, "Re-Centered Replay Click Windows");
            std::cout << "\nInputs centered: " << res.inputsMoved << "\n";
            if (!exportCenteredPath.empty()) {
                gd::saveGdr2(res.centeredReplay, exportCenteredPath);
                std::cout << "Saved re-centered GDR2 replay to: " << exportCenteredPath << "\n";
            }
            if (!csvPath.empty()) {
                saveCsv(res.afterReport, csvPath);
                std::cout << "Saved CSV to: " << csvPath << "\n";
            }
        } else {
            auto report = gd::analyzeClickWindows(loaded.level, replay, opts);
            printReport(report, "Click Windows Analysis (240 Hz)");
            if (!csvPath.empty()) {
                saveCsv(report, csvPath);
                std::cout << "Saved CSV to: " << csvPath << "\n";
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}

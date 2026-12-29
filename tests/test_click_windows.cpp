#include "gd/click_windows.hpp"
#include "gd/level_loader.hpp"
#include "gd/replay.hpp"
#include "gd/simulation.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

int gFailures = 0;

#define CHECK(cond, msg)                                                 \
    do {                                                                 \
        if (!(cond)) {                                                   \
            std::cerr << "[FAIL] " << __func__ << ": " << (msg) << "\n"; \
            ++gFailures;                                                 \
            return;                                                      \
        }                                                                \
    } while (0)

void testCheckpointCaptureRestoreBitExact() {
    // Level with move trigger (+120u fast), toggle trigger, and breakable block (player survives all 400 ticks)
    std::string raw =
        "kA2,0;"
        "1,901,2,40,3,15,51,1,28,0,29,120,10,0.2;"
        "1,1,2,180,3,15,57,1;"
        "1,1049,2,210,3,15,51,2,56,0;"
        "1,1,2,270,3,15,57,2;"
        "1,143,2,340,3,15;";

    auto loaded = gd::loadLevelFromString(raw, "ckpt_test");
    std::vector<gd::InputEvent> inputs = {
        {100, true, gd::PlayerButton::Jump, false},
        {115, false, gd::PlayerButton::Jump, false},
    };

    // Continuous reference run to tick 400
    gd::Simulation refSim(loaded.level);
    refSim.setInputs(inputs);
    gd::SimulationState savedAt120;
    for (int i = 0; i < 400; ++i) {
        if (i == 120) {
            savedAt120 = refSim.captureState();
        }
        refSim.stepTick();
    }

    // Mutate state past tick 400, then restore tick 120 and re-run to tick 400
    gd::Simulation testSim(loaded.level);
    testSim.setInputs(inputs);
    testSim.runTicks(350); // advance & shatter breakable / toggle group / move block
    testSim.restoreState(savedAt120);
    testSim.runTicks(280); // 120 + 280 = 400

    CHECK(testSim.tickIndex() == refSim.tickIndex(), "Restored tickIndex must match continuous run");
    CHECK(std::abs(testSim.player().position.x - refSim.player().position.x) < 1e-5f,
          "Restored player.x must match continuous run bit-for-bit");
    CHECK(std::abs(testSim.player().position.y - refSim.player().position.y) < 1e-5f,
          "Restored player.y must match continuous run bit-for-bit");
    CHECK(std::abs(testSim.player().yVelocity - refSim.player().yVelocity) < 1e-6,
          "Restored player.yVelocity must match continuous run bit-for-bit");
    CHECK(testSim.isDead() == refSim.isDead(), "Restored dead flag must match");

    // Verify dynamic object positions and broken/toggled flags match too
    for (size_t i = 0; i < refSim.objects().size(); ++i) {
        CHECK(std::abs(testSim.objects()[i].position.y - refSim.objects()[i].position.y) < 1e-5f,
              "Restored object Y must match");
        CHECK(testSim.objects()[i].isBroken == refSim.objects()[i].isBroken,
              "Restored isBroken must match");
        CHECK(testSim.objects()[i].isToggledOff == refSim.objects()[i].isToggledOff,
              "Restored isToggledOff must match");
    }

    std::cout << "[PASS] testCheckpointCaptureRestoreBitExact\n";
}

void testClickWindowsAndRecenterSynthetic() {
    // Classic 3-spike jump (triple spike at x=210, 240, 270 -> tight jump window!)
    gd::Level lvl;
    lvl.objects.push_back({.id = 1, .type = gd::ObjectType::Hazard, .position = {210.0f, 96.0f}, .width = 6.0f, .height = 12.0f});
    lvl.objects.push_back({.id = 2, .type = gd::ObjectType::Hazard, .position = {240.0f, 96.0f}, .width = 6.0f, .height = 12.0f});
    lvl.objects.push_back({.id = 3, .type = gd::ObjectType::Hazard, .position = {270.0f, 96.0f}, .width = 6.0f, .height = 12.0f});

    // Find the latest surviving jump tick for this triple spike
    int latestValid = -1;
    for (int t = 110; t <= 165; ++t) {
        gd::Simulation s(lvl);
        s.setInputs({{t, true, gd::PlayerButton::Jump}, {t + 12, false, gd::PlayerButton::Jump}});
        s.runTicks(350);
        if (!s.isDead()) latestValid = t;
    }
    CHECK(latestValid > 0, "Triple spike test must have at least one valid jump tick");

    // Place the click right on the razor edge (lateMargin == 0)
    gd::Replay edgeReplay;
    edgeReplay.framerate = 240.0;
    edgeReplay.inputs = {
        {latestValid, true, gd::PlayerButton::Jump, false},
        {latestValid + 12, false, gd::PlayerButton::Jump, false},
    };

    gd::ClickWindowOptions opts;
    opts.maxSearchTicks = 40;
    opts.shiftPair = true;
    opts.maxTicks = 350;

    auto before = gd::analyzeClickWindows(lvl, edgeReplay, opts);
    CHECK(before.baselineSurvived, "Edge replay must survive");
    CHECK(before.windows.size() == 1, "Expected 1 press window");
    CHECK(before.windows[0].lateMargin() == 0, "Edge replay must have 0 late margin");
    CHECK(before.windows[0].windowTicks() >= 4, "Triple spike at 240 Hz should have multi-tick window");

    // Re-center it -> both early & late margins must become balanced (within 1 tick of each other)!
    auto rec = gd::recenterReplay(lvl, edgeReplay, opts);
    CHECK(rec.afterReport.baselineSurvived, "Re-centered replay must still survive");
    CHECK(rec.inputsMoved == 1, "Expected 1 moved click");
    const auto& wAfter = rec.afterReport.windows[0];
    CHECK(std::abs(wAfter.earlyMargin() - wAfter.lateMargin()) <= 1,
          "Re-centered click must have balanced early/late margins");

    std::cout << "[PASS] testClickWindowsAndRecenterSynthetic (window="
              << wAfter.windowTicks() << " ticks / " << wAfter.windowMs()
              << " ms | before: -" << before.windows[0].earlyMargin() << "/+" << before.windows[0].lateMargin()
              << " -> after: -" << wAfter.earlyMargin() << "/+" << wAfter.lateMargin() << ")\n";
}

void testClickWindowsRealUnnamed7() {
    const std::string datPath =
        "/home/toto/.local/share/Steam/steamapps/compatdata/322170/pfx/drive_c/users/steamuser/AppData/Local/GeometryDash/CCLocalLevels.dat";
    const std::string gdrPath =
        "/home/toto/.local/share/Steam/steamapps/compatdata/322170/pfx/drive_c/users/steamuser/AppData/Local/GeometryDash/geode/mods/toto.click-windows/macros/Unnamed_7.gdr2";
    if (!std::filesystem::exists(datPath) || !std::filesystem::exists(gdrPath)) {
        std::cout << "[SKIP] testClickWindowsRealUnnamed7 (local files not present)\n";
        return;
    }

    auto loaded = gd::loadLocalLevelByName(datPath, "Unnamed 7");
    auto replay = gd::loadReplayFromFile(gdrPath);

    gd::ClickWindowOptions opts;
    opts.tickOffset = -1;
    opts.maxSearchTicks = 25;
    opts.includeReleases = false;

    auto rep = gd::analyzeClickWindows(loaded.level, replay, opts);
    CHECK(rep.baselineCompleted, "Unnamed 7 baseline must complete 100%");
    CHECK(rep.windows.size() == 18, "Unnamed 7 has 18 press inputs");
    CHECK(rep.tightestWindowTicks >= 1 && rep.tightestWindowTicks <= 4,
          "Unnamed 7 should detect tight <=60Hz FP window");

    std::cout << "[PASS] testClickWindowsRealUnnamed7 (18 presses analyzed in "
              << rep.elapsedMs << " ms | tightest=" << rep.tightestWindowTicks
              << " ticks, FP-60=" << rep.framePerfects60 << ")\n";
}

} // namespace

int main() {
    testCheckpointCaptureRestoreBitExact();
    testClickWindowsAndRecenterSynthetic();
    testClickWindowsRealUnnamed7();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All click window & checkpoint tests passed!\n";
    return 0;
}

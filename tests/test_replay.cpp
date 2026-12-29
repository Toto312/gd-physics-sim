#include "gd/level_loader.hpp"
#include "gd/replay.hpp"
#include "gd/simulation.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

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

void testGdr2BinaryRoundTripClassicDualPlatformer() {
    // 1) Classic 2-player Dual replay with deaths
    {
        gd::Replay orig;
        orig.author = "toto";
        orig.description = "Dual 240Hz test";
        orig.botName = "Eclipse";
        orig.botVersion = "2";
        orig.levelId = 1;
        orig.levelName = "Stereo Madness";
        orig.duration = 12.5f;
        orig.gameVersion = 22091;
        orig.framerate = 240.0;
        orig.seed = 42;
        orig.coins = 3;
        orig.ldm = true;
        orig.platformer = false;
        orig.deaths = {100, 350, 900};
        orig.inputs = {
            {10, true, gd::PlayerButton::Jump, false},
            {20, false, gd::PlayerButton::Jump, false},
            {15, true, gd::PlayerButton::Jump, true},
            {45, false, gd::PlayerButton::Jump, true},
            {300, true, gd::PlayerButton::Jump, false},
            {310, false, gd::PlayerButton::Jump, false},
        };

        auto bytes = gd::serializeGdr2(orig);
        CHECK(bytes.size() > 20 && bytes[0] == 'G' && bytes[1] == 'D' && bytes[2] == 'R',
              "GDR2 must start with magic 'GDR'");

        auto parsed = gd::loadReplayFromBytes(bytes);
        CHECK(parsed.formatVersion == 2, "Format version should be 2");
        CHECK(parsed.author == "toto", "Author mismatch");
        CHECK(parsed.botName == "Eclipse", "Bot name mismatch");
        CHECK(parsed.levelId == 1 && parsed.levelName == "Stereo Madness", "Level info mismatch");
        CHECK(std::abs(parsed.duration - 12.5f) < 1e-4f, "Duration float BE mismatch");
        CHECK(std::abs(parsed.framerate - 240.0) < 1e-6, "Framerate double BE mismatch");
        CHECK(parsed.seed == 42 && parsed.coins == 3 && parsed.ldm && !parsed.platformer, "Metadata flags mismatch");
        CHECK(parsed.deaths.size() == 3 && parsed.deaths[0] == 100 && parsed.deaths[1] == 350 && parsed.deaths[2] == 900,
              "Delta-encoded deaths mismatch");
        CHECK(parsed.inputs.size() == 6, "Expected 6 inputs");
        // Verify sorted order merged P1 + P2 correctly
        CHECK(parsed.inputs[0].tick == 10 && !parsed.inputs[0].isPlayer2 && parsed.inputs[0].isPush, "Input 0 mismatch");
        CHECK(parsed.inputs[1].tick == 15 && parsed.inputs[1].isPlayer2 && parsed.inputs[1].isPush, "Input 1 mismatch");
        CHECK(parsed.inputs[2].tick == 20 && !parsed.inputs[2].isPlayer2 && !parsed.inputs[2].isPush, "Input 2 mismatch");
        CHECK(parsed.inputs[3].tick == 45 && parsed.inputs[3].isPlayer2 && !parsed.inputs[3].isPush, "Input 3 mismatch");
        CHECK(parsed.inputs[4].tick == 300 && !parsed.inputs[4].isPlayer2 && parsed.inputs[4].isPush, "Input 4 mismatch");
        CHECK(parsed.inputs[5].tick == 310 && !parsed.inputs[5].isPlayer2 && !parsed.inputs[5].isPush, "Input 5 mismatch");
    }

    // 2) Platformer replay with Left/Right/Jump buttons
    {
        gd::Replay plat;
        plat.platformer = true;
        plat.framerate = 240.0;
        plat.inputs = {
            {0, true, gd::PlayerButton::Right, false},
            {50, true, gd::PlayerButton::Jump, false},
            {70, false, gd::PlayerButton::Jump, false},
            {120, false, gd::PlayerButton::Right, false},
            {130, true, gd::PlayerButton::Left, false},
            {200, false, gd::PlayerButton::Left, false},
        };
        auto parsed = gd::loadReplayFromBytes(gd::serializeGdr2(plat));
        CHECK(parsed.platformer, "Platformer flag should round-trip");
        CHECK(parsed.inputs.size() == 6, "Expected 6 platformer inputs");
        CHECK(parsed.inputs[0].button == gd::PlayerButton::Right && parsed.inputs[0].isPush, "Right press mismatch");
        CHECK(parsed.inputs[1].button == gd::PlayerButton::Jump && parsed.inputs[1].tick == 50, "Jump press mismatch");
        CHECK(parsed.inputs[4].button == gd::PlayerButton::Left && parsed.inputs[4].tick == 130, "Left press mismatch");
    }

    std::cout << "[PASS] testGdr2BinaryRoundTripClassicDualPlatformer\n";
}

void testGdr1JsonMsgPackAndTextMacros() {
    // 1) GDR1 JSON with 60 FPS -> automatic 240 Hz scaling (frame * 4)
    {
        std::string jsonStr = R"({
            "version": 1.0,
            "author": "gdplayer",
            "description": "60fps test",
            "duration": 5.0,
            "gameVersion": 22091,
            "framerate": 60.0,
            "seed": 0,
            "coins": 1,
            "ldm": false,
            "bot": {"name": "xdBot", "version": "1.2"},
            "level": {"id": 3, "name": "Polargeist"},
            "inputs": [
                {"frame": 10, "btn": 1, "2p": false, "down": true},
                {"frame": 15, "btn": 1, "2p": false, "down": false},
                {"frame": 25, "btn": 3, "2p": true, "down": true}
            ]
        })";
        std::vector<uint8_t> bytes(jsonStr.begin(), jsonStr.end());
        auto rep = gd::loadReplayFromBytes(bytes);
        CHECK(rep.formatVersion == 1, "GDR1 JSON version mismatch");
        CHECK(rep.botName == "xdBot" && rep.levelName == "Polargeist", "GDR1 JSON metadata mismatch");
        CHECK(rep.inputs.size() == 3, "Expected 3 JSON inputs");
        CHECK(rep.inputs[0].tick == 40 && rep.inputs[0].isPush, "60fps frame 10 -> 240Hz tick 40");
        CHECK(rep.inputs[1].tick == 60 && !rep.inputs[1].isPush, "60fps frame 15 -> 240Hz tick 60");
        CHECK(rep.inputs[2].tick == 100 && rep.inputs[2].button == gd::PlayerButton::Right && rep.inputs[2].isPlayer2,
              "60fps P2 Right input mismatch");
    }

    // 2) GDR1 MessagePack binary map: {"framerate": 240, "inputs": [{"frame": 12, "btn": 1, "2p": false, "down": true}]}
    {
        auto pushFixStr = [](std::vector<uint8_t>& out, const std::string& s) {
            out.push_back(static_cast<uint8_t>(0xA0u | s.size()));
            out.insert(out.end(), s.begin(), s.end());
        };
        std::vector<uint8_t> mp;
        mp.push_back(0x82); // fixmap(2)
        pushFixStr(mp, "framerate");
        mp.push_back(0xCC); mp.push_back(240); // uint8 240
        pushFixStr(mp, "inputs");
        mp.push_back(0x91); // fixarray(1)
        mp.push_back(0x84); // fixmap(4)
        pushFixStr(mp, "frame"); mp.push_back(12); // pos fixint 12
        pushFixStr(mp, "btn");   mp.push_back(1);
        pushFixStr(mp, "2p");    mp.push_back(0xC2); // false
        pushFixStr(mp, "down");  mp.push_back(0xC3); // true

        auto rep = gd::loadReplayFromBytes(mp);
        CHECK(rep.formatVersion == 1, "MsgPack must parse as GDR1");
        CHECK(rep.inputs.size() == 1, "Expected 1 MsgPack input");
        CHECK(rep.inputs[0].tick == 12 && rep.inputs[0].isPush && !rep.inputs[0].isPlayer2,
              "MsgPack input values mismatch");
    }

    // 3) Plain text / CSV macro
    {
        std::string txt = "# comment\ntick,down,btn,p2\n100,1\n110,0\n200 1 1 1\n";
        std::vector<uint8_t> bytes(txt.begin(), txt.end());
        auto rep = gd::loadReplayFromBytes(bytes);
        CHECK(rep.inputs.size() == 3, "Expected 3 text macro inputs");
        CHECK(rep.inputs[0].tick == 100 && rep.inputs[0].isPush, "Text input 0 mismatch");
        CHECK(rep.inputs[1].tick == 110 && !rep.inputs[1].isPush, "Text input 1 mismatch");
        CHECK(rep.inputs[2].tick == 200 && rep.inputs[2].isPlayer2, "Text input 2 mismatch");
    }

    std::cout << "[PASS] testGdr1JsonMsgPackAndTextMacros\n";
}

void testTickByTickValidatorAndAutoAlign() {
    gd::Level lvl;
    lvl.objects.push_back({.id = 1, .type = gd::ObjectType::Hazard, .position = {200.0f, 96.0f}, .width = 6.0f, .height = 12.0f});

    gd::Replay rep;
    rep.inputs = {
        {100, true, gd::PlayerButton::Jump, false},
        {112, false, gd::PlayerButton::Jump, false},
    };

    // Run simulation and save trace CSV to /tmp
    gd::Simulation sim(lvl);
    sim.setInputs(rep.inputs);
    std::vector<gd::TickSnapshot> simTrace;
    sim.runTicks(300, &simTrace);
    CHECK(!sim.isDead(), "Reference run should clear the spike");

    std::string csvPath = "/tmp/gd_test_ref_trace.csv";
    gd::saveTraceCsv(simTrace, csvPath);
    auto refTrace = gd::loadReferenceTraceCsv(csvPath);
    CHECK(refTrace.size() == simTrace.size(), "CSV trace round-trip size mismatch");

    // 1) Identical trace -> exact 0.0 error, passed() == true
    auto okReport = gd::compareWithReferenceTrace(simTrace, refTrace, 0.01f);
    CHECK(okReport.passed(), "Identical trace must pass 0.01u tolerance");
    CHECK(okReport.maxErrX < 1e-4f && okReport.maxErrY < 1e-4f && okReport.maxErrVy < 1e-4,
          "Identical trace errors must be ~0");

    // 2) Inject 0.025u Y error at tick 150 -> detector catches exact tick 150!
    auto perturbed = refTrace;
    perturbed[149].y += 0.025f; // tick 150 (1-based snapshot index 149)
    auto divReport = gd::compareWithReferenceTrace(simTrace, perturbed, 0.01f);
    CHECK(!divReport.passed(), "0.025u error must fail 0.01u tolerance");
    CHECK(divReport.firstDivergenceTick == 150, "Must catch divergence at exact tick 150");
    CHECK(std::abs(divReport.maxErrY - 0.025f) < 1e-3f, "maxErrY must report ~0.025");
    CHECK(!divReport.divergenceContext.empty(), "Must populate context window around divergence");

    // 3) Auto-align: shift replay by -2 ticks and verify findBestTickOffset recovers +2!
    gd::Replay shiftedRep = rep;
    shiftedRep.inputs = rep.shiftedInputs(-2);
    int bestOff = gd::findBestTickOffset(lvl, shiftedRep, refTrace, -4, 4, 0.01f);
    CHECK(bestOff == 2, "findBestTickOffset should recover exact +2 tick shift");

    std::filesystem::remove(csvPath);
    std::cout << "[PASS] testTickByTickValidatorAndAutoAlign\n";
}

void testRealStereoMadnessGdr2Replay() {
    const std::string smPath = "/home/toto/.local/share/Steam/steamapps/common/Geometry Dash/Resources/levels/1.txt";
    if (!std::filesystem::exists(smPath)) {
        std::cout << "[SKIP] testRealStereoMadnessGdr2Replay (Stereo Madness 1.txt not present)\n";
        return;
    }

    auto loaded = gd::loadLevelFromFile(smPath);
    CHECK(loaded.level.objects.size() >= 1350, "Stereo Madness should load ~1400 real physics objects (skipping ID 5 deco)");

    // Record a real GDR2 replay file that clears the first two spike sections of Stereo Madness
    gd::Replay smReplay;
    smReplay.levelId = 1;
    smReplay.levelName = "Stereo Madness";
    smReplay.framerate = 240.0;
    smReplay.inputs = {
        {355, true, gd::PlayerButton::Jump, false},
        {370, false, gd::PlayerButton::Jump, false},
        {700, true, gd::PlayerButton::Jump, false},
        {715, false, gd::PlayerButton::Jump, false},
    };

    std::string gdrPath = "/tmp/gd_test_sm.gdr2";
    gd::saveGdr2(smReplay, gdrPath);
    auto reloaded = gd::loadReplayFromFile(gdrPath);
    std::filesystem::remove(gdrPath);

    gd::Simulation sim(loaded.level);
    sim.setInputs(reloaded.inputs);
    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(1000, &trace);

    CHECK(!sim.isDead(), "Stereo Madness GDR2 replay must survive past tick 1000");
    CHECK(sim.player().position.x > 1250.0f, "Player must advance past x=1250 on Stereo Madness");

    std::cout << "[PASS] testRealStereoMadnessGdr2Replay (tick=" << sim.tickIndex()
              << ", x=" << sim.player().position.x << ", y=" << sim.player().position.y << ")\n";
}

void testRotatedWideSlopeTransformAndUnnamed7Gdr2() {
    // Regression test for Cocos2d-x flip-before-rotation order & 90/270-deg dimension swap on wide slopes (ID 1744)
    {
        // rot=-90 + flipY=1 -> CeilingUphill (30x60)
        // rot=-270 + flipY=1 -> FloorUphill (30x60)
        // rot=-90 + flipY=0 -> CeilingDownhill (30x60)
        // rot=-270 + flipY=0 -> FloorDownhill (30x60)
        std::string lvlStr =
            "kA2,0;"
            "1,1744,2,100,3,90,5,1,6,-90;"
            "1,1744,2,200,3,30,5,1,6,-270;"
            "1,1744,2,300,3,150,6,-90;"
            "1,1744,2,400,3,90,6,-270;";
        auto loaded = gd::loadLevelFromString(lvlStr, "wide_slope_rot");
        CHECK(loaded.level.objects.size() == 4, "Expected 4 wide slopes");
        for (const auto& o : loaded.level.objects) {
            CHECK(std::abs(o.width - 30.0f) < 0.01f && std::abs(o.height - 60.0f) < 0.01f,
                  "90/270-deg rotated wide slope 1744 must swap 60x30 -> 30x60");
        }
        CHECK(loaded.level.objects[0].slopeDir == gd::SlopeDirection::CeilingUphill,   "flipY=1, rot=-90 -> CeilingUphill");
        CHECK(loaded.level.objects[1].slopeDir == gd::SlopeDirection::FloorUphill,     "flipY=1, rot=-270 -> FloorUphill");
        CHECK(loaded.level.objects[2].slopeDir == gd::SlopeDirection::CeilingDownhill, "flipY=0, rot=-90 -> CeilingDownhill");
        CHECK(loaded.level.objects[3].slopeDir == gd::SlopeDirection::FloorDownhill,   "flipY=0, rot=-270 -> FloorDownhill");
    }

    const std::string datPath =
        "/home/toto/.local/share/Steam/steamapps/compatdata/322170/pfx/drive_c/users/steamuser/AppData/Local/GeometryDash/CCLocalLevels.dat";
    const std::string gdrPath =
        "/home/toto/.local/share/Steam/steamapps/compatdata/322170/pfx/drive_c/users/steamuser/AppData/Local/GeometryDash/geode/mods/toto.click-windows/macros/Unnamed_7.gdr2";
    if (!std::filesystem::exists(datPath) || !std::filesystem::exists(gdrPath)) {
        std::cout << "[PASS] testRotatedWideSlopeTransformAndUnnamed7Gdr2 (local Unnamed 7 skipped)\n";
        return;
    }

    auto loaded = gd::loadLocalLevelByName(datPath, "Unnamed 7");
    auto replay = gd::loadReplayFromFile(gdrPath);

    gd::Simulation sim(loaded.level);
    sim.setInputs(replay.shiftedInputs(-1));
    sim.runTicks(2850);

    CHECK(!sim.isDead(), "Real Unnamed_7.gdr2 replay (offset -1) must complete Unnamed 7 without dying");
    CHECK(sim.player().position.x > 3600.0f, "Unnamed 7 must reach 100% past x=3600");

    std::cout << "[PASS] testRotatedWideSlopeTransformAndUnnamed7Gdr2 (Unnamed 7 100%! x="
              << sim.player().position.x << ", y=" << sim.player().position.y << ")\n";
}

} // namespace

int main() {
    testGdr2BinaryRoundTripClassicDualPlatformer();
    testGdr1JsonMsgPackAndTextMacros();
    testTickByTickValidatorAndAutoAlign();
    testRealStereoMadnessGdr2Replay();
    testRotatedWideSlopeTransformAndUnnamed7Gdr2();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All replay & validation tests passed!\n";
    return 0;
}

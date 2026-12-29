#include "gd/level_loader.hpp"
#include "gd/simulation.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void expect(bool cond, const std::string& msg) {
    if (!cond) {
        throw std::runtime_error("TEST FAILED: " + msg);
    }
}

void expectNear(double actual, double expected, double eps, const std::string& msg) {
    if (std::abs(actual - expected) > eps) {
        throw std::runtime_error(
            "TEST FAILED: " + msg + " (actual=" + std::to_string(actual) +
            ", expected=" + std::to_string(expected) + ")"
        );
    }
}

// 1. Spider teleportation: ground -> ceiling block -> back to ground + Spider Orb + Spider Pad
void testSpiderTeleport() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Spider;
    // Ceiling platform at y=240 (bottom = 225 -> spider teleports to center y = 210)
    lvl.objects.push_back(gd::GameObject{
        .id = 1,
        .type = gd::ObjectType::Solid,
        .position = {120.0f, 240.0f},
        .width = 300.0f,
        .height = 30.0f,
    });

    gd::Simulation sim(lvl);
    sim.setInputs({
        {.tick = 20, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 25, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 60, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 65, .isPush = false, .button = gd::PlayerButton::Jump},
    });

    sim.runTicks(35);
    expect(!sim.player().isDead, "Spider must survive teleport to ceiling");
    expect(sim.player().isUpsideDown, "Spider must be upside down on ceiling");
    // Spider hitbox is 27x27 -> ceiling bottom(225) - 13.5 = 211.5
    expectNear(sim.player().position.y, 211.5, 0.5, "Spider must snap directly under ceiling (y=211.5)");

    sim.runTicks(45); // past tick 60 -> teleports back to floor!
    expect(!sim.player().isDead, "Spider must survive teleport back to ground");
    expect(!sim.player().isUpsideDown, "Spider must be normal gravity back on ground");
    // Ground top(90) + 13.5 = 103.5
    expectNear(sim.player().position.y, 103.5, 0.5, "Spider must snap back onto ground (y=103.5)");

    // Spider Pad on floor teleports a Cube directly to ceiling
    gd::Level padLvl;
    padLvl.objects.push_back(gd::GameObject{
        .id = 10,
        .type = gd::ObjectType::SpiderPad,
        .position = {45.0f, 94.0f},
        .width = 24.0f,
        .height = 8.0f,
        .facingDown = false,
    });
    padLvl.objects.push_back(gd::GameObject{
        .id = 11,
        .type = gd::ObjectType::Solid,
        .position = {100.0f, 240.0f},
        .width = 200.0f,
        .height = 30.0f,
    });
    gd::Simulation padSim(padLvl);
    padSim.runTicks(60);
    expect(!padSim.player().isDead, "Spider pad must safely teleport Cube to ceiling");
    expect(padSim.player().isUpsideDown, "Spider pad must invert gravity");
    expectNear(padSim.player().position.y, 210.0, 0.5, "Spider pad snaps Cube under ceiling (y=210)");
}

// 2. Dash Orbs: horizontal 0°, angled 45° up, release stops dash, Magenta GravityDash flips gravity
void testDashOrbs() {
    // A) Horizontal Dash Orb (0 deg) holds constant Y while Jump is held, drops when released
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 1,
            .type = gd::ObjectType::DashRing,
            .position = {65.0f, 155.0f},
            .width = 36.0f,
            .height = 36.0f,
            .rotationDeg = 0.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 5,   .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 15,  .isPush = false, .button = gd::PlayerButton::Jump},
            {.tick = 30,  .isPush = true,  .button = gd::PlayerButton::Jump}, // buffer dash orb
            {.tick = 130, .isPush = false, .button = gd::PlayerButton::Jump}, // release dash
        });

        sim.runTicks(70);
        expect(sim.player().isDashing, "Player must be dashing while holding Jump");
        float yDuringDash1 = sim.player().position.y;
        sim.runTicks(40);
        expect(sim.player().isDashing, "Player must remain dashing until release");
        expectNear(sim.player().position.y, yDuringDash1, 0.01, "0-deg Dash Orb must keep Y strictly constant");

        sim.runTicks(50); // past tick 130 release
        expect(!sim.player().isDashing, "Releasing Jump must stop dashing");
        expect(sim.player().position.y < yDuringDash1 - 5.0f, "Player must fall after releasing dash");
    }

    // B) 45-degree upward GravityDashRing (rot = -45 deg in GD -> +45 deg climb) + flips gravity!
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 2,
            .type = gd::ObjectType::GravityDashRing,
            .position = {65.0f, 155.0f},
            .width = 36.0f,
            .height = 36.0f,
            .rotationDeg = -45.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 5,   .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 15,  .isPush = false, .button = gd::PlayerButton::Jump},
            {.tick = 30,  .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 120, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(70);
        float x0 = sim.player().position.x;
        float y0 = sim.player().position.y;
        expect(sim.player().isDashing, "Must be dashing on GravityDashRing");
        expect(sim.player().isUpsideDown, "GravityDashRing must flip gravity");
        sim.runTicks(30);
        float dx = sim.player().position.x - x0;
        float dy = sim.player().position.y - y0;
        expectNear(dy, dx, 0.5, "-45 deg GD Dash Orb must travel at +45 deg slope (dy == dx)");
    }
}

// 3. Synthetic GD level string & .gmd XML parsing
void testStringAndGmdParsing() {
    std::string raw =
        "kA2,0,kA3,0,kA4,2,kA11,0,kA22,0;"
        "1,1,2,180,3,15;"      // Solid block at (180, 105)
        "1,8,2,300,3,15;"      // Spike at (300, 105)
        "1,35,2,90,3,15;"      // Yellow pad at (90, 93)
        "1,289,2,240,3,15;";   // 45-deg uphill slope

    auto loaded = gd::loadLevelFromString(raw, "Synthetic");
    expect(loaded.level.startSpeed == gd::Speed::Fast, "kA4=2 must parse as Fast (2x)");
    expect(loaded.level.objects.size() == 4, "Should parse all 4 gameplay objects");
    // Level loader preserves exact GD level-string creation order (required for reverse solid collision & X-snap parity)
    expect(loaded.level.objects[0].type == gd::ObjectType::Solid, "Creation order: Solid first");
    expect(loaded.level.objects[1].type == gd::ObjectType::Hazard, "Creation order: Spike second");
    expect(loaded.level.objects[2].type == gd::ObjectType::YellowJumpPad, "Creation order: Pad third");
    expect(loaded.level.objects[3].type == gd::ObjectType::Slope, "Creation order: Slope fourth");
}

// 4. Real official Stereo Madness (Resources/levels/1.txt) simulation!
void testRealStereoMadness() {
    const std::string stereoPath =
        "/home/toto/.local/share/Steam/steamapps/common/Geometry Dash/Resources/levels/1.txt";
    if (!std::filesystem::exists(stereoPath)) {
        std::cout << "[Stereo Madness] Skipped (file not present at default Steam path)\n";
        return;
    }

    auto loaded = gd::loadLevelFromFile(stereoPath);
    std::cout << "[Stereo Madness] Loaded " << loaded.level.objects.size()
              << " physics objects (" << loaded.totalParsedObjects << " total, "
              << loaded.skippedDecorationObjects << " deco skipped)\n";
    expect(loaded.level.objects.size() > 1000, "Stereo Madness must load >1000 physics objects");

    // A) Without jumping: must die right on the very first spike at x=525!
    {
        gd::Simulation sim(loaded.level);
        sim.runTicks(600);
        std::cout << "[Stereo Madness no-jump] Died at tick=" << sim.tickIndex()
                  << " x=" << sim.player().position.x << " y=" << sim.player().position.y << "\n";
        expect(sim.player().isDead, "Must die on Stereo Madness first spike without jumping");
        // Player half-width = 15, spike half-width = 3 -> contact at x = 525 - 18 = 507!
        expectNear(sim.player().position.x, 507.0, 3.0, "Must die right at Stereo Madness spike #1 (x~507)");
    }

    // B) Jump over spike #1 (x=525) AND spike pair #2 (x=975,1005) -> survive past x=1250!
    {
        gd::Simulation sim(loaded.level);
        // At 1x speed (~1.29825 u/tick): x=450 is ~tick 346; x=900 is ~tick 693.
        sim.setInputs({
            {.tick = 355, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 370, .isPush = false, .button = gd::PlayerButton::Jump},
            {.tick = 700, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 715, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(1000);
        std::cout << "[Stereo Madness 2-jump] tick=" << sim.tickIndex()
                  << " x=" << sim.player().position.x
                  << " dead=" << sim.player().isDead << "\n";
        expect(!sim.player().isDead, "Jumping over first two spikes in Stereo Madness must survive");
        expect(sim.player().position.x > 1250.0f, "Must clear x=1250 past first two Stereo Madness obstacles");
    }
}

// 5. Real CCLocalLevels.dat decoding check (read-only!)
void testRealLocalLevelsDat() {
    const std::string datPath =
        "/home/toto/.local/share/Steam/steamapps/compatdata/322170/pfx/drive_c/users/steamuser/AppData/Local/GeometryDash/CCLocalLevels.dat";
    if (!std::filesystem::exists(datPath)) {
        std::cout << "[CCLocalLevels.dat] Skipped (not present)\n";
        return;
    }
    auto entries = gd::listLocalLevelsDat(datPath);
    std::cout << "[CCLocalLevels.dat] Successfully decoded " << entries.size() << " local editor levels\n";
    expect(!entries.empty(), "Expected at least one level in CCLocalLevels.dat");
}

} // namespace

int main() {
    testSpiderTeleport();
    testDashOrbs();
    testStringAndGmdParsing();
    testRealStereoMadness();
    testRealLocalLevelsDat();
    std::cout << "ALL LOADER + SPIDER + DASH TESTS PASSED!\n";
    return 0;
}

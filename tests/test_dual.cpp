#include "gd/level_loader.hpp"
#include "gd/simulation.hpp"

#include <cmath>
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

// 1. Entering DualPortal spawns P2 upside-down, lands on 270u dual ceiling, both jump on 1P input
void testDualPortalMirrorCube() {
    gd::Level lvl;
    lvl.objects.push_back(gd::GameObject{
        .id = 1,
        .type = gd::ObjectType::DualPortal,
        .position = {45.0f, 120.0f},
        .width = 30.0f,
        .height = 75.0f,
    });

    gd::Simulation sim(lvl);
    sim.runTicks(180); // Enter dual around tick 25, P2 falls upward onto ceiling at y = 360 - 15 = 345!

    expect(!sim.isDead(), "Both players must survive entering DualPortal");
    expect(sim.isDualMode(), "Dual mode must be active");
    expectNear(sim.maxPortalY() - sim.minPortalY(), 270.0, 1e-4, "Dual Cube corridor must be 270u");
    expect(!sim.player1().isUpsideDown, "P1 must stay normal gravity");
    expect(sim.player2().isUpsideDown, "P2 must be upside-down");
    expectNear(sim.player1().position.y, 105.0, 0.5, "P1 rests on floor y=105");
    expectNear(sim.player2().position.y, 345.0, 0.5, "P2 rests on dual ceiling y=360-15=345");

    // Single 1P jump input must jump BOTH P1 (upward) and P2 (downward from ceiling)!
    sim.setInputs({
        {.tick = 185, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 195, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    sim.runTicks(45);
    expect(sim.player1().position.y > 140.0f, "P1 must jump upward from floor");
    expect(sim.player2().position.y < 310.0f, "P2 must jump downward from ceiling");
}

// 2. Asymmetric Dual: P1 stays Cube on floor while P2 hits ShipPortal on ceiling
void testAsymmetricDual() {
    gd::Level lvl;
    lvl.startDual = true;
    lvl.objects.push_back(gd::GameObject{
        .id = 2,
        .type = gd::ObjectType::ShipPortal,
        .position = {260.0f, 330.0f}, // Ceiling-only Ship portal -> only P2 hits it!
        .width = 36.0f,
        .height = 84.0f,
    });

    gd::Simulation sim(lvl);
    sim.runTicks(240);

    expect(!sim.isDead(), "Asymmetric dual must survive");
    expect(sim.player1().mode == gd::GameMode::Cube, "P1 stays Cube");
    expect(sim.player2().mode == gd::GameMode::Ship, "P2 becomes Ship");
    expectNear(sim.maxPortalY() - sim.minPortalY(), 300.0, 1e-4, "Dual corridor expands to 300u when P2 enters Ship");
}

// 3. 2-Player Mode: independent inputs for P1 and P2
void testTwoPlayerIndependentInputs() {
    gd::Level lvl;
    lvl.startDual = true;
    lvl.twoPlayerMode = true;

    gd::Simulation sim(lvl);
    sim.runTicks(150); // Let P2 settle on ceiling y=345
    expectNear(sim.player1().position.y, 105.0, 0.5, "P1 on floor");
    expectNear(sim.player2().position.y, 345.0, 0.5, "P2 on ceiling");

    // Only P2 jumps (isPlayer2 = true) -> P1 MUST stay on floor!
    sim.setInputs({
        {.tick = 155, .isPush = true,  .button = gd::PlayerButton::Jump, .isPlayer2 = true},
        {.tick = 165, .isPush = false, .button = gd::PlayerButton::Jump, .isPlayer2 = true},
    });
    sim.runTicks(45);
    expectNear(sim.player1().position.y, 105.0, 0.05, "P1 must NOT jump on P2-only input");
    expect(sim.player2().position.y < 310.0f, "P2 MUST jump on P2-only input");
}

// 4. SoloPortal touched by P2 transfers P2's state (mode/gravity/position) to surviving P1!
void testSoloPortalTouchedByP2() {
    gd::Level lvl;
    lvl.startDual = true;
    // P2 enters Ball on ceiling, then hits SoloPortal on ceiling!
    lvl.objects.push_back(gd::GameObject{
        .id = 10,
        .type = gd::ObjectType::BallPortal,
        .position = {200.0f, 330.0f},
        .width = 36.0f,
        .height = 84.0f,
    });
    lvl.objects.push_back(gd::GameObject{
        .id = 11,
        .type = gd::ObjectType::SoloPortal,
        .position = {320.0f, 330.0f},
        .width = 30.0f,
        .height = 75.0f,
    });

    gd::Simulation sim(lvl);
    sim.runTicks(300);

    expect(!sim.isDead(), "Must survive SoloPortal exit");
    expect(!sim.isDualMode(), "Dual mode must end on SoloPortal");
    expect(sim.player1().mode == gd::GameMode::Ball, "Surviving P1 must inherit P2's Ball mode");
    expect(sim.player1().isUpsideDown, "Surviving P1 must inherit P2's upside-down gravity");
    expect(sim.player1().position.y > 280.0f, "Surviving P1 must inherit P2's ceiling position");
}

// 5. P2 hitting a hazard kills the whole simulation
void testPlayer2HazardDeath() {
    gd::Level lvl;
    lvl.startDual = true;
    // Spike on the dual ceiling (y=360 - 6 = 354)
    lvl.objects.push_back(gd::GameObject{
        .id = 20,
        .type = gd::ObjectType::Hazard,
        .position = {260.0f, 354.0f},
        .width = 6.0f,
        .height = 12.0f,
    });

    gd::Simulation sim(lvl);
    sim.runTicks(300);
    expect(sim.isDead(), "P2 hitting ceiling spike must kill the run");
    expect(sim.player2().isDead, "P2 must be marked dead");
}

// 6. Level loader parses kA8 (startDual), kA10 (twoPlayerMode), and IDs 286/287
void testDualLoaderParsing() {
    std::string raw =
        "kA2,0,kA8,1,kA10,1;"
        "1,286,2,120,3,60;"
        "1,287,2,360,3,60;";
    auto loaded = gd::loadLevelFromString(raw, "DualTest");
    expect(loaded.level.startDual, "kA8=1 must set startDual");
    expect(loaded.level.twoPlayerMode, "kA10=1 must set twoPlayerMode");
    expect(loaded.level.objects.size() == 2, "Must parse DualPortal and SoloPortal");
    expect(loaded.level.objects[0].type == gd::ObjectType::DualPortal, "ID 286 = DualPortal");
    expect(loaded.level.objects[1].type == gd::ObjectType::SoloPortal, "ID 287 = SoloPortal");
}

} // namespace

int main() {
    testDualPortalMirrorCube();
    testAsymmetricDual();
    testTwoPlayerIndependentInputs();
    testSoloPortalTouchedByP2();
    testPlayer2HazardDeath();
    testDualLoaderParsing();
    std::cout << "ALL DUAL MODE TESTS PASSED!\n";
    return 0;
}

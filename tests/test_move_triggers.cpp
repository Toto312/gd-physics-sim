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

// 1. X-line Move trigger lifts a group of solid blocks smoothly with EaseInOut
void testMoveTriggerOffsetAndEasing() {
    gd::Level lvl;

    // Move trigger at x=30: moves Group 1 up by +60u over 0.5s (120 ticks)
    gd::GameObject trig;
    trig.id = 1;
    trig.type = gd::ObjectType::MoveTrigger;
    trig.position = {30.0f, 150.0f};
    trig.moveTrigger = {
        .targetGroupId = 1,
        .offsetX = 0.0f,
        .offsetY = 60.0f,
        .duration = 0.5f,
        .easing = gd::EasingType::EaseInOut,
        .easingRate = 2.0f,
    };
    lvl.objects.push_back(trig);

    // Block in Group 1 at (300, 105) -> should end up at (300, 165)
    gd::GameObject blk;
    blk.id = 2;
    blk.type = gd::ObjectType::Solid;
    blk.position = {300.0f, 105.0f};
    blk.width = 30.0f;
    blk.height = 30.0f;
    blk.groups = {1};
    lvl.objects.push_back(blk);

    gd::Simulation sim(lvl);
    // Run past trigger (x=30 at ~tick 24) + 120 ticks of duration -> tick 160
    sim.runTicks(160);

    expectNear(sim.objects()[1].position.y, 165.0, 0.05, "Group 1 block must move from y=105 to y=165");
}

// 2. Lock to Player X moves a platform alongside the player so the player rides it!
void testLockToPlayerX() {
    gd::Level lvl;

    gd::GameObject trig;
    trig.id = 1;
    trig.type = gd::ObjectType::MoveTrigger;
    trig.position = {0.0f, 150.0f};
    trig.moveTrigger = {
        .targetGroupId = 2,
        .offsetX = 0.0f,
        .offsetY = 0.0f,
        .duration = 1.0f,
        .lockToPlayerX = true,
        .moveModX = 1.0f,
    };
    lvl.objects.push_back(trig);

    gd::GameObject blk;
    blk.id = 2;
    blk.type = gd::ObjectType::Solid;
    blk.position = {100.0f, 200.0f};
    blk.groups = {2};
    lvl.objects.push_back(blk);

    gd::Simulation sim(lvl);
    sim.runTicks(120);

    float expectedX = 100.0f + sim.player1().position.x;
    expectNear(sim.objects()[1].position.x, expectedX, 2.0, "Lock-to-Player-X block must track player X");
}

// 3. Moving platform in Platformer carries the standing player horizontally!
void testPlatformerMovingCarry() {
    gd::Level lvl;
    lvl.isPlatformer = true;

    gd::GameObject trig;
    trig.id = 1;
    trig.type = gd::ObjectType::MoveTrigger;
    trig.position = {-5.0f, 150.0f}; // Triggers immediately since player starts at x=0
    trig.moveTrigger = {
        .targetGroupId = 3,
        .offsetX = 90.0f,
        .offsetY = 0.0f,
        .duration = 0.5f,
        .easing = gd::EasingType::None,
    };
    lvl.objects.push_back(trig);

    gd::GameObject plat;
    plat.id = 2;
    plat.type = gd::ObjectType::Solid;
    plat.position = {0.0f, 105.0f}; // top=120
    plat.width = 90.0f;
    plat.height = 30.0f;
    plat.groups = {3};
    lvl.objects.push_back(plat);

    gd::Simulation sim(lvl);
    sim.player1().position = {0.0f, 135.0f}; // Standing on top of platform
    sim.player1().lastPosition = sim.player1().position;

    sim.runTicks(140);
    expect(!sim.isDead(), "Standing on moving platform must be safe");
    expectNear(sim.objects()[1].position.x, 90.0, 0.1, "Platform must travel +90u");
    expectNear(sim.player1().position.x, 90.0, 2.0, "Standing platformer player must be carried +90u");
}

// 4. GD Level Loader parses Move Trigger (ID 901) + Group IDs (key 57)
void testMoveTriggerLoaderParsing() {
    std::string raw =
        "kA2,0;"
        "1,901,2,60,3,60,51,5,28,30,29,90,10,0.5,30,1,85,2;"
        "1,1,2,300,3,15,57,5.12;";

    auto loaded = gd::loadLevelFromString(raw, "MoveLoaderTest");
    expect(loaded.level.objects.size() == 2, "Must parse Move trigger and grouped block");
    expect(loaded.level.objects[0].type == gd::ObjectType::MoveTrigger, "ID 901 = MoveTrigger");
    expect(loaded.level.objects[0].moveTrigger.targetGroupId == 5, "key 51 = targetGroupId 5");
    expectNear(loaded.level.objects[0].moveTrigger.offsetX, 30.0, 1e-4, "key 28 = offsetX 30");
    expectNear(loaded.level.objects[0].moveTrigger.offsetY, 90.0, 1e-4, "key 29 = offsetY 90");
    expect(loaded.level.objects[0].moveTrigger.easing == gd::EasingType::EaseInOut, "key 30=1 -> EaseInOut");
    expect(loaded.level.objects[1].groups.size() == 2 && loaded.level.objects[1].groups[0] == 5, "key 57 parsed groups 5, 12");

    gd::Simulation sim(loaded.level);
    sim.runTicks(200);
    expectNear(sim.objects()[1].position.x, 330.0, 0.1, "Grouped block moved +30 X");
    expectNear(sim.objects()[1].position.y, 195.0, 0.1, "Grouped block moved +90 Y (105 -> 195)");
}

} // namespace

int main() {
    testMoveTriggerOffsetAndEasing();
    testLockToPlayerX();
    testPlatformerMovingCarry();
    testMoveTriggerLoaderParsing();
    std::cout << "ALL MOVE TRIGGER TESTS PASSED!\n";
    return 0;
}

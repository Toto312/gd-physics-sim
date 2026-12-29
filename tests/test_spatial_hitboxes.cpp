#include "gd/level_loader.hpp"
#include "gd/simulation.hpp"

#include <chrono>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int gFailures = 0;

#define CHECK(cond, msg)                                                      \
    do {                                                                      \
        if (!(cond)) {                                                        \
            std::cerr << "[FAIL] " << __func__ << ": " << (msg) << "\n";      \
            ++gFailures;                                                      \
            return;                                                           \
        }                                                                     \
    } while (0)

void testBreakableBlockLandingAndSmash() {
    // 1) Side smash: Cube runs straight into Breakable block at x=120, y=105 -> shatters it and survives!
    {
        gd::Level lvl;
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Breakable,
            .position = {120.0f, 105.0f},
            .width = 30.0f,
            .height = 30.0f,
        });
        gd::Simulation sim(lvl);
        sim.runTicks(200);

        CHECK(!sim.isDead(), "Cube should survive smashing through side of Breakable block");
        CHECK(sim.objects()[0].isDisabled(), "Breakable block should become disabled after side impact");
        CHECK(sim.player().position.x > 200.0f, "Cube should pass right past shattered block");
    }

    // 2) Top landing: Cube jumps onto Breakable block at x=150, y=105 -> lands on top & keeps it intact!
    {
        gd::Level lvl;
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Breakable,
            .position = {150.0f, 105.0f},
            .width = 90.0f,
            .height = 30.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {10, true, gd::PlayerButton::Jump},
            {20, false, gd::PlayerButton::Jump},
        });
        bool landedOnTop = false;
        for (int i = 0; i < 160; ++i) {
            sim.stepTick();
            if (sim.player().isOnGround && std::abs(sim.player().position.y - 135.0f) < 0.5f) {
                landedOnTop = true;
            }
        }
        CHECK(!sim.isDead(), "Cube should survive landing on top of Breakable block");
        CHECK(landedOnTop, "Cube should land cleanly on top surface y=135");
        CHECK(!sim.objects()[0].isDisabled(), "Landing on top should NOT shatter Breakable block");
    }

    // 3) Head-bonk: Cube jumps up into underside of Breakable block at y=165 -> shatters it & survives!
    {
        gd::Level lvl;
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Breakable,
            .position = {90.0f, 165.0f},
            .width = 60.0f,
            .height = 30.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {20, true, gd::PlayerButton::Jump},
            {30, false, gd::PlayerButton::Jump},
        });
        sim.runTicks(120);
        CHECK(!sim.isDead(), "Cube should survive head-bonking Breakable block from below");
        CHECK(sim.objects()[0].isDisabled(), "Head-bonking Breakable block from below should shatter it");
    }

    // 4) Level loader recognizes GD Object ID 143 as Breakable
    {
        auto loaded = gd::loadLevelFromString("kA2,0;1,143,2,150,3,15;", "breakable_test");
        CHECK(loaded.level.objects.size() == 1, "Expected 1 parsed Breakable object");
        CHECK(loaded.level.objects[0].type == gd::ObjectType::Breakable, "GD ID 143 must parse as Breakable");
    }

    std::cout << "[PASS] testBreakableBlockLandingAndSmash\n";
}

void testCircularHazardCollision() {
    // 1) AABB corner miss: Cube runs under a high corner of a sawblade (AABB overlaps, circle misses)
    //    Use Platformer mode standing still or horizontal pass at exact offset to verify exact geometry
    {
        gd::Level lvl;
        lvl.isPlatformer = true;
        lvl.fixRadiusCollision = true;
        // Player starts at (0, 105), rect [-15, 15] x [90, 120]
        // Sawblade R=25 at (30, 140): broadphase AABB [5, 55] x [115, 165] -> OVERLAPS player rect!
        // Center distance = sqrt(30^2 + 35^2) = 46.10 > 15 + 25 = 40.0 -> MISSES!
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Hazard,
            .position = {30.0f, 140.0f},
            .width = 50.0f,
            .height = 50.0f,
            .objectRadius = 25.0f,
        });
        gd::Simulation sim(lvl);
        CHECK(sim.player().outerRect().intersects(sim.objects()[0].broadphaseRect()),
              "Test setup requires broadphase AABBs to overlap");
        sim.runTicks(10);
        CHECK(!sim.isDead(), "Player must survive when only broadphase AABB overlaps circle corner");
    }

    // 2) Exact 2.2 vs pre-2.2 radius bug (GJBaseGameLayer::playerCircleCollision, 0x140318cd0)
    //    Player at (0, 105), top corners (-15, 120) and (15, 120).
    //    Sawblade R=20 at (0, 138):
    //      - 2.2 (fixRadiusCollision=true): dist = 33 <= 15+20 = 35 -> DEAD!
    //      - Pre-2.2 (fixRadiusCollision=false): center outside rect, corner dist = sqrt(15^2+18^2) = 23.43 >= 20 -> ALIVE!
    {
        gd::Level lvl22;
        lvl22.isPlatformer = true;
        lvl22.fixRadiusCollision = true;
        lvl22.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Hazard,
            .position = {0.0f, 138.0f},
            .width = 40.0f,
            .height = 40.0f,
            .objectRadius = 20.0f,
        });
        gd::Simulation sim22(lvl22);
        sim22.runTicks(2);
        CHECK(sim22.isDead(), "2.2 fixRadiusCollision=true must kill player when center distance <= halfW + R");

        gd::Level lvlOld = lvl22;
        lvlOld.fixRadiusCollision = false;
        gd::Simulation simOld(lvlOld);
        simOld.runTicks(10);
        CHECK(!simOld.isDead(), "Pre-2.2 fixRadiusCollision=false must miss when circle center & all corners are outside");
    }

    // 3) Loader parses sawblade ID 88 with exact GD 2.2091 objectRadius (32.3 * 1.5 = 48.45)
    {
        auto loaded = gd::loadLevelFromString("kA2,0;1,88,2,300,3,60,32,1.5;", "saw_test");
        CHECK(loaded.level.objects.size() == 1, "Expected 1 parsed sawblade");
        CHECK(std::abs(loaded.level.objects[0].objectRadius - 48.45f) < 0.01f,
              "Sawblade ID 88 at scale 1.5 should have exact GD objectRadius=48.45");
        CHECK(!loaded.level.objects[0].useOrientedBox, "Circular sawblade should not enable OBB2D");
    }

    std::cout << "[PASS] testCircularHazardCollision\n";
}

void testRotatedOBB2DCollision() {
    // Long thin hazard bar (width=80, height=10) rotated 45 deg at (35, 140)
    // Its AABB covers roughly [3.1, 66.9] x [108.1, 171.9], which overlaps player at (0, 105) -> [-15, 15] x [90, 120]
    // Wait: at rot=45 deg clockwise (angleRad = -pi/4), bar runs from top-left (-28.3, +28.3) to bottom-right (+28.3, -28.3).
    // So the BOTTOM-LEFT corner of its AABB (around x=7, y=112) is completely EMPTY!
    // Check player at (0, 105) -> rect [-15, 15] x [90, 120]: intersects AABB [3.1, 66.9] x [108.1, 171.9],
    // while its closest corner (15, 120) is well below-left of the diagonal bar -> OBB2D SAT MUST MISS!
    {
        gd::Level lvl;
        lvl.isPlatformer = true;
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Hazard,
            .position = {35.0f, 140.0f},
            .width = 80.0f,
            .height = 10.0f,
            .rotationDeg = 45.0f,
            .useOrientedBox = true,
        });
        gd::Simulation sim(lvl);
        CHECK(sim.player().outerRect().intersects(sim.objects()[0].broadphaseRect()),
              "Test setup requires player rect to intersect rotated OBB enclosing AABB");
        sim.runTicks(10);
        CHECK(!sim.isDead(), "Player in empty corner of 45-deg rotated hazard AABB must survive via OBB2D SAT");
    }

    // Now rotate it -45 deg (running bottom-left to top-right) so the bar slashes directly into (15, 120) -> MUST KILL!
    {
        gd::Level lvl;
        lvl.isPlatformer = true;
        lvl.objects.push_back({
            .id = 1,
            .type = gd::ObjectType::Hazard,
            .position = {35.0f, 140.0f},
            .width = 80.0f,
            .height = 10.0f,
            .rotationDeg = -45.0f,
            .useOrientedBox = true,
        });
        gd::Simulation sim(lvl);
        sim.runTicks(5);
        CHECK(sim.isDead(), "Player intersecting actual rotated -45-deg OBB bar must die");
    }

    // Verify level loader sets useOrientedBox automatically for non-90-deg rotations only
    {
        auto loaded = gd::loadLevelFromString("kA2,0;1,8,2,200,3,15,6,45;1,8,2,300,3,15,6,90;", "obb_loader");
        CHECK(loaded.level.objects.size() == 2, "Expected 2 parsed spikes");
        CHECK(loaded.level.objects[0].useOrientedBox, "45-deg spike must set useOrientedBox=true");
        CHECK(std::abs(loaded.level.objects[0].width - 6.0f) < 0.01f &&
              std::abs(loaded.level.objects[0].height - 12.0f) < 0.01f,
              "OBB spike should preserve unswapped dimensions");
        CHECK(!loaded.level.objects[1].useOrientedBox, "90-deg spike should use orthogonal AABB, not OBB");
        CHECK(std::abs(loaded.level.objects[1].width - 12.0f) < 0.01f &&
              std::abs(loaded.level.objects[1].height - 6.0f) < 0.01f,
              "90-deg orthogonal spike should swap width and height");
    }

    std::cout << "[PASS] testRotatedOBB2DCollision\n";
}

void testSpatialGrid80kBenchmarkAndCorrectness() {
    gd::Level lvl;
    lvl.objects.reserve(80010);
    int id = 1;

    // 1) Gameplay obstacles along the path:
    //    - Spike at x=180 (jump over it)
    lvl.objects.push_back({
        .id = id++,
        .type = gd::ObjectType::Hazard,
        .position = {180.0f, 96.0f},
        .width = 6.0f,
        .height = 12.0f,
    });

    //    - Move trigger at x=250 lifts a dynamic Solid block (Group 7) out of the player's face (y=105 -> y=225)
    gd::GameObject trig;
    trig.id = id++;
    trig.type = gd::ObjectType::MoveTrigger;
    trig.position = {250.0f, 150.0f};
    trig.moveTrigger = {
        .targetGroupId = 7,
        .offsetX = 0.0f,
        .offsetY = 120.0f,
        .duration = 0.15f,
        .easing = gd::EasingType::None,
    };
    lvl.objects.push_back(trig);

    gd::GameObject dynBlock;
    dynBlock.id = id++;
    dynBlock.type = gd::ObjectType::Solid;
    dynBlock.position = {420.0f, 105.0f};
    dynBlock.width = 30.0f;
    dynBlock.height = 30.0f;
    dynBlock.groups = {7};
    lvl.objects.push_back(dynBlock);

    //    - Breakable block at x=600, y=105 (smashed by running into it)
    int breakableId = id;
    lvl.objects.push_back({
        .id = id++,
        .type = gd::ObjectType::Breakable,
        .position = {600.0f, 105.0f},
        .width = 30.0f,
        .height = 30.0f,
    });

    // 2) Add 80,000 static background/distant blocks & hazards above/around the level
    //    (placed at y >= 300 so they occupy spatial cells across x=[0..80000] without blocking ground path)
    for (int i = 0; i < 80000; ++i) {
        float x = static_cast<float>((i % 2000) * 40);
        float y = 330.0f + static_cast<float>((i / 2000) * 35);
        lvl.objects.push_back({
            .id = id++,
            .type = (i % 4 == 0) ? gd::ObjectType::Hazard : gd::ObjectType::Solid,
            .position = {x, y},
            .width = 30.0f,
            .height = 30.0f,
        });
    }

    auto tBuildStart = std::chrono::steady_clock::now();
    gd::Simulation sim(lvl);
    auto tBuildEnd = std::chrono::steady_clock::now();

    // Jump around tick 95 (x ~ 123) to clear spike at x=180
    sim.setInputs({
        {95, true, gd::PlayerButton::Jump},
        {105, false, gd::PlayerButton::Jump},
    });

    constexpr int kTicks = 2400; // 10 full seconds at 240 Hz
    auto tSimStart = std::chrono::steady_clock::now();
    sim.runTicks(kTicks);
    auto tSimEnd = std::chrono::steady_clock::now();

    double buildMs = std::chrono::duration<double, std::milli>(tBuildEnd - tBuildStart).count();
    double simMs = std::chrono::duration<double, std::milli>(tSimEnd - tSimStart).count();
    double ticksPerSec = (simMs > 0.0) ? (kTicks / (simMs / 1000.0)) : 0.0;

    CHECK(!sim.isDead(), "Player should survive 80,000-object level (jump spike, dynamic move block, smash breakable)");
    CHECK(sim.tickIndex() == kTicks, "Simulation must complete all 2400 ticks");

    // Verify dynamic block actually moved to y=225
    bool foundMovedDyn = false;
    bool foundShatteredBreakable = false;
    for (const auto& obj : sim.objects()) {
        if (!obj.groups.empty() && obj.groups[0] == 7) {
            foundMovedDyn = std::abs(obj.position.y - 225.0f) < 0.5f;
        }
        if (obj.id == breakableId) {
            foundShatteredBreakable = obj.isDisabled();
        }
    }
    CHECK(foundMovedDyn, "Dynamic group-7 block must move to y=225 via MoveTrigger");
    CHECK(foundShatteredBreakable, "Breakable block at x=600 must be shattered");
    CHECK(simMs < 200.0, "2400 ticks on 80,000 objects must run well under 200ms with spatial grid");

    std::cout << "[PASS] testSpatialGrid80kBenchmarkAndCorrectness "
              << "(80,004 objs | grid build: " << buildMs << " ms | "
              << kTicks << " ticks: " << simMs << " ms -> "
              << static_cast<int>(ticksPerSec) << " ticks/sec)\n";
}

} // namespace

int main() {
    testBreakableBlockLandingAndSmash();
    testCircularHazardCollision();
    testRotatedOBB2DCollision();
    testSpatialGrid80kBenchmarkAndCorrectness();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All spatial grid & hitbox tests passed!\n";
    return 0;
}

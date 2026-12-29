#include "gd/level_loader.hpp"
#include "gd/object_table.hpp"
#include "gd/simulation.hpp"

#include <cmath>
#include <iostream>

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

void testToggleTrigger() {
    // Wall of Solid blocks (Group 1) at x=180; Toggle OFF at x=80 lets Cube pass right through!
    std::string raw =
        "kA2,0;"
        "1,1049,2,80,3,15,51,1,56,0;"
        "1,1,2,180,3,15,57,1;"
        "1,1049,2,260,3,15,51,1,56,1;"
        "1,1,2,340,3,15,57,1;";

    auto loaded = gd::loadLevelFromString(raw, "toggle_test");
    gd::Simulation sim(loaded.level);

    // Run past x=220 (past first wall) -> must survive because Group 1 was toggled OFF at x=80!
    sim.runTicks(180);
    CHECK(!sim.isDead(), "Cube must pass safely through toggled-OFF wall at x=180");
    CHECK(sim.player().position.x > 210.0f, "Cube must have passed x=210");

    // Continue past x=260 (toggles Group 1 back ON) -> must crash into second Group-1 wall at x=340!
    sim.runTicks(150);
    CHECK(sim.isDead(), "Cube must collide with Group 1 wall at x=340 after Toggle ON at x=260");

    std::cout << "[PASS] testToggleTrigger\n";
}

void testSpawnTriggerAndDelay() {
    // Group 10 contains a spawn-triggered MoveTrigger (key 62 = 1) that lifts Group 2 by +120u instantly.
    // SpawnTrigger at x=60 fires Group 10 after delay=0.25s (60 ticks at 240Hz).
    std::string raw =
        "kA2,0;"
        "1,901,2,20,3,15,57,10,62,1,51,2,28,0,29,120,10,0;"
        "1,1268,2,60,3,15,51,10,63,0.25;"
        "1,1,2,400,3,15,57,2;";

    auto loaded = gd::loadLevelFromString(raw, "spawn_test");
    gd::Simulation sim(loaded.level);

    // Cross x=20 (tick ~20): spawn-triggered MoveTrigger must NOT fire on its own!
    sim.runTicks(30);
    auto findBlockY = [&]() {
        for (const auto& o : sim.objects()) {
            if (o.type == gd::ObjectType::Solid) return o.position.y;
        }
        return 0.0f;
    };
    CHECK(std::abs(findBlockY() - 105.0f) < 0.01f, "spawnTriggered MoveTrigger must NOT fire when player crosses its X");

    // Cross x=60 around tick 47 -> delay 0.25s = 60 ticks -> fires around tick 107.
    // At tick 80 (still waiting on delay), block must still be at y=105!
    sim.runTicks(50); // total 80 ticks
    CHECK(std::abs(findBlockY() - 105.0f) < 0.01f, "Block must NOT move before SpawnTrigger 0.25s delay expires");

    // Run to tick 130 (past 47 + 60 = 107) -> block must now be lifted to y=225!
    sim.runTicks(50); // total 130 ticks
    CHECK(std::abs(findBlockY() - 225.0f) < 0.5f, "SpawnTrigger must fire MoveTrigger after 0.25s delay (y=225)");

    std::cout << "[PASS] testSpawnTriggerAndDelay\n";
}

void testRotateTriggerOrbitalAndOBB() {
    // 1) Orbit block (Group 3) at (200, 200) around center (Group 4) at (200, 140) by +90 deg CW over 0.25s
    //    Radius = 60u directly above center -> +90 deg CW puts it at (260, 140) with rotationDeg = 90!
    {
        std::string raw =
            "kA2,0;"
            "1,1346,2,10,3,15,51,3,71,4,68,90,69,0,10,0.25,70,0;"
            "1,1,2,200,3,110,57,3;"
            "1,1,2,200,3,50,57,4;";
        auto loaded = gd::loadLevelFromString(raw, "rotate_orbit");
        gd::Simulation sim(loaded.level);
        sim.runTicks(100); // > 0.25s (60 ticks) after crossing x=10

        const gd::GameObject* orbiter = nullptr;
        for (const auto& o : sim.objects()) {
            if (!o.groups.empty() && o.groups[0] == 3) orbiter = &o;
        }
        CHECK(orbiter != nullptr, "Expected orbiter object in group 3");
        CHECK(std::abs(orbiter->position.x - 260.0f) < 0.5f &&
              std::abs(orbiter->position.y - 140.0f) < 0.5f,
              "90-deg CW orbit around (200,140) must move (200,200) -> (260,140)");
        CHECK(std::abs(orbiter->rotationDeg - 90.0f) < 0.5f, "Orbiter rotationDeg should reach 90 deg");
    }

    // 2) Rotate hazard 45 deg with lockObjectRotation=0 -> enables OBB2D automatically;
    //    lockObjectRotation=1 orbits without changing rotationDeg!
    {
        std::string raw =
            "kA2,0;"
            "1,1346,2,5,3,15,51,5,71,0,68,45,69,0,10,0.0,70,0;"
            "1,8,2,300,3,150,57,5;"
            "1,1346,2,5,3,15,51,6,71,7,68,90,69,0,10,0.0,70,1;"
            "1,1,2,500,3,110,57,6;"
            "1,1,2,500,3,50,57,7;";
        auto loaded = gd::loadLevelFromString(raw, "rotate_obb_lock");
        gd::Simulation sim(loaded.level);
        sim.runTicks(20);

        const gd::GameObject* sp = nullptr;
        const gd::GameObject* locked = nullptr;
        for (const auto& o : sim.objects()) {
            if (!o.groups.empty() && o.groups[0] == 5) sp = &o;
            if (!o.groups.empty() && o.groups[0] == 6) locked = &o;
        }
        CHECK(sp != nullptr && sp->useOrientedBox && std::abs(sp->rotationDeg - 45.0f) < 0.1f,
              "Rotating hazard by 45 deg must enable useOrientedBox=true");
        CHECK(locked != nullptr && std::abs(locked->position.x - 560.0f) < 0.5f &&
              std::abs(locked->rotationDeg) < 0.01f,
              "lockObjectRotation=true must orbit position while keeping rotationDeg=0");
    }

    std::cout << "[PASS] testRotateTriggerOrbitalAndOBB\n";
}

void testTimeWarpAndReverseTriggers() {
    // TimeWarp 0.5x at x=50, then TimeWarp 2.0x at x=120, then Reverse at x=200
    std::string raw =
        "kA2,0;"
        "1,1935,2,50,3,15,120,0.5;"
        "1,1935,2,120,3,15,120,2.0;"
        "1,1917,2,200,3,15;";

    auto loaded = gd::loadLevelFromString(raw, "tw_rev_test");
    gd::Simulation sim(loaded.level);

    // Measure normal dx per tick at 1.0x
    sim.stepTick();
    float dxNormal = sim.player().position.x;

    // Cross x=50 -> TimeWarp 0.5x
    sim.runTicks(60);
    CHECK(std::abs(sim.timeWarp() - 0.5f) < 0.01f, "TimeWarp trigger must set timeWarp=0.5");
    float xBefore = sim.player().position.x;
    sim.stepTick();
    float dxHalf = sim.player().position.x - xBefore;
    CHECK(std::abs(dxHalf - dxNormal * 0.5f) < 0.01f, "At 0.5x timeWarp, dx/tick must be half of 1.0x");

    // Cross x=120 -> TimeWarp 2.0x
    while (sim.player().position.x < 125.0f && sim.tickIndex() < 500) {
        sim.stepTick();
    }
    CHECK(std::abs(sim.timeWarp() - 2.0f) < 0.01f, "Second TimeWarp trigger must set timeWarp=2.0");
    xBefore = sim.player().position.x;
    sim.stepTick();
    float dxDouble = sim.player().position.x - xBefore;
    CHECK(std::abs(dxDouble - dxNormal * 2.0f) < 0.01f, "At 2.0x timeWarp, dx/tick must be 2x normal");

    // Cross x=200 -> ReverseTrigger flips direction to going left!
    while (!sim.player().isGoingLeft && sim.tickIndex() < 600) {
        sim.stepTick();
    }
    CHECK(sim.player().isGoingLeft, "ReverseTrigger at x=200 must set isGoingLeft=true");
    float xPeak = sim.player().position.x;
    sim.runTicks(20);
    CHECK(sim.player().position.x < xPeak - 30.0f, "Player must travel leftward after ReverseTrigger");

    std::cout << "[PASS] testTimeWarpAndReverseTriggers\n";
}

void testCompleteObjectTableFromGhidra() {
    // Verify exact auto-generated entries from GeometryDash.exe 2.2091
    CHECK(!gd::lookupObjectSpec(5).recognized, "ID 5 is Decoration in GD customSetup (not Solid)");
    CHECK(gd::lookupObjectSpec(1).type == gd::ObjectType::Solid, "ID 1 is Solid");
    CHECK(gd::lookupObjectSpec(40).type == gd::ObjectType::Solid &&
          std::abs(gd::lookupObjectSpec(40).height - 14.0f) < 0.01f, "ID 40 slab is 30x14");
    CHECK(gd::lookupObjectSpec(88).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(88).objectRadius - 32.3f) < 0.01f, "ID 88 sawblade radius=32.3");
    CHECK(gd::lookupObjectSpec(678).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(678).objectRadius - 30.4f) < 0.01f, "ID 678 sawblade radius=30.4");
    CHECK(gd::lookupObjectSpec(1708).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(1708).objectRadius - 28.9f) < 0.01f, "ID 1708 sawblade radius=28.9");
    CHECK(gd::lookupObjectSpec(1582).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(1582).objectRadius - 4.0f) < 0.01f, "ID 1582 fireball radius=4.0");
    CHECK(gd::lookupObjectSpec(3611).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(3611).objectRadius - 15.0f) < 0.01f, "ID 3611 2.2 hazard radius=15.0");
    CHECK(gd::lookupObjectSpec(243).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(243).boxOffsetX + 5.0f) < 0.01f, "ID 243 spike has boxOffsetX=-5.0");
    CHECK(gd::lookupObjectSpec(244).type == gd::ObjectType::Hazard &&
          std::abs(gd::lookupObjectSpec(244).boxOffsetX - 5.0f) < 0.01f, "ID 244 spike has boxOffsetX=+5.0");
    CHECK(gd::lookupObjectSpec(143).type == gd::ObjectType::Breakable, "ID 143 is Breakable");
    CHECK(gd::lookupObjectSpec(1049).type == gd::ObjectType::ToggleTrigger, "ID 1049 is ToggleTrigger");
    CHECK(gd::lookupObjectSpec(1268).type == gd::ObjectType::SpawnTrigger, "ID 1268 is SpawnTrigger");
    CHECK(gd::lookupObjectSpec(1346).type == gd::ObjectType::RotateTrigger, "ID 1346 is RotateTrigger");
    CHECK(gd::lookupObjectSpec(1917).type == gd::ObjectType::ReverseTrigger, "ID 1917 is ReverseTrigger");
    CHECK(gd::lookupObjectSpec(1935).type == gd::ObjectType::TimeWarpTrigger, "ID 1935 is TimeWarpTrigger");
    CHECK(gd::lookupObjectSpec(1594).type == gd::ObjectType::CustomRing, "ID 1594 is CustomRing (Toggle Orb)");
    CHECK(gd::lookupObjectSpec(1616).type == gd::ObjectType::StopTrigger, "ID 1616 is StopTrigger");
    CHECK(gd::lookupObjectSpec(1814).type == gd::ObjectType::FollowPlayerYTrigger, "ID 1814 is FollowPlayerYTrigger");

    std::cout << "[PASS] testCompleteObjectTableFromGhidra\n";
}

void testFollowPlayerYAndStopTrigger() {
    // FollowPlayerYTrigger (1814) makes group 1 follow player Y with speed=1.0, offset=+30.
    // StopTrigger (1616) at x=200 stops triggers in group 50 (including the FollowPlayerYTrigger).
    std::string raw =
        "kA2,0;"
        "1,1814,2,10,3,15,57,50,51,1,10,5.0,90,1.0,92,30;"
        "1,1616,2,200,3,15,51,50;"
        "1,36,2,400,3,15,57,1;";

    auto loaded = gd::loadLevelFromString(raw, "follow_y_stop");
    gd::Simulation sim(loaded.level);
    sim.setInputs({
        {.tick = 40, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 50, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 200, .isPush = true, .button = gd::PlayerButton::Jump},
        {.tick = 210, .isPush = false,.button = gd::PlayerButton::Jump},
    });

    auto orbY = [&]() {
        for (const auto& o : sim.objects()) {
            if (o.gdObjectId == 36) return o.position.y;
        }
        return 0.0f;
    };

    sim.runTicks(80); // Player jumped while FollowPlayerY is active
    CHECK(orbY() > 140.0f, "FollowPlayerYTrigger must raise target group Y as player jumps");

    // Cross x=200 (~tick 154) so StopTrigger cancels group 50, then wait until second jump at tick 200
    sim.runTicks(115); // tick 195
    float yAfterStop = orbY();
    sim.runTicks(45); // tick 240 (during second jump)
    CHECK(std::abs(orbY() - yAfterStop) < 0.01f, "StopTrigger (1616) must halt FollowPlayerYTrigger in group 50");

    std::cout << "[PASS] testFollowPlayerYAndStopTrigger\n";
}

void testCustomToggleOrbAndPassableBlocks() {
    // CustomRing / Toggle Orb (1594) at x=60 toggles group 2 OFF when clicked (even while airborne),
    // and a key-134 passable solid block at x=120 lets player pass upward through it from below.
    std::string raw =
        "kA2,0;"
        "1,1594,2,60,3,20,51,2,56,0;"
        "1,1,2,180,3,15,57,2;"
        "1,1,2,260,3,45,134,1;"
        "1,8,2,290,3,15,121,1;"; // key 121 (noTouch) hazard must be skipped

    auto loaded = gd::loadLevelFromString(raw, "toggle_orb_passable");
    gd::Simulation sim(loaded.level);
    sim.setInputs({
        {.tick = 40, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 48, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 185, .isPush = true, .button = gd::PlayerButton::Jump},
        {.tick = 195, .isPush = false,.button = gd::PlayerButton::Jump},
    });
    sim.runTicks(300);
    CHECK(!sim.isDead(), "Toggle Orb (1594), passable block (134), and noTouch spike (121) must all allow safe passage");
    CHECK(sim.player().position.x > 350.0f, "Player must advance past all obstacles");

    std::cout << "[PASS] testCustomToggleOrbAndPassableBlocks\n";
}

void testAcuPhysicsParityMechanics() {
    // 1) Mini mode spawn position is always y = 105.0f (PlayLayer::resetLevel)
    {
        gd::Level lvl;
        lvl.startMini = true;
        gd::Simulation sim(lvl);
        CHECK(std::abs(sim.player().position.y - 105.0f) < 1e-4f, "Mini mode must spawn at y=105");
        CHECK(!sim.player().isOnGround, "Mini mode spawns airborne at y=105");
    }

    // 2) Flying mode EXIT halves yVelocity (toggleFlyMode(false) / toggleDartMode(false))
    {
        gd::Player p;
        p.setGameMode(gd::GameMode::Ship);
        p.yVelocity = 6.0;
        p.setGameMode(gd::GameMode::Cube);
        CHECK(std::abs(p.yVelocity - 3.0) < 1e-6, "Exiting Ship to Cube must halve yVelocity (6.0 -> 3.0)");
    }

    // 3) Entering Robot mode sets accelerationOrSpeed = 1.5 (toggleRobotMode, 0x1404f99d0)
    //    so a mid-air Cube jump entering a Robot portal does not get Robot hold-boost.
    {
        gd::Player p;
        p.accelerationOrSpeed = 0.0;
        p.setGameMode(gd::GameMode::Robot);
        CHECK(std::abs(p.accelerationOrSpeed - 1.5) < 1e-6, "Entering Robot mode must set accelerationOrSpeed=1.5");
    }

    // 4) Dual Mode linked gravity (GJBaseGameLayer::flipGravity, 0x140319e20):
    //    flipping P1 via InverseGravityPortal also flips P2 to opposite gravity when in same mode.
    {
        std::string raw =
            "kA2,0;"
            "1,286,2,40,3,15;"    // DualPortal on ground path (wy=105)
            "1,11,2,120,3,15;";   // InverseGravityPortal at bottom (hit by P1)
        auto loaded = gd::loadLevelFromString(raw, "dual_linked_grav");
        gd::Simulation sim(loaded.level);
        sim.runTicks(120);
        CHECK(sim.isDualMode(), "Must be in Dual Mode");
        CHECK(sim.player1().isUpsideDown, "P1 must flip to upsideDown after hitting InverseGravityPortal");
        CHECK(!sim.player2().isUpsideDown, "P2 must mirror to !P1.isUpsideDown via GJBaseGameLayer::flipGravity");
    }

    // 5) Player OBB2D rotation updates during Cube jump (PlayerObject::updateRotation, 0x1404ef390)
    {
        gd::Level lvl;
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 5,  .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(35);
        CHECK(sim.player().rotationDeg > 30.0f, "Airborne Cube jump must advance player rotationDeg");
    }

    // 6) Moving uphill slope detaches on repeated far-edge clamp instead of sticking
    {
        // Slope (id 1339, 60x30) at x=90 moving upward by +30 over 2s
        std::string raw =
            "kA2,0;"
            "1,901,2,5,3,15,51,1,28,0,29,30,10,2.0,30,0;"
            "1,1339,2,90,3,15,57,1;";
        auto loaded = gd::loadLevelFromString(raw, "moving_slope_detach");
        gd::Simulation sim(loaded.level);
        float maxY = 0.0f;
        float detachX = 0.0f;
        bool wasSlope = false;
        for (int i = 0; i < 140; ++i) {
            sim.stepTick();
            maxY = std::max(maxY, sim.player().position.y);
            if (wasSlope && !sim.player().isOnSlope && detachX == 0.0f) {
                detachX = sim.player().position.x;
            }
            wasSlope = sim.player().isOnSlope;
        }
        CHECK(detachX > 95.0f && detachX < 130.0f, "Player must detach promptly at moving slope far edge");
        CHECK(maxY > 140.0f, "Player must launch off moving uphill slope");
    }

    std::cout << "[PASS] testAcuPhysicsParityMechanics\n";
}

} // namespace

int main() {
    testToggleTrigger();
    testSpawnTriggerAndDelay();
    testRotateTriggerOrbitalAndOBB();
    testTimeWarpAndReverseTriggers();
    testCompleteObjectTableFromGhidra();
    testFollowPlayerYAndStopTrigger();
    testCustomToggleOrbAndPassableBlocks();
    testAcuPhysicsParityMechanics();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All 2.1/2.2 trigger & object table tests passed!\n";
    return 0;
}

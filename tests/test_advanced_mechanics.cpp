#include "gd/level_loader.hpp"
#include "gd/object_table.hpp"
#include "gd/simulation.hpp"

#include <cmath>
#include <iostream>
#include <string>

namespace {

int gFailures = 0;

void check(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++gFailures;
    } else {
        std::cout << "[PASS] " << msg << "\n";
    }
}

bool near(double a, double b, double eps = 1e-3) {
    return std::abs(a - b) <= eps;
}

void testObjectTableNewIds() {
    auto s747 = gd::lookupObjectSpec(747);
    check(s747.recognized && s747.type == gd::ObjectType::TeleportPortal, "ID 747 -> TeleportPortal");
    auto s749 = gd::lookupObjectSpec(749);
    check(s749.recognized && s749.type == gd::ObjectType::TeleportExit, "ID 749 -> TeleportExit");
    auto s2902 = gd::lookupObjectSpec(2902);
    check(s2902.recognized && s2902.type == gd::ObjectType::TeleportPortal, "ID 2902 -> TeleportPortal");
    auto s3027 = gd::lookupObjectSpec(3027);
    check(s3027.recognized && s3027.type == gd::ObjectType::TeleportOrb, "ID 3027 -> TeleportOrb");
    auto s1347 = gd::lookupObjectSpec(1347);
    check(s1347.recognized && s1347.type == gd::ObjectType::FollowTrigger, "ID 1347 -> FollowTrigger");
    auto s1595 = gd::lookupObjectSpec(1595);
    check(s1595.recognized && s1595.type == gd::ObjectType::TouchTrigger, "ID 1595 -> TouchTrigger");
    auto s1815 = gd::lookupObjectSpec(1815);
    check(s1815.recognized && s1815.type == gd::ObjectType::CollisionTrigger, "ID 1815 -> CollisionTrigger");
    auto s1816 = gd::lookupObjectSpec(1816);
    check(s1816.recognized && s1816.type == gd::ObjectType::CollisionBlock, "ID 1816 -> CollisionBlock");
    auto s2066 = gd::lookupObjectSpec(2066);
    check(s2066.recognized && s2066.type == gd::ObjectType::GravityTrigger, "ID 2066 -> GravityTrigger");
    auto s2067 = gd::lookupObjectSpec(2067);
    check(s2067.recognized && s2067.type == gd::ObjectType::ScaleTrigger, "ID 2067 -> ScaleTrigger");
    auto s3609 = gd::lookupObjectSpec(3609);
    check(s3609.recognized && s3609.type == gd::ObjectType::InstantCollisionTrigger, "ID 3609 -> InstantCollisionTrigger");
}

void testHeaderPhysicsFlags() {
    // Legacy 2.1 header (no kA31..kA49 -> all false, including fixRadiusCollision=false)
    std::string legacyStr = "kA2,0,kA4,0,kA3,0;";
    auto legacy = gd::loadLevelFromString(legacyStr, "legacy");
    check(!legacy.level.fixGravityBug, "Legacy header: fixGravityBug=false");
    check(!legacy.level.fixNegativeScale, "Legacy header: fixNegativeScale=false");
    check(!legacy.level.fixRobotJump, "Legacy header: fixRobotJump=false");
    check(!legacy.level.fixRadiusCollision, "Legacy header: fixRadiusCollision=false");
    check(!legacy.level.reverseGameplay, "Legacy header: reverseGameplay=false");
    check(!legacy.level.startFreeMode, "Legacy header: startFreeMode=false");

    // Native 2.2 header with all physics flags enabled
    std::string v22Str =
        "kA2,1,kA4,0,kA20,1,kA27,1,kA31,1,kA32,1,kA33,1,kA34,1,kA37,1,kA39,1,kA41,1,kA45,1,kA49,1;"
        "1,1338,2,300,3,15,128,-1,129,1;";
    auto v22 = gd::loadLevelFromString(v22Str, "v22");
    check(v22.level.reverseGameplay, "2.2 header: kA20 reverseGameplay=true");
    check(v22.level.allowMultiRotation, "2.2 header: kA27 allowMultiRotation=true");
    check(v22.level.enablePlayerSqueeze, "2.2 header: kA31 enablePlayerSqueeze=true");
    check(v22.level.fixGravityBug, "2.2 header: kA32 fixGravityBug=true");
    check(v22.level.fixNegativeScale, "2.2 header: kA33 fixNegativeScale=true");
    check(v22.level.fixRobotJump, "2.2 header: kA34 fixRobotJump=true");
    check(v22.level.dynamicLevelHeight, "2.2 header: kA37 dynamicLevelHeight=true");
    check(v22.level.fixRadiusCollision, "2.2 header: kA39 fixRadiusCollision=true");
    check(v22.level.allowStaticRotate, "2.2 header: kA41 allowStaticRotate=true");
    check(v22.level.decreaseBoostSlide, "2.2 header: kA45 decreaseBoostSlide=true");
    check(v22.level.startFreeMode, "2.2 header: kA49 startFreeMode=true");
    check(v22.level.objects.size() == 1 && v22.level.objects[0].flipX,
          "2.2 fixNegativeScale flips negative scaleX into flipX");

    gd::Simulation sim(v22.level);
    check(sim.player().fixGravityBug, "Simulation applies fixGravityBug from header");
    check(sim.player().isGoingLeft, "Simulation applies reverseGameplay from header");
    check(!sim.hasPortalBounds(), "Simulation applies startFreeMode (disables ship corridor bounds)");
    sim.runTicks(40);
    check(sim.player().position.x < -30.0f, "reverseGameplay moves player leftward from tick 0");
}

void testClassicTeleportPortal747() {
    // Classic blue teleport portal at x=100, y=15 (worldY=105) with key 54 = +180 -> teleports to y=285, keeps X
    std::string lvlStr = "kA2,0,kA4,0;1,747,2,100,3,15,54,180;";
    auto loaded = gd::loadLevelFromString(lvlStr, "tp747");
    gd::Simulation sim(loaded.level);

    float maxY = 0.0f;
    float xBefore = 0.0f;
    float xAfter = 0.0f;
    for (int t = 0; t < 150; ++t) {
        float prevX = sim.player().position.x;
        float prevY = sim.player().position.y;
        sim.stepTick();
        if (sim.player().position.y - prevY > 100.0f) {
            xBefore = prevX;
            xAfter = sim.player().position.x;
            maxY = sim.player().position.y;
            break;
        }
    }
    check(maxY > 270.0f && maxY < 295.0f, "Classic 747 teleports player up by key 54 (+180u to ~285u)");
    check(std::abs(xAfter - xBefore) < 2.5f && xAfter > 70.0f && xAfter < 80.0f,
          "Classic 747 preserves player X across teleport at portal entry edge");
}

void testTeleport22PortalAndOrb() {
    // 2.2 Teleport Portal (2902) targeting group 5 at (400, 300) with gravityMode=2 (upside down) & staticForce=0 (zero vy)
    // Plus a Teleport Orb (3027) at (430, 300) targeting group 6 at (700, 150) with gravityMode=1 (normal)
    std::string lvlStr =
        "kA2,0,kA4,0;"
        "1,2902,2,100,3,15,51,5,345,1,346,0,354,2;"
        "1,749,2,400,3,210,57,5;"
        "1,3027,2,430,3,210,51,6,354,1;"
        "1,749,2,700,3,60,57,6;";
    auto loaded = gd::loadLevelFromString(lvlStr, "tp22");
    gd::Simulation sim(loaded.level);

    // Run until we cross x=100 (portal 2902)
    bool hitPortal = false;
    int portalTick = -1;
    for (int t = 0; t < 200; ++t) {
        sim.stepTick();
        if (sim.player().position.x > 380.0f) {
            hitPortal = true;
            portalTick = t;
            break;
        }
    }
    check(hitPortal, "2.2 TeleportPortal (2902) teleports player to group 5 X=400");
    check(sim.player().isUpsideDown, "2.2 TeleportPortal gravityMode=2 flips player upside down");
    check(sim.player().position.y > 280.0f, "2.2 TeleportPortal teleports player to group 5 Y=300");

    // Now press Jump while reaching the TeleportOrb (3027) at x=430
    sim.setInputs({gd::InputEvent{portalTick + 10, true, gd::PlayerButton::Jump}});
    bool hitOrb = false;
    for (int t = 0; t < 100; ++t) {
        sim.stepTick();
        if (sim.player().position.x > 680.0f) {
            hitOrb = true;
            break;
        }
    }
    check(hitOrb, "2.2 TeleportOrb (3027) activates on jump input and teleports to group 6 X=700");
    check(!sim.player().isUpsideDown, "2.2 TeleportOrb gravityMode=1 restores normal gravity");

    // Test saveOffset + ignoreX + staticForce boost
    std::string lvlOffset =
        "kA2,0,kA4,0;"
        "1,2902,2,100,3,15,51,10,351,1,352,1,345,1,346,12;"
        "1,749,2,500,3,215,57,10;";
    auto loadedOff = gd::loadLevelFromString(lvlOffset, "tp_off");
    gd::Simulation simOff(loadedOff.level);
    for (int t = 0; t < 120; ++t) {
        simOff.stepTick();
        if (simOff.player().position.y > 250.0f) break;
    }
    check(simOff.player().position.y > 250.0f, "TeleportPortal with ignoreX=1 still teleports Y");
    check(simOff.player().position.x < 250.0f, "TeleportPortal with ignoreX=1 preserves X");
}

void testFollowTrigger() {
    // Leader (group 1) moves by (+60, +90) over 0.25s via MoveTrigger at x=50.
    // Follower (group 2) follows group 1 via FollowTrigger (1347) with xMod=-0.5, yMod=2.0 over 0.5s.
    std::string lvlStr =
        "kA2,0,kA4,0;"
        "1,1,2,300,3,200,57,1;"
        "1,1,2,300,3,300,57,2;"
        "1,1347,2,40,3,0,51,2,71,1,10,0.5,72,-0.5,73,2.0;"
        "1,901,2,50,3,0,51,1,28,60,29,90,10,0.25;";
    auto loaded = gd::loadLevelFromString(lvlStr, "follow");
    gd::Simulation sim(loaded.level);

    // Run halfway, checkpoint, continue, restore, and verify determinism
    sim.runTicks(80);
    auto cp = sim.captureState();
    sim.runTicks(120);
    float leaderX1 = sim.objects()[0].position.x;
    float leaderY1 = sim.objects()[0].position.y;
    float followX1 = sim.objects()[1].position.x;
    float followY1 = sim.objects()[1].position.y;

    check(near(leaderX1, 360.0, 0.5) && near(leaderY1, 380.0, 0.5),
          "Leader moved by (+60, +90) to (360, 380)");
    check(near(followX1, 270.0, 0.5) && near(followY1, 570.0, 0.5),
          "FollowTrigger (1347) moved follower by (-30, +180) to (270, 570)");

    sim.restoreState(cp);
    sim.runTicks(120);
    check(near(sim.objects()[1].position.x, followX1, 1e-4) &&
          near(sim.objects()[1].position.y, followY1, 1e-4),
          "FollowTrigger checkpoint save/restore is bit-exact");
}

void testTouchTrigger() {
    // Hazard (group 5) at x=200 on ground; TouchTrigger (1595) at x=30 with holdMode=0, toggleMode=0 (toggle)
    // Pressing jump once toggles group 5 OFF -> player survives!
    std::string lvlStr =
        "kA2,0,kA4,0;"
        "1,1595,2,30,3,0,51,5,81,0,82,0;"
        "1,8,2,200,3,15,57,5;";
    auto loaded = gd::loadLevelFromString(lvlStr, "touch_toggle");

    // Without clicking: dies on spike
    {
        gd::Simulation sim(loaded.level);
        sim.runTicks(200);
        check(sim.isDead(), "TouchTrigger baseline: without input, spike kills player");
    }

    // Clicking at tick 50 (after crossing x=30) toggles group 5 OFF -> survives!
    {
        gd::Simulation sim(loaded.level);
        sim.setInputs({
            gd::InputEvent{50, true, gd::PlayerButton::Jump},
            gd::InputEvent{55, false, gd::PlayerButton::Jump},
        });
        sim.runTicks(250);
        check(!sim.isDead() && sim.objects()[1].isToggledOff,
              "TouchTrigger (1595) toggles group 5 OFF on press and player survives");
    }

    // Hold mode + ToggleOn (81=1, 82=1): group 6 starts toggled off via ToggleTrigger; hold turns ON, release turns OFF
    std::string lvlHold =
        "kA2,0,kA4,0;"
        "1,1049,2,10,3,0,51,6,56,0;"
        "1,1595,2,20,3,0,51,6,81,1,82,1;"
        "1,1,2,400,3,200,57,6;";
    auto loadedHold = gd::loadLevelFromString(lvlHold, "touch_hold");
    gd::Simulation simHold(loadedHold.level);
    simHold.setInputs({
        gd::InputEvent{40, true, gd::PlayerButton::Jump},
        gd::InputEvent{60, false, gd::PlayerButton::Jump},
    });
    simHold.runTicks(45);
    check(!simHold.objects()[2].isToggledOff, "TouchTrigger holdMode=1 enables group while held");
    simHold.runTicks(30);
    check(simHold.objects()[2].isToggledOff, "TouchTrigger holdMode=1 disables group on release");
}

void testCollisionBlocksAndTriggers() {
    // Dynamic CollisionBlock A (blockId=1, group 10) moves into static CollisionBlock B (blockId=2).
    // CollisionTrigger (1815) watches A=1, B=2 -> activateGroup=0 disables spike (group 20).
    // Also a triggerOnExit watcher (93=1) re-enables group 20 when A passes through and exits B!
    std::string lvlStr =
        "kA2,0,kA4,0;"
        "1,1816,2,100,3,300,57,10,80,1,94,1;"
        "1,1816,2,160,3,300,80,2,94,0;"
        "1,1815,2,10,3,0,51,20,56,0,80,1,95,2,93,0;"
        "1,1815,2,10,3,0,51,20,56,1,80,1,95,2,93,1;"
        "1,901,2,20,3,0,51,10,28,150,29,0,10,0.5;"
        "1,8,2,500,3,15,57,20;";
    auto loaded = gd::loadLevelFromString(lvlStr, "collision_ab");
    gd::Simulation sim(loaded.level);

    bool sawDisabled = false;
    bool sawReenabledAfterDisable = false;
    for (int t = 0; t < 200; ++t) {
        sim.stepTick();
        bool off = sim.objects()[5].isToggledOff;
        if (off) sawDisabled = true;
        if (sawDisabled && !off) sawReenabledAfterDisable = true;
    }
    check(sawDisabled, "CollisionTrigger (1815) fires on CollisionBlock A/B enter and disables group 20");
    check(sawReenabledAfterDisable, "CollisionTrigger (1815) with triggerOnExit=1 fires on A/B exit and re-enables group 20");

    // Player 1 collision with CollisionBlock B (138=1) + InstantCollision (3609) branching True/False
    std::string lvlPlayerCol =
        "kA2,0,kA4,0;"
        "1,1816,2,100,3,15,80,7,94,0;"
        "1,1815,2,10,3,0,51,30,56,0,95,7,138,1;"
        "1,8,2,180,3,15,57,30;"
        "1,3609,2,100,3,0,51,40,71,41,56,0,95,7,138,1;"
        "1,1,2,600,3,200,57,40;"
        "1,1,2,650,3,200,57,41;";
    auto loadedP = gd::loadLevelFromString(lvlPlayerCol, "collision_p1");
    gd::Simulation simP(loadedP.level);
    simP.runTicks(220);
    check(!simP.isDead() && simP.objects()[2].isToggledOff,
          "CollisionTrigger with targetPlayer1=1 disables spike when Player 1 touches CollisionBlock");
    check(simP.objects()[4].isToggledOff && !simP.objects()[5].isToggledOff,
          "InstantCollisionTrigger (3609) takes True branch (group 40) when colliding at trigger X");
}

void testGravityTrigger() {
    // Low gravity (0.5x) via GravityTrigger (2066) at x=20 produces a much higher/longer cube jump than 1.0x
    auto runJumpPeak = [](const std::string& extraObj) {
        std::string s = "kA2,0,kA4,0;" + extraObj;
        auto loaded = gd::loadLevelFromString(s, "grav");
        gd::Simulation sim(loaded.level);
        sim.setInputs({
            gd::InputEvent{40, true, gd::PlayerButton::Jump},
            gd::InputEvent{45, false, gd::PlayerButton::Jump},
        });
        float peakY = 0.0f;
        for (int t = 0; t < 240; ++t) {
            sim.stepTick();
            if (sim.player().position.y > peakY) peakY = sim.player().position.y;
        }
        return std::pair<float, float>{peakY, sim.player().gravityMod};
    };

    auto [peakNormal, gNormal] = runJumpPeak("");
    auto [peakLow, gLow] = runJumpPeak("1,2066,2,20,3,0,148,0.5;");
    auto [peakHigh, gHigh] = runJumpPeak("1,2066,2,20,3,0,148,2.0;");

    check(near(gLow, 0.5, 1e-4) && peakLow > peakNormal + 40.0f,
          "GravityTrigger (2066) 0.5x increases jump apex significantly");
    check(near(gHigh, 2.0, 1e-4) && peakHigh < peakNormal - 20.0f,
          "GravityTrigger (2066) 2.0x reduces jump apex significantly");

    // P1-only vs P2-only targeting in Dual mode
    std::string dualGrav =
        "kA2,0,kA4,0,kA8,1;"
        "1,2066,2,20,3,0,148,0.4,138,1;"
        "1,2066,2,30,3,0,148,1.8,200,1;";
    auto loadedD = gd::loadLevelFromString(dualGrav, "dual_grav");
    gd::Simulation simD(loadedD.level);
    simD.runTicks(60);
    check(near(simD.player1().gravityMod, 0.4, 1e-4) && near(simD.player2().gravityMod, 1.8, 1e-4),
          "GravityTrigger (2066) respects P1-only (key 138) and P2-only (key 200) flags in Dual mode");
}

void testScaleTrigger() {
    // A spike at y=145 (worldY=235? Wait: y=50 -> worldY=140, center 140, base height 12 -> [134, 146])
    // Normal player on ground is [90, 120] -> clears it safely.
    // Scaling spike by scaleY=6.0 (height -> 72 -> [104, 176]) kills the player!
    std::string baseLvl = "kA2,0,kA4,0;1,8,2,180,3,50,57,10;";
    std::string scaledLvl =
        "kA2,0,kA4,0;"
        "1,8,2,180,3,50,57,10;"
        "1,2067,2,30,3,0,51,10,10,0.2,150,1.0,151,6.0;";
    {
        auto loaded = gd::loadLevelFromString(baseLvl, "scale_base");
        gd::Simulation sim(loaded.level);
        sim.runTicks(200);
        check(!sim.isDead(), "ScaleTrigger baseline: unscaled high spike does not hit ground player");
    }
    {
        auto loaded = gd::loadLevelFromString(scaledLvl, "scale_grow");
        gd::Simulation sim(loaded.level);
        sim.runTicks(80);
        auto cp = sim.captureState();
        sim.runTicks(120);
        bool dead1 = sim.isDead();
        float h1 = sim.objects()[0].height;
        check(dead1 && h1 > 65.0f, "ScaleTrigger (2067) enlarges hitbox over duration and kills player");

        sim.restoreState(cp);
        sim.runTicks(120);
        check(sim.isDead() == dead1 && near(sim.objects()[0].height, h1, 1e-3),
              "ScaleTrigger checkpoint save/restore preserves dynamic hitbox width/height");
    }

    // onlyMove=1 (key 133) + centerGroupId + divideX=1 (key 153): scales offset without changing size
    std::string onlyMoveLvl =
        "kA2,0,kA4,0;"
        "1,1,2,200,3,200,57,1;"
        "1,1,2,300,3,200,57,2;"
        "1,2067,2,20,3,0,51,2,71,1,10,0,150,2.0,151,1.0,153,1,133,1;";
    auto loadedOM = gd::loadLevelFromString(onlyMoveLvl, "scale_only_move");
    gd::Simulation simOM(loadedOM.level);
    simOM.runTicks(40);
    check(near(simOM.objects()[1].position.x, 250.0, 0.5) && near(simOM.objects()[1].width, 30.0, 1e-3),
          "ScaleTrigger with divideX=1 and onlyMove=1 halves distance to center without changing width");
}

void testRealWorldRegressions() {
    // 1) setupCustomSprites Decoration IDs (persp_outline 506..640, 943..951, etc. + User Coin 1329 + Particle 3800) must NOT be solid
    check(!gd::lookupObjectSpec(506).recognized, "ID 506 (persp_outline_01) is Decoration, not Solid");
    check(!gd::lookupObjectSpec(507).recognized, "ID 507 (persp_outline_02) is Decoration, not Solid");
    check(!gd::lookupObjectSpec(640).recognized, "ID 640 (persp_outline) is Decoration, not Solid");
    check(!gd::lookupObjectSpec(945).recognized, "ID 945 (2.0 persp_outline) is Decoration, not Solid");
    check(!gd::lookupObjectSpec(1329).recognized, "ID 1329 (User Coin) is not Solid");
    check(!gd::lookupObjectSpec(3800).recognized, "ID 3800 (Particle) is not Solid");

    // 2) Post-teleport portal activation on the same tick (CraZy II 2 pattern: 747 teleports directly onto ShipPortal 13)
    std::string crazyStart =
        "kA2,0,kA4,0;"
        "1,747,2,15,3,45,54,546;"
        "1,13,2,15,3,601;"
        "1,507,2,-9.5,3,567,6,90,128,2,129,2;";
    auto loadedCrazy = gd::loadLevelFromString(crazyStart, "crazy_start");
    gd::Simulation simCrazy(loadedCrazy.level);
    simCrazy.runTicks(5);
    check(!simCrazy.isDead() && simCrazy.player().isShip() && simCrazy.player().position.y > 650.0f,
          "Classic 747 teleport directly onto ShipPortal activates Ship on same tick and ignores 507 deco");

    // 3) Exact GameObject::isFacingDown for angled & 90-deg GravityPads (Bloodbath 2 & Acu 2)
    std::string padAngles =
        "kA2,0,kA4,0;"
        "1,67,2,100,3,15,6,119,5,1;"   // Bloodbath floor slope pad -> facing UP (facingDown=false)
        "1,67,2,200,3,15,6,-119,5,0;"  // Bloodbath ceiling slope pad -> facing DOWN (facingDown=true)
        "1,67,2,300,3,15,6,-90,5,0;"   // Acu 2 -90deg pad fy=0 -> facing UP (facingDown=false)
        "1,67,2,400,3,15,6,-90,5,1;";  // Acu 2 -90deg pad fy=1 -> facing DOWN (facingDown=true)
    auto loadedPads = gd::loadLevelFromString(padAngles, "pad_angles");
    check(loadedPads.level.objects.size() == 4, "Loaded 4 angled GravityPads");
    check(!loadedPads.level.objects[0].facingDown, "GravityPad rot=119 fy=1 -> facingDown=false (UP)");
    check(loadedPads.level.objects[1].facingDown,  "GravityPad rot=-119 fy=0 -> facingDown=true (DOWN)");
    check(!loadedPads.level.objects[2].facingDown, "GravityPad rot=-90 fy=0 -> facingDown=false (UP)");
    check(loadedPads.level.objects[3].facingDown,  "GravityPad rot=-90 fy=1 -> facingDown=true (DOWN)");
}

} // namespace

int main() {
    testObjectTableNewIds();
    testHeaderPhysicsFlags();
    testClassicTeleportPortal747();
    testTeleport22PortalAndOrb();
    testFollowTrigger();
    testTouchTrigger();
    testCollisionBlocksAndTriggers();
    testGravityTrigger();
    testScaleTrigger();
    testRealWorldRegressions();

    if (gFailures == 0) {
        std::cout << "\nALL ADVANCED MECHANICS TESTS PASSED!\n";
        return 0;
    }
    std::cerr << "\n" << gFailures << " TEST(S) FAILED!\n";
    return 1;
}

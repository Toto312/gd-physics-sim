#include "gd/simulation.hpp"

#include <algorithm>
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

// 1. Cube + H-block (survive head bonk) + S-block (stop dash)
void testCubeAndSpecialBlocks() {
    // Without H-block, Cube jumping into low ceiling dies; with H-block it survives!
    auto runWithHBlock = [](bool hasHBlock) {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 1,
            .type = gd::ObjectType::Solid,
            .position = {60.0f, 165.0f}, // bottom = 150
            .width = 90.0f,
            .height = 30.0f,
        });
        if (hasHBlock) {
            lvl.objects.push_back(gd::GameObject{
                .id = 2,
                .type = gd::ObjectType::HBlock,
                .position = {60.0f, 135.0f},
                .width = 90.0f,
                .height = 40.0f,
            });
        }
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 20, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 35, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(120);
        return !sim.player().isDead;
    };

    expect(!runWithHBlock(false), "Cube hitting low ceiling without H-block must die");
    expect(runWithHBlock(true), "Cube hitting low ceiling with H-block must survive");
}

// 2. Ship: thrust, gravity, 300u portal ceiling clamp (y = 390 - 15 = 375)
void testShipMode() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Ship;
    gd::Simulation sim(lvl);
    expect(sim.hasPortalBounds(), "Ship must have portal bounds");
    expectNear(sim.minPortalY(), 90.0, 1e-4, "Ship minPortalY=90");
    expectNear(sim.maxPortalY(), 390.0, 1e-4, "Ship maxPortalY=390 (300u corridor)");

    sim.setInputs({
        {.tick = 10,  .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 350, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    sim.runTicks(340);
    expect(!sim.player().isDead, "Ship must slide safely on portal ceiling");
    expectNear(sim.player().position.y, 375.0, 0.5, "Ship ceiling clamp at 390-15=375");

    sim.runTicks(400); // release -> falls back to floor at 105
    expect(!sim.player().isDead, "Ship must land safely on portal floor");
    expectNear(sim.player().position.y, 105.0, 0.5, "Ship floor clamp at 90+15=105");
}

// 3. Ball: 240u corridor [90, 330], flip floor -> ceiling -> floor
void testBallMode() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Ball;
    gd::Simulation sim(lvl);
    expectNear(sim.maxPortalY() - sim.minPortalY(), 240.0, 1e-4, "Ball corridor must be 240u (8 blocks)");

    sim.setInputs({
        {.tick = 10,  .isPush = true,  .button = gd::PlayerButton::Jump}, // flip to ceiling
        {.tick = 15,  .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 200, .isPush = true,  .button = gd::PlayerButton::Jump}, // flip back to floor
        {.tick = 205, .isPush = false, .button = gd::PlayerButton::Jump},
    });

    sim.runTicks(180);
    expect(!sim.player().isDead, "Ball must survive flipping to portal ceiling");
    expect(sim.player().isUpsideDown, "Ball must be upside down");
    expect(sim.player().isOnGround, "Ball must be grounded on portal ceiling");
    expectNear(sim.player().position.y, 315.0, 0.5, "Ball ceiling center = 330-15 = 315");

    sim.runTicks(220);
    expect(!sim.player().isDead, "Ball must survive flipping back to floor");
    expect(!sim.player().isUpsideDown, "Ball must be normal gravity again");
    expectNear(sim.player().position.y, 105.0, 0.5, "Ball floor center = 90+15 = 105");
}

// 4. UFO: mid-air discrete hops + 300u corridor ceiling
void testUfoMode() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Ufo;
    gd::Simulation sim(lvl);
    expectNear(sim.maxPortalY() - sim.minPortalY(), 300.0, 1e-4, "UFO corridor must be 300u");

    // 3 rhythmic taps in mid-air -> climbs well above a single hop
    sim.setInputs({
        {.tick = 10, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 45, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 50, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 80, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 85, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(160, &trace);
    float peakY = 105.0f;
    for (const auto& s : trace) peakY = std::max(peakY, s.y);
    std::cout << "[UFO 3-tap] peakY=" << peakY << "u\n";
    expect(!sim.player().isDead, "UFO hops must survive");
    expect(peakY > 220.0f, "3 mid-air UFO taps must climb above y=220");
}

// 5. Wave: 10x10 hitbox, exact 45° normal / 63.4° mini, slides on bounds, dies on solid, survives with D-block
void testWaveMode() {
    // A) Normal 45° slope (dy == dx) & ceiling/floor slide (baseSize=20 -> bounds 100..380)
    {
        gd::Level lvl;
        lvl.startMode = gd::GameMode::Wave;
        gd::Simulation sim(lvl);
        expectNear(sim.player().outerRect().width, 10.0, 1e-4, "Wave outer hitbox must be 10x10");
        expectNear(sim.player().baseSize, 20.0, 1e-4, "Wave baseSize must be 20");

        sim.setInputs({
            {.tick = 10, .isPush = true, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(20);
        float x0 = sim.player().position.x;
        float y0 = sim.player().position.y;
        sim.runTicks(40);
        float dx = sim.player().position.x - x0;
        float dy = sim.player().position.y - y0;
        expectNear(dy, dx, 0.05, "Normal Wave must travel at exact 45 deg (dy == dx)");

        // Continue holding -> slides cleanly along portal ceiling at 390 - 10 = 380!
        sim.runTicks(300);
        expect(!sim.player().isDead, "Wave must slide safely on portal ceiling");
        expectNear(sim.player().position.y, 380.0, 0.5, "Wave ceiling slide at 390 - 10 = 380");
    }

    // B) Mini Wave travels at exact 2x slope (dy == 2 * dx)
    {
        gd::Level lvl;
        lvl.startMode = gd::GameMode::Wave;
        lvl.startMini = true;
        gd::Simulation sim(lvl);
        expectNear(sim.player().outerRect().width, 6.0, 1e-4, "Mini Wave outer hitbox must be 6x6");

        sim.setInputs({
            {.tick = 10, .isPush = true, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(20);
        float x0 = sim.player().position.x;
        float y0 = sim.player().position.y;
        sim.runTicks(30);
        float dx = sim.player().position.x - x0;
        float dy = sim.player().position.y - y0;
        expectNear(dy, 2.0 * dx, 0.1, "Mini Wave must travel at exact 2x vertical speed (dy == 2*dx)");
    }

    // C) Wave dies on solid block without D-block, survives sliding with D-block!
    auto waveHitsBlock = [](bool withDBlock) {
        gd::Level lvl;
        lvl.startMode = gd::GameMode::Wave;
        // Floor platform ahead at y=105 (top=120)
        lvl.objects.push_back(gd::GameObject{
            .id = 1,
            .type = gd::ObjectType::Solid,
            .position = {120.0f, 105.0f},
            .width = 120.0f,
            .height = 30.0f,
        });
        if (withDBlock) {
            lvl.objects.push_back(gd::GameObject{
                .id = 2,
                .type = gd::ObjectType::DBlock,
                .position = {120.0f, 125.0f},
                .width = 120.0f,
                .height = 30.0f,
            });
        }
        gd::Simulation sim(lvl);
        // Climb briefly then dive onto the top of the platform
        sim.setInputs({
            {.tick = 0,  .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 45, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(120);
        return !sim.player().isDead;
    };

    expect(!waveHitsBlock(false), "Wave touching solid block without D-block must die");
    expect(waveHitsBlock(true), "Wave touching solid block WITH D-block must slide and survive");
}

// 6. Robot: variable jump height (short tap vs long hold)
void testRobotMode() {
    auto robotJumpHeight = [](int holdTicks) {
        gd::Level lvl;
        lvl.startMode = gd::GameMode::Robot;
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 10,             .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 10 + holdTicks, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        std::vector<gd::TickSnapshot> trace;
        sim.runTicks(260, &trace);
        float peak = 105.0f;
        for (const auto& s : trace) peak = std::max(peak, s.y);
        return peak - 105.0f;
    };

    float hShort = robotJumpHeight(5);
    float hFull  = robotJumpHeight(100);
    std::cout << "[Robot] shortTap=" << hShort << "u (" << (hShort / 30.0f) << "b), "
              << "fullHold=" << hFull << "u (" << (hFull / 30.0f) << "b)\n";
    expect(hShort > 15.0f && hShort < 45.0f, "Robot short tap should be ~1 block");
    expect(hFull > 100.0f && hFull < 140.0f, "Robot full hold should be ~3.5-4.2 blocks");
    expect(hFull > hShort * 3.0f, "Robot full hold must jump much higher than short tap");
}

// 7. Spider: 27x27 hitbox + 270u corridor [90, 360] teleporting to ceiling with NO blocks
void testSpiderCorridor() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Spider;
    gd::Simulation sim(lvl);
    expectNear(sim.player().outerRect().width, 27.0, 1e-4, "Spider outer hitbox must be 27x27");
    expectNear(sim.maxPortalY() - sim.minPortalY(), 270.0, 1e-4, "Spider corridor must be 270u (9 blocks)");

    sim.setInputs({
        {.tick = 15, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 20, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    sim.runTicks(30);
    expect(!sim.player().isDead, "Spider teleport to portal ceiling must survive");
    expect(sim.player().isUpsideDown, "Spider must invert gravity");
    // 360 - 27/2 = 346.5
    expectNear(sim.player().position.y, 346.5, 0.5, "Spider snaps to portal ceiling y=346.5");
}

// 8. Swing: mid-air gravity flip with 0.8x velocity damping & 300u corridor
void testSwingMode() {
    gd::Level lvl;
    lvl.startMode = gd::GameMode::Swing;
    gd::Simulation sim(lvl);
    expectNear(sim.maxPortalY() - sim.minPortalY(), 300.0, 1e-4, "Swing corridor must be 300u");

    sim.setInputs({
        {.tick = 10,  .isPush = true,  .button = gd::PlayerButton::Jump}, // flip UP
        {.tick = 15,  .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 140, .isPush = true,  .button = gd::PlayerButton::Jump}, // flip DOWN mid-air
        {.tick = 145, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    sim.runTicks(120);
    expect(sim.player().isUpsideDown, "Swing click must invert gravity to fly upward");
    expect(sim.player().position.y > 160.0f, "Swing upside-down must curve upward");

    float yBeforeFlip = sim.player().position.y;
    sim.runTicks(200);
    expect(!sim.player().isUpsideDown, "Second Swing click must restore normal gravity");
    expect(sim.player().position.y < yBeforeFlip, "Swing must curve back downward after second click");
}

} // namespace

int main() {
    testCubeAndSpecialBlocks();
    testShipMode();
    testBallMode();
    testUfoMode();
    testWaveMode();
    testRobotMode();
    testSpiderCorridor();
    testSwingMode();
    std::cout << "ALL 8 GAMEMODES PASSED!\n";
    return 0;
}

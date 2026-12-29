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

// 1. Verify 240 Hz quantization matches GJBaseGameLayer::getModifiedDelta
void testTickQuantization() {
    gd::Simulation sim;
    // One 60 FPS frame (1/60s) should produce exactly 4 physics ticks (240 Hz)
    int steps = sim.update(1.0f / 60.0f);
    expect(steps == 4, "1/60s frame must run 4 ticks at 240 Hz");
    expect(sim.tickIndex() == 4, "tickIndex should be 4");

    // 60 frames of 1/60s should total 240 ticks = 1.0 second
    for (int i = 1; i < 60; ++i) {
        sim.update(1.0f / 60.0f);
    }
    expect(sim.tickIndex() == 240, "60 frames at 60 FPS must equal 240 ticks");
    expectNear(sim.totalTime(), 1.0, 1e-9, "240 ticks must equal 1.0 second");
    // Normal 1x horizontal speed: 0.9 * 5.7700018882751465 * 60 = 311.580102 units/sec
    expectNear(sim.player().position.x, 311.5801, 0.05, "1x speed distance in 1s");
}

// 2. Verify normal 1x cube jump height (~2.1-2.2 blocks = ~64-66 units above ground) & air time (~0.42s)
void testNormalCubeJump() {
    gd::Simulation sim;
    sim.setInputs({
        {.tick = 10, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 20, .isPush = false, .button = gd::PlayerButton::Jump},
    });

    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(200, &trace);

    float peakY = 105.0f;
    int landTick = -1;
    float startX = 0.0f;
    float landX = 0.0f;
    for (const auto& s : trace) {
        if (s.tick == 11) startX = s.x;
        if (s.y > peakY) peakY = s.y;
        if (s.tick > 15 && s.onGround && landTick < 0) {
            landTick = s.tick;
            landX = s.x;
        }
    }

    float jumpHeight = peakY - 105.0f;
    float jumpDist = landX - startX;
    std::cout << "[Normal 1x unbuffered jump] height=" << jumpHeight << "u (" << (jumpHeight / 30.0f)
              << " blocks), airTicks=" << (landTick - 11) << ", dist=" << jumpDist << "u ("
              << (jumpDist / 30.0f) << " blocks)\n";

    // Known GD 1x cube jump: ~64.5-66 units high (~2.15-2.2 blocks), ~130 units (~4.3 blocks) distance
    expect(jumpHeight > 63.0f && jumpHeight < 68.0f, "1x cube jump height should be ~65 units");
    expect(landTick > 90 && landTick < 125, "1x cube jump air time should be ~100 ticks (~0.42s)");
    expect(jumpDist > 120.0f && jumpDist < 145.0f, "1x cube jump distance should be ~4.3 blocks");
}

// 3. Verify GD's famous buffered vs unbuffered jump height difference!
void testBufferedVsUnbufferedJump() {
    // Unbuffered: press Jump on tick 10 while already on ground -> pushButton calls updateJump(0.0f)
    gd::Simulation unbuf;
    unbuf.setInputs({
        {.tick = 10, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    std::vector<gd::TickSnapshot> tUnbuf;
    unbuf.runTicks(150, &tUnbuf);
    float peakUnbuf = 105.0f;
    for (const auto& s : tUnbuf) peakUnbuf = std::max(peakUnbuf, s.y);

    // Buffered: hold Jump continuously across landing -> second jump starts inside PlayerObject::update
    gd::Simulation buf;
    buf.setInputs({
        {.tick = 10, .isPush = true, .button = gd::PlayerButton::Jump},
    });
    std::vector<gd::TickSnapshot> tBuf;
    buf.runTicks(250, &tBuf);
    float peakSecond = 105.0f;
    for (const auto& s : tBuf) {
        if (s.tick > 120) {
            peakSecond = std::max(peakSecond, s.y);
        }
    }

    std::cout << "[Buffered vs Unbuffered] unbufPeak=" << (peakUnbuf - 105.0f)
              << "u, bufferedPeak=" << (peakSecond - 105.0f) << "u\n";
    expect(peakSecond > peakUnbuf, "GD buffered jump must peak slightly higher than unbuffered jump");
}

// 4. Verify landing on top of a solid block vs crashing into its side
void testSolidBlockLandingAndCrash() {
    // A) Jump onto a 1-block platform at x=120, y=105 (top=120)
    gd::Level lvlLand;
    lvlLand.objects.push_back(gd::GameObject{
        .id = 1,
        .type = gd::ObjectType::Solid,
        .position = {120.0f, 105.0f},
        .width = 60.0f,
        .height = 30.0f,
    });
    gd::Simulation simLand(lvlLand);
    simLand.setInputs({
        {.tick = 5,  .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 20, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    std::vector<gd::TickSnapshot> trace;
    simLand.runTicks(120, &trace);

    bool landedOnBlock = false;
    for (const auto& s : trace) {
        if (s.onGround && std::abs(s.y - 135.0f) < 0.01f) { // blockTop(120) + halfPlayer(15) = 135
            landedOnBlock = true;
            break;
        }
    }
    expect(!simLand.player().isDead, "Player should survive landing on block");
    expect(landedOnBlock, "Player should land cleanly on top of block at y=135");

    // B) Run straight into a wall block without jumping -> must die on inner hitbox collision
    gd::Level lvlCrash;
    lvlCrash.objects.push_back(gd::GameObject{
        .id = 2,
        .type = gd::ObjectType::Solid,
        .position = {100.0f, 105.0f},
        .width = 30.0f,
        .height = 30.0f,
    });
    gd::Simulation simCrash(lvlCrash);
    simCrash.runTicks(120);
    expect(simCrash.player().isDead, "Player running head-on into solid block must die");
}

// 5. Verify hazard collision kills player
void testHazardDeath() {
    gd::Level lvl;
    lvl.objects.push_back(gd::GameObject{
        .id = 3,
        .type = gd::ObjectType::Hazard,
        .position = {90.0f, 100.0f},
        .width = 6.0f,
        .height = 12.0f,
    });
    gd::Simulation sim(lvl);
    sim.runTicks(100);
    expect(sim.player().isDead, "Player hitting spike hazard must die");
}

// 6. Verify strict determinism across runs
void testDeterminism() {
    gd::Simulation a, b;
    std::vector<gd::InputEvent> inputs = {
        {.tick = 12, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 30, .isPush = false, .button = gd::PlayerButton::Jump},
        {.tick = 130, .isPush = true, .button = gd::PlayerButton::Jump},
    };
    a.setInputs(inputs);
    b.setInputs(inputs);
    a.runTicks(300);
    b.runTicks(300);
    expect(a.player().position.x == b.player().position.x, "X must be bit-identical");
    expect(a.player().position.y == b.player().position.y, "Y must be bit-identical");
    expect(a.player().yVelocity == b.player().yVelocity, "yVelocity must be bit-identical");
}

} // namespace

int main() {
    testTickQuantization();
    testNormalCubeJump();
    testBufferedVsUnbufferedJump();
    testSolidBlockLandingAndCrash();
    testHazardDeath();
    testDeterminism();
    std::cout << "ALL CUBE PHYSICS TESTS PASSED!\n";
    return 0;
}

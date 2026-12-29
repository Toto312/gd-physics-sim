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

float peakHeightForPad(gd::ObjectType padType) {
    gd::Level lvl;
    lvl.objects.push_back(gd::GameObject{
        .id = 1,
        .type = padType,
        .position = {45.0f, 94.0f},
        .width = 24.0f,
        .height = 8.0f,
    });
    gd::Simulation sim(lvl);
    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(300, &trace);
    float peak = 105.0f;
    for (const auto& s : trace) peak = std::max(peak, s.y);
    return peak - 105.0f;
}

// 1. Pads: Pink < Yellow < Red launch heights + Gravity Pad flip
void testPads() {
    float hPink   = peakHeightForPad(gd::ObjectType::PinkJumpPad);
    float hYellow = peakHeightForPad(gd::ObjectType::YellowJumpPad);
    float hRed    = peakHeightForPad(gd::ObjectType::RedJumpPad);

    std::cout << "[Pads] Pink=" << hPink << "u (" << (hPink / 30.0f) << "b), "
              << "Yellow=" << hYellow << "u (" << (hYellow / 30.0f) << "b), "
              << "Red=" << hRed << "u (" << (hRed / 30.0f) << "b)\n";

    // Known GD pad heights: Pink ~1.9b (~57u), Yellow ~4.4b (~134u), Red ~6.9b (~209u)
    expect(hPink > 50.0f && hPink < 65.0f, "Pink pad height should be ~57u");
    expect(hYellow > 125.0f && hYellow < 145.0f, "Yellow pad height should be ~134u");
    expect(hRed > 195.0f && hRed < 220.0f, "Red pad height should be ~209u");
    expect(hPink < hYellow && hYellow < hRed, "Pad height ordering Pink < Yellow < Red");

    // Gravity Pad flips player upside down and sends them upward toward ceiling
    gd::Level lvlGrav;
    lvlGrav.objects.push_back(gd::GameObject{
        .id = 2,
        .type = gd::ObjectType::GravityPad,
        .position = {45.0f, 94.0f},
        .width = 24.0f,
        .height = 8.0f,
        .facingDown = false,
    });
    // Add a ceiling block to catch the flipped player
    lvlGrav.objects.push_back(gd::GameObject{
        .id = 3,
        .type = gd::ObjectType::Solid,
        .position = {200.0f, 240.0f},
        .width = 300.0f,
        .height = 30.0f,
    });
    gd::Simulation simGrav(lvlGrav);
    simGrav.runTicks(180);
    expect(simGrav.player().isUpsideDown, "Gravity pad must invert gravity");
    expect(!simGrav.player().isDead, "Player should land safely on ceiling block");
    expectNear(simGrav.player().position.y, 210.0, 0.5, "Upside-down player lands under ceiling y=225-15=210");
}

float peakHeightForOrb(gd::ObjectType orbType) {
    gd::Level lvl;
    // Put orb at mid-jump height so player flies into it while holding Jump (buffered orb click!)
    lvl.objects.push_back(gd::GameObject{
        .id = 10,
        .type = orbType,
        .position = {65.0f, 155.0f},
        .width = 36.0f,
        .height = 36.0f,
    });
    gd::Simulation sim(lvl);
    sim.setInputs({
        {.tick = 5,  .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
        // Press & buffer jump mid-air before touching orb
        {.tick = 30, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 90, .isPush = false, .button = gd::PlayerButton::Jump},
    });
    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(260, &trace);
    float peak = 105.0f;
    for (const auto& s : trace) peak = std::max(peak, s.y);
    return peak - 105.0f;
}

// 2. Orbs: Pink < Yellow < Red, Green orb gravity flip, Black (Drop) orb slam
void testOrbs() {
    float hPink   = peakHeightForOrb(gd::ObjectType::PinkJumpRing);
    float hYellow = peakHeightForOrb(gd::ObjectType::YellowJumpRing);
    float hRed    = peakHeightForOrb(gd::ObjectType::RedJumpRing);

    std::cout << "[Orbs] Pink=" << hPink << "u, Yellow=" << hYellow << "u, Red=" << hRed << "u\n";
    expect(hPink < hYellow && hYellow < hRed, "Orb peak ordering Pink < Yellow < Red");
    expect(hYellow > 100.0f, "Yellow orb mid-air should launch well above single jump");

    // Green orb flips gravity and pushes downward (in inverted gravity, "up" is -Y!)
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 11,
            .type = gd::ObjectType::GreenRing,
            .position = {65.0f, 155.0f},
            .width = 36.0f,
            .height = 36.0f,
        });
        lvl.objects.push_back(gd::GameObject{
            .id = 12,
            .type = gd::ObjectType::Solid,
            .position = {220.0f, 250.0f},
            .width = 300.0f,
            .height = 30.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 5,  .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
            {.tick = 30, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 80, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        sim.runTicks(80);
        expect(sim.player().isUpsideDown, "Green orb must flip gravity");
        expect(sim.player().yVelocity < 0.0, "Green orb must initially launch downward when flipping to upside-down");
    }

    // Black (Drop) orb slams player straight down at -15.0 velocity
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 13,
            .type = gd::ObjectType::DropRing,
            .position = {65.0f, 155.0f},
            .width = 36.0f,
            .height = 36.0f,
        });
        gd::Simulation sim(lvl);
        sim.setInputs({
            {.tick = 5,  .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 15, .isPush = false, .button = gd::PlayerButton::Jump},
            {.tick = 30, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 80, .isPush = false, .button = gd::PlayerButton::Jump},
        });
        std::vector<gd::TickSnapshot> trace;
        sim.runTicks(120, &trace);
        bool hitMinus15 = false;
        for (const auto& s : trace) {
            if (std::abs(s.yVelocity - (-15.0)) < 1e-6) hitMinus15 = true;
        }
        expect(hitMinus15, "Black orb must slam yVelocity to -15.0");
    }
}

// 3. Portals: Speed, Mini/Regular size, Gravity, and Gamemode portals
void testPortals() {
    gd::Level lvl;
    lvl.objects.push_back(gd::GameObject{
        .id = 20,
        .type = gd::ObjectType::SpeedPortal,
        .position = {30.0f, 105.0f},
        .width = 30.0f,
        .height = 60.0f,
        .portalSpeed = gd::Speed::Hyper, // 4x
    });
    lvl.objects.push_back(gd::GameObject{
        .id = 21,
        .type = gd::ObjectType::MiniSizePortal,
        .position = {80.0f, 105.0f},
        .width = 30.0f,
        .height = 60.0f,
    });
    lvl.objects.push_back(gd::GameObject{
        .id = 22,
        .type = gd::ObjectType::ShipPortal,
        .position = {140.0f, 105.0f},
        .width = 30.0f,
        .height = 60.0f,
    });

    gd::Simulation sim(lvl);
    sim.setInputs({
        // Hold fly once in Ship mode
        {.tick = 70, .isPush = true, .button = gd::PlayerButton::Jump},
    });
    sim.runTicks(160);

    expectNear(sim.player().playerSpeed, 1.6f, 1e-5, "4x speed portal sets playerSpeed=1.6");
    expectNear(sim.player().vehicleSize, 0.6f, 1e-5, "Mini portal sets vehicleSize=0.6");
    expect(sim.player().mode == gd::GameMode::Ship, "Ship portal switches mode to Ship");
    expect(sim.player().position.y > 160.0f, "Holding jump in Ship mode must fly upward");
}

// 4. Slopes: Uphill climb + launch boost, Uphill jump boost, Downhill slide, Hazard slope
void testSlopes() {
    // A) Uphill 45-degree slope chain (two 30x30 slopes rising from y=90..150)
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 30,
            .type = gd::ObjectType::Slope,
            .position = {60.0f, 105.0f}, // x=[45,75], y=[90,120]
            .width = 30.0f,
            .height = 30.0f,
            .slopeDir = gd::SlopeDirection::FloorUphill,
        });
        lvl.objects.push_back(gd::GameObject{
            .id = 31,
            .type = gd::ObjectType::Slope,
            .position = {90.0f, 135.0f}, // x=[75,105], y=[120,150]
            .width = 30.0f,
            .height = 30.0f,
            .slopeDir = gd::SlopeDirection::FloorUphill,
        });

        gd::Simulation sim(lvl);
        std::vector<gd::TickSnapshot> trace;
        sim.runTicks(200, &trace);

        bool touchedSlope = false;
        float peakY = 105.0f;
        for (const auto& s : trace) {
            if (s.onSlope) touchedSlope = true;
            peakY = std::max(peakY, s.y);
        }
        std::cout << "[Uphill 45deg Slope x2] peakY=" << peakY << "u (slopeTop=150, playerTopOfSlope=165)\n";
        expect(!sim.player().isDead, "Player should climb uphill slope without dying");
        expect(touchedSlope, "Player must snap onto uphill slope");
        // Player climbs to at least 165 (top of 2nd slope + 15) and launches higher via boostPlayer!
        expect(peakY > 180.0f, "Leaving uphill slope must launch player upward via boostPlayer");
    }

    // B) Downhill 45-degree slope ramp (4 tiles descending from y=210..90)
    //    When walking off a flat block at 1x speed, the cube overhangs 15u then arcs down onto the ramp!
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 32,
            .type = gd::ObjectType::Solid,
            .position = {15.0f, 150.0f}, // top=210
            .width = 60.0f,
            .height = 120.0f,
        });
        for (int i = 0; i < 4; ++i) {
            lvl.objects.push_back(gd::GameObject{
                .id = 33 + i,
                .type = gd::ObjectType::Slope,
                .position = {60.0f + 30.0f * i, 195.0f - 30.0f * i},
                .width = 30.0f,
                .height = 30.0f,
                .slopeDir = gd::SlopeDirection::FloorDownhill,
            });
        }
        gd::Simulation sim(lvl);
        sim.player().position = {0.0f, 225.0f}; // start on top of platform (top=210 + 15)
        sim.player().lastPosition = sim.player().position;

        std::vector<gd::TickSnapshot> trace;
        sim.runTicks(240, &trace);
        int slopeTicks = 0;
        for (const auto& s : trace) {
            if (s.onSlope) ++slopeTicks;
        }
        std::cout << "[Downhill 45deg Slope x4] slopeTicks=" << slopeTicks
                  << ", finalY=" << sim.player().position.y << "\n";
        expect(!sim.player().isDead, "Player should ride downhill slope safely");
        expect(slopeTicks > 10, "Player must catch and ride downhill slope ramp");
        expectNear(sim.player().position.y, 105.0, 0.05, "Player finishes back on ground y=105");
    }

    // C) Hazard slope kills player
    {
        gd::Level lvl;
        lvl.objects.push_back(gd::GameObject{
            .id = 34,
            .type = gd::ObjectType::Slope,
            .position = {60.0f, 105.0f},
            .width = 30.0f,
            .height = 30.0f,
            .slopeDir = gd::SlopeDirection::FloorUphill,
            .slopeIsHazard = true,
        });
        gd::Simulation sim(lvl);
        sim.runTicks(100);
        expect(sim.player().isDead, "Touching a hazard slope must kill player");
    }
}

// 5. Platformer: Left/Right accel & decel, wall stop (non-lethal), ceiling bonk (non-lethal), ice friction
void testPlatformer() {
    // A) Acceleration, deceleration, and non-lethal wall collision
    {
        gd::Level lvl;
        lvl.isPlatformer = true;
        // Solid wall at x=120 (left edge = 105 -> player stops at center x = 105 - 15 = 90)
        lvl.objects.push_back(gd::GameObject{
            .id = 40,
            .type = gd::ObjectType::Solid,
            .position = {120.0f, 105.0f},
            .width = 30.0f,
            .height = 60.0f,
        });
        // Low ceiling at y=165 (bottom = 150 -> player head-bonks at center y = 135)
        lvl.objects.push_back(gd::GameObject{
            .id = 41,
            .type = gd::ObjectType::Solid,
            .position = {0.0f, 165.0f},
            .width = 60.0f,
            .height = 30.0f,
        });

        gd::Simulation sim(lvl);

        // Stand still for 20 ticks -> must remain at x=0
        sim.runTicks(20);
        expectNear(sim.player().position.x, 0.0, 1e-6, "Platformer player at rest must not drift");

        // Jump under low ceiling -> head bonk must NOT kill player
        sim.setInputs({
            {.tick = 20, .isPush = true,  .button = gd::PlayerButton::Jump},
            {.tick = 30, .isPush = false, .button = gd::PlayerButton::Jump},
            // Walk right into wall at x=105
            {.tick = 80, .isPush = true,  .button = gd::PlayerButton::Right},
            {.tick = 260, .isPush = false, .button = gd::PlayerButton::Right},
            // Walk left back past x=0 and hit world boundary at x=-30
            {.tick = 320, .isPush = true,  .button = gd::PlayerButton::Left},
            {.tick = 520, .isPush = false, .button = gd::PlayerButton::Left},
        });

        sim.runTicks(240); // up to tick 260 (pressed against wall)
        expect(!sim.player().isDead, "Platformer head-bonk and wall collision must NOT kill player");
        expectNear(sim.player().position.x, 90.0, 0.05, "Wall at minX=105 stops player at center x=90");

        // Wait 40 ticks -> velocity must decelerate to 0
        sim.runTicks(40);
        expectNear(sim.player().platformerXVelocity, 0.0, 0.05, "Platformer velocity decelerates to 0");

        // Walk left into left world boundary at x=-30
        sim.runTicks(240);
        expectNear(sim.player().position.x, -30.0, 0.05, "Platformer world boundary clamps at x=-30");
    }

    // B) Ice block slides farther than normal block after releasing Right
    auto slideDistance = [](bool ice) {
        gd::Level lvl;
        lvl.isPlatformer = true;
        lvl.objects.push_back(gd::GameObject{
            .id = 50,
            .type = gd::ObjectType::Solid,
            .position = {150.0f, 105.0f}, // top = 120
            .width = 600.0f,
            .height = 30.0f,
            .isIceBlock = ice,
        });
        gd::Simulation sim(lvl);
        sim.player().position = {0.0f, 135.0f};
        sim.player().lastPosition = sim.player().position;
        sim.setInputs({
            {.tick = 5,   .isPush = true,  .button = gd::PlayerButton::Right},
            {.tick = 105, .isPush = false, .button = gd::PlayerButton::Right},
        });
        sim.runTicks(105);
        float xAtRelease = sim.player().position.x;
        sim.runTicks(200);
        return sim.player().position.x - xAtRelease;
    };

    float normalSlide = slideDistance(false);
    float iceSlide = slideDistance(true);
    std::cout << "[Platformer Ice] normalSlide=" << normalSlide << "u, iceSlide=" << iceSlide << "u\n";
    expect(iceSlide > normalSlide * 3.0f, "Ice block must slide much farther than normal ground");
}

} // namespace

int main() {
    testPads();
    testOrbs();
    testPortals();
    testSlopes();
    testPlatformer();
    std::cout << "ALL MECHANICS TESTS PASSED!\n";
    return 0;
}

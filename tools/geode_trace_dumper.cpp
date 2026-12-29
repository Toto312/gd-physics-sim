// Reference Geode SDK (GD 2.2091) mod hook for dumping exact 240 Hz physics traces
// while playing or replaying a .gdr/.gdr2 macro (e.g. via Eclipse Menu) in real Geometry Dash.
//
// Usage:
//   1. Drop this file into a Geode mod project (src/main.cpp) and load it alongside Eclipse Menu.
//   2. Play or replay a level in GD. On every 240 Hz physics step it appends to:
//      <geode-save-dir>/gd_physics_trace.csv
//   3. Validate tick-by-tick against our standalone C++ simulator:
//      ./build/gd_replay --level <level.txt> --replay <macro.gdr> --compare gd_physics_trace.csv --auto-align

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <fstream>
#include <iomanip>

using namespace geode::prelude;

namespace {
std::ofstream gTraceFile;
int gTick = 0;

void openTraceFile() {
    if (gTraceFile.is_open()) {
        gTraceFile.close();
    }
    auto path = Mod::get()->getSaveDir() / "gd_physics_trace.csv";
    gTraceFile.open(path, std::ios::trunc);
    gTraceFile << "tick,x,y,yVelocity,onGround,upsideDown,dead,p2X,p2Y,p2YVelocity\n";
    gTraceFile << std::fixed << std::setprecision(6);
    gTick = 0;
}
} // namespace

class $modify(TracePlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }
        openTraceFile();
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        openTraceFile();
    }
};

class $modify(TraceBaseGameLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    void update(float dt) {
        auto* p1 = m_player1;
        auto* p2 = m_player2;
        if (!p1 || !gTraceFile.is_open()) {
            GJBaseGameLayer::update(dt);
            return;
        }

        // Log after each 240 Hz step inside GJBaseGameLayer::update
        GJBaseGameLayer::update(dt);
        if (m_gameState.m_currentProgress > 0 || p1->getPositionX() > 0.0f) {
            ++gTick;
            gTraceFile << gTick << ','
                       << p1->getPositionX() << ','
                       << p1->getPositionY() << ','
                       << p1->m_yVelocity << ','
                       << (p1->m_isOnGround ? 1 : 0) << ','
                       << (p1->m_isUpsideDown ? 1 : 0) << ','
                       << (p1->m_isDead ? 1 : 0) << ','
                       << (p2 ? p2->getPositionX() : 0.0f) << ','
                       << (p2 ? p2->getPositionY() : 0.0f) << ','
                       << (p2 ? p2->m_yVelocity : 0.0) << '\n';
        }
    }
};

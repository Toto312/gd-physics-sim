// Reference Geode SDK (GD 2.2091 / Geode 6.2.0) mod for dumping exact 240 Hz physics traces
// while playing or replaying a .gdr2 macro (e.g. via Eclipse Menu) in real Geometry Dash.
//
// Hooks GJBaseGameLayer::checkCollisions so it logs ONCE per 240 Hz physics sub-tick
// regardless of monitor FPS (60/144/240 Hz), matching gd::Simulation::stepTick() 1:1.
//
// Output file:
//   <AppData>/Local/GeometryDash/geode/mods/toto.trace-dumper/gd_physics_trace.csv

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
    std::filesystem::path saveDir(Mod::get()->getSaveDir().string());
    std::error_code ec;
    std::filesystem::create_directories(saveDir, ec);
    auto path = saveDir / "gd_physics_trace.csv";
    gTraceFile.open(path, std::ios::trunc);
    gTraceFile << "tick,x,y,yVelocity,onGround,upsideDown,dead,p2X,p2Y,p2YVelocity\n";
    gTraceFile << std::fixed << std::setprecision(6);
    gTick = 0;
}
} // namespace

class $modify(TracePlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) {
            return false;
        }
        openTraceFile();
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        openTraceFile();
    }

    void onQuit() {
        if (gTraceFile.is_open()) {
            gTraceFile.flush();
            gTraceFile.close();
        }
        PlayLayer::onQuit();
    }
};

class $modify(TraceBaseGameLayer, GJBaseGameLayer) {
    int checkCollisions(PlayerObject* player, float dt, bool unk) {
        int res = GJBaseGameLayer::checkCollisions(player, dt, unk);

        // Log once per 240 Hz physics tick right after P1 collision resolution
        if (player == m_player1 && gTraceFile.is_open() && m_player1 != nullptr) {
            ++gTick;
            auto* p1 = m_player1;
            auto* p2 = m_player2;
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
            if (p1->m_isDead) {
                gTraceFile.flush();
            }
        }
        return res;
    }
};

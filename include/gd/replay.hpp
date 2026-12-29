#pragma once

#include "gd/simulation.hpp"
#include "gd/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace gd {

struct Replay {
    int formatVersion = 2; // 1 = GDR1 (JSON/MsgPack), 2 = GDR2 (binary), 0 = plain text/CSV
    std::string author;
    std::string description;
    std::string botName = "gd-physics-sim";
    std::string botVersion = "1";
    uint32_t levelId = 0;
    std::string levelName;

    float duration = 0.0f;
    int gameVersion = 22091;
    double framerate = 240.0;
    int seed = 0;
    int coins = 0;
    bool ldm = false;
    bool platformer = false;

    std::vector<uint64_t> deaths;
    std::vector<InputEvent> inputs; // Scaled to 240 Hz ticks and stably sorted by tick

    // Returns a copy of inputs with every tick shifted by tickOffset (clamped >= 0)
    std::vector<InputEvent> shiftedInputs(int tickOffset) const;
};

struct TraceFrame {
    int tick = 0;
    float x = 0.0f;
    float y = 0.0f;
    double yVelocity = 0.0;

    bool hasOnGround = false;
    bool onGround = false;
    bool hasUpsideDown = false;
    bool upsideDown = false;
    bool hasDead = false;
    bool dead = false;

    bool hasP2 = false;
    float p2X = 0.0f;
    float p2Y = 0.0f;
    double p2YVelocity = 0.0;
};

struct DivergenceSample {
    int tick = 0;
    float simX = 0.0f;
    float refX = 0.0f;
    float simY = 0.0f;
    float refY = 0.0f;
    double simVy = 0.0;
    double refVy = 0.0;
    float errX = 0.0f;
    float errY = 0.0f;
    double errVy = 0.0;
};

struct ValidationReport {
    int comparedTicks = 0;
    int matchedTicks = 0;
    float tolerance = 0.01f;

    float maxErrX = 0.0f;
    float maxErrY = 0.0f;
    double maxErrVy = 0.0;
    int maxErrXTick = -1;
    int maxErrYTick = -1;
    int maxErrVyTick = -1;

    int firstDivergenceTick = -1;
    std::vector<DivergenceSample> divergenceContext;

    bool passed() const { return comparedTicks > 0 && firstDivergenceTick < 0; }
};

// Auto-detects GDR2 binary ("GDR"), GDR1 JSON, GDR1 MessagePack, or plain text/CSV macro
Replay loadReplayFromBytes(const std::vector<uint8_t>& bytes);
Replay loadReplayFromFile(const std::string& path);

// Official GDReplayFormat v2 (Eclipse Menu / Mega Hack v9 compatible)
std::vector<uint8_t> serializeGdr2(const Replay& replay);
void saveGdr2(const Replay& replay, const std::string& path);

// GDR1 JSON export (human-readable & legacy tool compatible)
std::string serializeGdr1Json(const Replay& replay);
void saveGdr1Json(const Replay& replay, const std::string& path);

// Tick-by-tick reference trace CSV I/O & comparison
// Header: tick,x,y,yVelocity,onGround,upsideDown,dead,p2X,p2Y,p2YVelocity (trailing columns optional)
std::vector<TraceFrame> loadReferenceTraceCsv(const std::string& path);
void saveTraceCsv(const std::vector<TickSnapshot>& trace, const std::string& path);

ValidationReport compareWithReferenceTrace(
    const std::vector<TickSnapshot>& simTrace,
    const std::vector<TraceFrame>& refTrace,
    float tolerance = 0.01f,
    int refTickOffset = 0
);

// Searches tick offsets in [minOffset, maxOffset] and returns the offset minimizing max positional error
int findBestTickOffset(
    const Level& level,
    const Replay& replay,
    const std::vector<TraceFrame>& refTrace,
    int minOffset = -4,
    int maxOffset = 4,
    float tolerance = 0.01f
);

} // namespace gd

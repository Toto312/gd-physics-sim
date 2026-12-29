#pragma once

#include "gd/player.hpp"
#include "gd/types.hpp"

#include <unordered_map>
#include <vector>

namespace gd {

struct Level {
    std::vector<GameObject> objects;
    float maxGameplayY = 2000.0f;
    Speed startSpeed = Speed::Normal;
    GameMode startMode = GameMode::Cube;
    bool isPlatformer = false;
    bool startMini = false;
    bool startUpsideDown = false;
    bool startDual = false;
    bool twoPlayerMode = false;
    bool unlinkDualGravity = false;
    bool fixRadiusCollision = true; // 2.2 LevelSettingsObject::m_fixRadiusCollision (0x140318cd0)
};

struct TickSnapshot {
    int tick = 0;
    double time = 0.0;
    float x = 0.0f;
    float y = 0.0f;
    double xVelocity = 0.0;
    double yVelocity = 0.0;
    bool onGround = false;
    bool onSlope = false;
    bool upsideDown = false;
    bool dead = false;
    bool dualMode = false;
    float p2X = 0.0f;
    float p2Y = 0.0f;
    double p2YVelocity = 0.0;
    bool p2UpsideDown = false;
};

struct ActiveMoveAction {
    int targetGroupId = 0;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float duration = 0.0f;
    EasingType easing = EasingType::None;
    float easingRate = 2.0f;
    bool lockToPlayerX = false;
    bool lockToPlayerY = false;
    float moveModX = 1.0f;
    float moveModY = 1.0f;

    double elapsed = 0.0;
    double prevEased = 0.0;
    float prevPlayerX = 0.0f;
    float prevPlayerY = 0.0f;
    bool finished = false;
};

struct ActiveRotateAction {
    int targetGroupId = 0;
    int centerGroupId = 0;
    float totalDegrees = 0.0f;
    float duration = 0.0f;
    EasingType easing = EasingType::None;
    float easingRate = 2.0f;
    bool lockObjectRotation = false;

    double elapsed = 0.0;
    double prevEased = 0.0;
    bool finished = false;
};

struct PendingSpawnAction {
    int targetGroupId = 0;
    double remainingDelay = 0.0;
};

class Simulation {
public:
    explicit Simulation(Level level = {});

    void reset();
    void setInputs(std::vector<InputEvent> events);

    // Quantizes an arbitrary frame dt into exact 240 Hz ticks (GJBaseGameLayer::getModifiedDelta, 0x140340630)
    // and advances the simulation by that many ticks. Returns number of ticks executed.
    int update(float dt);

    // Advances the simulation by exactly one 240 Hz physics tick (stepDt = tw/240, physDt = 0.25 * tw).
    void stepTick();

    // Runs N fixed 240 Hz ticks, optionally recording snapshots.
    void runTicks(int count, std::vector<TickSnapshot>* trace = nullptr);

    const Player& player() const { return player_; }
    Player& player() { return player_; }
    const Player& player1() const { return player_; }
    Player& player1() { return player_; }
    const Player& player2() const { return player2_; }
    Player& player2() { return player2_; }
    bool isDualMode() const { return isDualMode_; }
    bool isDead() const { return playerDied_; }
    const Level& level() const { return level_; }
    const std::vector<GameObject>& objects() const { return objects_; }

    int tickIndex() const { return tickIndex_; }
    double totalTime() const { return totalTime_; }
    float timeWarp() const { return timeWarp_; }
    void setTimeWarp(float tw) { timeWarp_ = tw; }
    bool hasPortalBounds() const { return flyGroundActive_ && !isFreeMode_ && (player_.isBoundedMode() || isDualMode_); }
    float minPortalY() const { return minPortalY_; }
    float maxPortalY() const { return maxPortalY_; }

private:
    double getModifiedDelta(float dt);
    void processInputsForTick(int tick);
    void handleButton(bool down, PlayerButton button, bool isPlayer1);
    bool checkCollisions(Player& p, float physDt);
    void collisionCheckCandidates(Player& p, float physDt);
    void triggerPad(Player& p, const GameObject& pad);
    void playerTouchedRing(Player& p, const GameObject& orb);
    void activateModePortal(Player& p, GameMode newMode, const GameObject* portal);
    void toggleDualMode(const GameObject* portal, bool dual, Player& triggeringPlayer);
    void updateDualGround(const GameObject* portal);
    void activateTrigger(const GameObject& trigger);
    void triggerMoveCommand(const GameObject& trigger);
    void triggerToggleCommand(const GameObject& trigger);
    void triggerSpawnCommand(const GameObject& trigger);
    void triggerRotateCommand(const GameObject& trigger);
    void executeSpawnGroup(int groupId, int depth = 0);
    void processTriggers(double stepDt);
    void applyGroupMove(int groupId, float dx, float dy);
    void applyGroupRotate(int targetGroupId, int centerGroupId, float deltaDeg, bool lockObjectRotation);

    // Spatial hash grid mirroring GJBaseGameLayer::m_nonEffectObjects (100x100u sections)
    static constexpr float kSectionSize = 100.0f;
    static constexpr float kSectionFactor = 1.0f / kSectionSize;
    static int64_t packCell(int sx, int sy) {
        return (static_cast<int64_t>(sx) << 32) | static_cast<uint32_t>(sy);
    }
    void rebuildSpatialGrid();
    void gatherNearbyObjects(const Rect& queryRect, std::vector<size_t>& outIndices);
    bool playerCircleCollision(const Player& p, const GameObject& obj) const;
    bool playerIntersectsHazard(const Player& p, const GameObject& obj) const;

    Level level_;
    std::vector<GameObject> objects_; // Live mutable copy of level_.objects (updated by Move/Rotate/Toggle)
    std::unordered_map<int64_t, std::vector<size_t>> spatialGrid_; // Static objects per 100x100 section
    std::unordered_map<int, std::vector<size_t>> groupObjects_;    // O(|G|) lookup per group ID
    std::vector<size_t> dynamicIndices_;                           // Objects moved or rotated by triggers
    std::vector<size_t> xLineTriggerIndices_;                      // Non-touch, non-spawn triggers
    std::vector<uint32_t> queryStamps_;                            // Zero-alloc dedup per tick
    uint32_t currentQueryStamp_ = 0;
    std::vector<size_t> nearbyScratch_;                            // Reused per-tick candidate buffer
    std::vector<size_t> solidScratch_;                             // Reused per-tick solid candidates
    std::vector<size_t> hazardScratch_;                            // Reused per-tick hazard candidates

    std::vector<ActiveMoveAction> activeMoves_;
    std::vector<ActiveRotateAction> activeRotates_;
    std::vector<PendingSpawnAction> pendingSpawns_;
    std::unordered_set<int> triggeredIds_;
    Player player_;
    Player player2_;
    bool isDualMode_ = false;
    bool playerDied_ = false;
    std::vector<InputEvent> inputs_;
    size_t nextInputIdx_ = 0;

    int tickIndex_ = 0;
    double totalTime_ = 0.0;
    double extraDelta_ = 0.0;
    float timeWarp_ = 1.0f;

    // Portal floor/ceiling bounds (GJBaseGameLayer::animateInDualGroundNew, 0x14031a690)
    bool flyGroundActive_ = false;
    bool isFreeMode_ = false;
    float minPortalY_ = kGroundTopY;
    float maxPortalY_ = kGroundTopY + 300.0f;
    float dualPortalY_ = kGroundTopY + 135.0f; // m_lastActivatedPortal2->y while in Dual Mode
};

} // namespace gd

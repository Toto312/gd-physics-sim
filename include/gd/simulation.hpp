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
    bool isPlatformer = false;       // kA22
    bool startMini = false;          // kA3
    bool startUpsideDown = false;    // kA11
    bool startDual = false;          // kA8
    bool twoPlayerMode = false;      // kA10
    bool unlinkDualGravity = false;
    bool reverseGameplay = false;    // kA20
    bool allowMultiRotation = false; // kA27
    bool enablePlayerSqueeze = false;// kA31
    bool fixGravityBug = false;      // kA32
    bool fixNegativeScale = false;   // kA33
    bool fixRobotJump = false;       // kA34
    bool dynamicLevelHeight = false; // kA37
    bool fixRadiusCollision = true;  // kA39 (default true for synthetic levels; loader sets from kA39 when header present)
    bool allowStaticRotate = false;  // kA41
    bool decreaseBoostSlide = false; // kA45
    bool startFreeMode = false;      // kA49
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
    std::vector<int> sourceGroups;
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
    std::vector<int> sourceGroups;
};

struct ActiveFollowPlayerYAction {
    int targetGroupId = 0;
    float duration = 0.0f;
    float speed = 1.0f;
    int offset = 0;
    float maxSpeed = 0.0f;

    double elapsed = 0.0;
    bool finished = false;
    std::vector<int> sourceGroups;
};

struct ActiveFollowAction {
    int targetGroupId = 0;
    int centerGroupId = 0;
    float duration = 0.0f;
    float xMod = 0.0f;
    float yMod = 0.0f;

    double elapsed = 0.0;
    float prevCenterX = 0.0f;
    float prevCenterY = 0.0f;
    bool hasPrev = false;
    bool finished = false;
    std::vector<int> sourceGroups;
};

struct ActiveTouchAction {
    int targetGroupId = 0;
    bool holdMode = false;
    int toggleMode = 0; // 0=Toggle, 1=ToggleOn, 2=ToggleOff
    bool dualMode = false;
    int playerMode = 0; // 0=Both, 1=P1Only, 2=P2Only
    std::vector<int> sourceGroups;
};

struct ActiveCollisionWatcher {
    int targetGroupId = 0;
    int blockAId = 0;
    int blockBId = 0;
    bool activateGroup = false;
    bool triggerOnExit = false;
    bool targetPlayer1 = false;
    bool targetPlayer2 = false;
    bool wasColliding = false;
    std::vector<int> sourceGroups;
};

struct ActiveScaleAction {
    int targetGroupId = 0;
    int centerGroupId = 0;
    float targetScaleX = 1.0f;
    float targetScaleY = 1.0f;
    float duration = 0.0f;
    EasingType easing = EasingType::None;
    float easingRate = 2.0f;
    bool onlyMove = false;
    bool relativeRotation = false;

    double elapsed = 0.0;
    double prevScaleX = 1.0;
    double prevScaleY = 1.0;
    bool finished = false;
    std::vector<int> sourceGroups;
};

struct PendingSpawnAction {
    int targetGroupId = 0;
    double remainingDelay = 0.0;
    std::vector<int> sourceGroups;
};

// Lightweight zero-copy checkpoint for fast save/restore (used by Click Windows & bots)
struct DynamicObjectState {
    size_t index = 0;
    Vec2 position{};
    Vec2 lastPosition{};
    float width = 30.0f;
    float height = 30.0f;
    float objectRadius = 0.0f;
    float rotationDeg = 0.0f;
    bool useOrientedBox = false;
};

struct SimulationState {
    Player player1;
    Player player2;
    int p1CurrentSlopeIdx = -1;
    int p1DashRingIdx = -1;
    int p1SnappedObjIdx = -1;
    std::vector<int> p1TouchingRingIndices;
    int p2CurrentSlopeIdx = -1;
    int p2DashRingIdx = -1;
    int p2SnappedObjIdx = -1;
    std::vector<int> p2TouchingRingIndices;

    bool isDualMode = false;
    bool playerDied = false;
    size_t nextInputIdx = 0;
    int tickIndex = 0;
    double totalTime = 0.0;
    double extraDelta = 0.0;
    float timeWarp = 1.0f;
    bool flyGroundActive = false;
    bool isFreeMode = false;
    float minPortalY = kGroundTopY;
    float maxPortalY = kGroundTopY + 300.0f;
    float dualPortalY = kGroundTopY + 135.0f;

    std::vector<ActiveMoveAction> activeMoves;
    std::vector<ActiveRotateAction> activeRotates;
    std::vector<ActiveFollowPlayerYAction> activeFollowPlayerY;
    std::vector<ActiveFollowAction> activeFollows;
    std::vector<ActiveTouchAction> activeTouchActions;
    std::vector<ActiveCollisionWatcher> activeCollisionWatchers;
    std::vector<ActiveScaleAction> activeScales;
    std::vector<PendingSpawnAction> pendingSpawns;
    std::unordered_set<int> triggeredIds;
    std::unordered_set<int> toggledOffGroups;
    bool dualTouchTriggerActive = false;

    std::vector<DynamicObjectState> dynamicObjects;
    std::vector<size_t> dirtyLastPosIndices;
    std::vector<size_t> brokenIndices;
    std::vector<size_t> toggledOffIndices;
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

    // Fast checkpoint capture/restore (reuses static spatialGrid_ without copying static objects)
    SimulationState captureState() const;
    void restoreState(const SimulationState& state);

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
    void syncDualGravity(Player& flippedPlayer);
    void flipGravityLinked(Player& p, bool flip);
    void updateDualGround(const GameObject* portal);
    void activateTrigger(const GameObject& trigger);
    void triggerMoveCommand(const GameObject& trigger);
    void triggerToggleCommand(const GameObject& trigger);
    void toggleGroup(int groupId, bool activate);
    void toggleGroupTriggered(int groupId, bool activate);
    void triggerSpawnCommand(const GameObject& trigger);
    void triggerRotateCommand(const GameObject& trigger);
    void triggerFollowCommand(const GameObject& trigger);
    void triggerTouchCommand(const GameObject& trigger);
    void triggerStopCommand(const GameObject& trigger);
    void triggerFollowPlayerYCommand(const GameObject& trigger);
    void triggerCollisionCommand(const GameObject& trigger);
    void triggerInstantCollisionCommand(const GameObject& trigger);
    void triggerGravityCommand(const GameObject& trigger);
    void triggerScaleCommand(const GameObject& trigger);
    void teleportPlayer(Player& p, const GameObject& portal);
    void updateCollisionBlocks();
    bool checkBlockCollisionPair(int blockAId, int blockBId, bool targetP1, bool targetP2) const;
    bool collisionObjectsOverlap(const GameObject& a, const GameObject& b) const;
    void executeSpawnGroup(int groupId, int depth = 0);
    void processTriggers(double stepDt);
    void applyGroupMove(int groupId, float dx, float dy);
    void applyGroupRotate(int targetGroupId, int centerGroupId, float deltaDeg, bool lockObjectRotation);
    void applyGroupScale(int targetGroupId, int centerGroupId, float ratioX, float ratioY, bool onlyMove, bool relativeRotation);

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
    std::unordered_map<int, std::vector<size_t>> collisionBlockIds_; // CollisionBlock indices per block ID
    std::vector<size_t> dynamicIndices_;                           // Non-trigger objects moved, rotated, or scaled by triggers
    std::vector<size_t> movableTriggerIndices_;                    // X-line/spawn triggers moved or rotated by triggers
    std::vector<size_t> xLineTriggerIndices_;                      // Non-touch, non-spawn triggers
    std::vector<size_t> dirtyLastPosIndices_;                      // Objects whose lastPosition needs sync next tick
    std::vector<uint32_t> queryStamps_;                            // Zero-alloc dedup per tick
    uint32_t currentQueryStamp_ = 0;
    std::vector<size_t> nearbyScratch_;                            // Reused per-tick candidate buffer
    std::vector<size_t> solidScratch_;                             // Reused per-tick solid candidates
    std::vector<size_t> hazardScratch_;                            // Reused per-tick hazard candidates

    std::vector<ActiveMoveAction> activeMoves_;
    std::vector<ActiveRotateAction> activeRotates_;
    std::vector<ActiveFollowPlayerYAction> activeFollowPlayerY_;
    std::vector<ActiveFollowAction> activeFollows_;
    std::vector<ActiveTouchAction> activeTouchActions_;
    std::vector<ActiveCollisionWatcher> activeCollisionWatchers_;
    std::vector<ActiveScaleAction> activeScales_;
    std::vector<PendingSpawnAction> pendingSpawns_;
    std::unordered_set<int> triggeredIds_;
    std::unordered_set<int> toggledOffGroups_;
    bool dualTouchTriggerActive_ = false;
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

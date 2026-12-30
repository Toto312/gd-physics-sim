#pragma once

#include "gd/types.hpp"

#include <unordered_set>
#include <vector>

namespace gd {

// Faithfully modeled after Geometry Dash 2.2091 PlayerObject
// (decompiled from GeometryDash.exe via Ghidra + Geode bindings).
struct Player {
    // Position & kinematics
    Vec2 position{0.0f, kGroundTopY + kPlayerBaseSize * 0.5f};
    Vec2 lastPosition{0.0f, kGroundTopY + kPlayerBaseSize * 0.5f};
    Vec2 lastPlayerPos{0.0f, kGroundTopY + kPlayerBaseSize * 0.5f};
    double yVelocity = 0.0;

    // Rotation state (PlayerObject::updateRotation 0x1404ef390, runNormalRotation 0x1404eb4d0,
    // runBallRotation 0x1404eb600, updateShipRotation 0x1404eefa0 — affects Player OBB2D!)
    float rotationDeg = 0.0f;
    float rotationSpeed = 0.0f;
    float rotateSpeed = 1.0f;
    bool isRotating = false;
    bool isBallRotating = false;
    bool ballSpinning = false;

    // Platformer horizontal kinematics (PlayerObject::updateMove, 0x1404e8310)
    bool isPlatformer = false;
    double platformerXVelocity = 0.0;
    bool holdingLeft = false;
    bool holdingRight = false;
    bool leftPressedFirst = false;
    bool isMoving = false;
    bool isOnIce = false;
    bool isSliding = false;
    bool affectedByForces = false;
    bool hasPlatformMomentum = false;
    bool forcedSlopeSlide = false;
    bool forcedSlideLeft = false;
    bool forcedSlideRight = false;
    bool lastSlideLeft = false;
    float decelerationRamp = 0.0f;
    double slopeSpeedBonus = 0.0;
    int slopeJumpCount = 0;
    double slopeJumpResetTime = 0.0;
    double lastLandTime = 0.0;

    // Speed & gravity parameters (populated by updateTimeMod)
    float playerSpeed = 0.9f;
    double speedMultiplier = 5.7700018882751465;
    double yStart = 11.180031776428223;
    double gravity = 0.9581990242004395;
    float gravityMod = 1.0f;

    // Mode, scale, orientation
    GameMode mode = GameMode::Cube;
    float baseSize = kPlayerBaseSize; // m_unkAngle1: 30.0 normal, 27.0 spider, 20.0 wave
    float hitboxSize = kPlayerBaseSize; // m_width / m_height: 30.0 normal, 27.0 spider, 10.0 wave
    float vehicleSize = 1.0f;         // 1.0f normal, 0.6f mini
    bool isUpsideDown = false;
    bool isGoingLeft = false;
    bool isDead = false;
    bool isLocked = false;

    // Jump, orb, dash, and ground flags
    bool jumpBuffered = false;       // m_jumpBuffered
    bool wasJumpBuffered = false;    // m_wasJumpBuffered
    bool stateJumpBuffered = false;  // m_stateJumpBuffered
    bool stateRingJump = false;      // m_stateRingJump
    bool statePreJump = false;       // m_statePreJump
    bool touchedRing = false;        // m_touchedRing
    bool touchedCustomRing = false;  // m_touchedCustomRing (CustomRing / ToggleOrb 1594)
    bool touchedTeleportOrb = false; // m_touchedGravityPortal (TeleportOrb 3027)
    bool ringJumpedSincePress = false;
    bool touchedPad = false;         // m_touchedPad
    bool isOnGround = true;          // m_isOnGround
    bool touchingGround = true;      // m_touchingGround
    bool wasTouchingGround = true;   // m_wasTouchingGround
    bool isRising = false;           // m_isRising
    bool isAccelerating = false;     // m_isAccelerating
    bool hasStartedFalling = false;  // m_hasStartedFalling
    bool fixGravityBug = false;      // m_fixGravityBug (kA32)
    bool fixRobotJump = false;       // m_fixRobotJump (kA34)
    bool decreaseBoostSlide = false; // m_decreaseBoostSlide (kA45)
    bool enablePlayerSqueeze = false;// m_enablePlayerSqueeze (kA31)
    bool isInDual = false;           // m_unkA99 (affects playerIsFallingBugged, 0x1404f86d0)
    double accelerationOrSpeed = 0.0; // Robot jump hold timer

    // Dash orb state (startDashing 0x1404f3b20, stopDashing 0x1404f4850)
    bool isDashing = false;
    const GameObject* dashRing = nullptr;
    double dashStartTime = 0.0;
    double dashAngle = 0.0;
    double dashX = 0.0;
    double dashY = 0.0;

    // Spider teleport, dual-gravity sync, custom orb & teleport orb request state
    bool pendingSpiderTeleport = false;
    bool pendingDualGravitySync = false; // Set on GravityRing/GreenRing/GravityDashRing -> GJBaseGameLayer::flipGravity
    double lastSpiderFlipTime = 0.0;
    std::vector<const GameObject*> pendingCustomRings;
    std::vector<const GameObject*> pendingTeleportOrbs;

    // Orb touch state (reset/refreshed per tick)
    std::vector<const GameObject*> touchingRings;
    std::unordered_set<int> touchedRingsThisTick;
    std::unordered_set<int> usedRings; // Cleared on pushButton(Jump)
    std::unordered_set<int> activatedObjects;

    // Slope state (collidedWithSlopeInternal 0x1404edb90 & postCollision 0x1404eb830)
    bool isOnSlope = false;
    bool wasOnSlope = false;
    bool isCurrentSlopeTop = false;
    bool slopeIsDownhill = false;
    bool slopeResnapped = false;
    bool lastSlopeSnapAtFarEdge = false;
    bool lastSlopeSnapAtNearEdge = false;
    int collidingWithSlopeId = -1;
    const GameObject* currentSlope = nullptr;
    float slopeAngle = 0.0f;
    float slopeAngleRadians = 0.0f;
    double slopeRotation = 0.0;
    double slopeCenterOffset = 0.0;
    double lastSlopeSnapY = 0.0;
    float slopeVelocity = 0.0f;
    double currentSlopeYVelocity = 0.0;
    double slopeStartTime = 0.0;
    double slopeEndTime = 0.0;
    double yVelocityBeforeSlope = 0.0;

    // Cube staircase X-snap state (PlayerObject::checkSnapJumpToObject, 0x1404f1eb0)
    const GameObject* objectSnappedTo = nullptr;
    double snapDistance = 0.0;

    // Per-tick collision tracking & state timers
    int lastCollisionBottom = -1;
    int lastCollisionTop = -1;
    int prevCollisionBottom = -1;
    int prevCollisionTop = -1;
    int stateScale = 0;
    int stateHitHead = 0;
    int stateFlipGravity = 0;
    int stateDartSlide = 0;
    int stateNoAutoJump = 0;
    double totalTime = 0.0;
    double lastFlipTime = 0.0;
    double gameModeChangedTime = 0.0;

    Player();

    // Dual Mode attribute copy (PlayerObject::copyAttributes, called in toggleDualMode 0x14031de10)
    void copyAttributesFrom(const Player& other);
    void releaseAllButtons();

    // Mode helpers
    bool isShip() const { return mode == GameMode::Ship; }
    bool isBall() const { return mode == GameMode::Ball; }
    bool isUfo() const { return mode == GameMode::Ufo; }
    bool isWave() const { return mode == GameMode::Wave; }
    bool isRobot() const { return mode == GameMode::Robot; }
    bool isSpider() const { return mode == GameMode::Spider; }
    bool isSwing() const { return mode == GameMode::Swing; }
    bool isFlyingMode() const { return isShip() || isUfo() || isWave() || isSwing(); }
    bool isBoundedMode() const { return isShip() || isBall() || isUfo() || isWave() || isSpider() || isSwing(); }

    // Speed, gravity, scale, mode transitions
    void updateTimeMod(float speed);
    void setSpeed(Speed speed) { updateTimeMod(speedToFloat(speed)); }
    void flipGravity(bool flip);
    void togglePlayerScale(bool mini);
    void setGameMode(GameMode newMode);

    // Exact corridor height for bounded modes (GJBaseGameLayer::getGroundHeightForMode, 0x140318c30)
    static float groundHeightForMode(GameMode m) {
        switch (m) {
            case GameMode::Ship:
            case GameMode::Ufo:
            case GameMode::Wave:
            case GameMode::Swing:
                return 300.0f;
            case GameMode::Ball:
                return 240.0f;
            case GameMode::Spider:
                return 270.0f;
            default:
                return 270.0f;
        }
    }

    // Exact GD velocity setter (0x1404e6f50) & falling check (0x1404f86d0)
    void setYVelocity(double velocity);
    bool isFallingBugged() const;

    // Input handling (0x1404f6200, 0x1404f64c0, 0x1404f60e0)
    void pushButton(PlayerButton button);
    void releaseButton(PlayerButton button);
    void switchedDirTo(PlayerButton button);

    // Physics update (0x1404e6fc0, 0x1404e9b80, 0x1404e8310)
    void update(float physDt);
    void updateJump(float scaledDt);
    void updateMove(float scaledDt);

    // Rotation update (0x1404ef390, 0x1404ef5b0, 0x1404eefa0, 0x1404eb4d0, 0x1404eb600, 0x1404eb730)
    void stopRotation();
    void runNormalRotation(bool notNormalMode = false, float speed = 1.0f);
    void runBallRotation(float speed = 1.0f);
    void runBallRotation2();
    float convertToClosestRotation(float targetDeg) const;
    void updateRotation(float physDt);
    void updateRotationTo(float physDt, float targetDeg);
    void updateShipRotation(float physDt);

    // Pads, orbs, dash, teleport & spider (0x1404fdae0, 0x1404fdc90, 0x1404f6f50, 0x1404f3b20, 0x1404f4850, 0x1404fe0a0, 0x1404f25f0)
    void propellPlayer(float bumpMod);
    void bumpPlayer(float bumpMod, ObjectType padType, const GameObject* obj = nullptr);
    void boostPlayer(float velocity);
    void redirectPlayerForce(float rotationDeg, float modifier, float minimum, float maximum);
    void ringJump(const GameObject& orb);
    void startDashing(const GameObject& orb);
    void stopDashing();
    void spiderTeleport(const std::vector<GameObject>& objects, float minBoundY, float maxBoundY, bool dynamic = false);
    void resetTouchedRings();

    // Ground, solid & slope collisions (0x1404fa250, 0x1404efd50, 0x1404f1eb0, 0x1404ed660, 0x1404edb90, 0x1404eb830)
    void hitGround(const GameObject* obj, bool notFlipped);
    void checkSnapJumpToObject(const GameObject* obj);
    bool collidedWithSolid(float physDt, GameObject& obj, const Rect* overrideRect = nullptr);
    bool preSlopeCollision(float physDt, GameObject& slope);
    void collidedWithSlope(float physDt, GameObject& slope, bool forced = false);
    void postCollision(float physDt);

    // Hitboxes (0x140294840, 0x14007b480)
    Rect outerRect() const;
    Rect innerRect() const;
    OBB2D orientedBox() const;
};

} // namespace gd

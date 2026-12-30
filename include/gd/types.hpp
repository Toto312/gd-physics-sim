#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace gd {

// Exact 2.2091 constants from GeometryDash.exe
inline constexpr double kTickDt = 1.0 / 240.0; // 0.004166666666666667 (0x140340630)
inline constexpr float kGroundTopY = 90.0f;
inline constexpr float kPlayerBaseSize = 30.0f;
inline constexpr float kInnerHitboxScale = 0.3f; // 0x140834ea0 = 0x3e99999a

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Rect {
    float x = 0.0f; // min X
    float y = 0.0f; // min Y
    float width = 0.0f;
    float height = 0.0f;

    constexpr float minX() const { return x; }
    constexpr float maxX() const { return x + width; }
    constexpr float minY() const { return y; }
    constexpr float maxY() const { return y + height; }

    // Matches cocos2d::CCRect::intersectsRect
    constexpr bool intersects(const Rect& other) const {
        return !(maxX() < other.minX() ||
                 other.maxX() < minX() ||
                 maxY() < other.minY() ||
                 other.maxY() < minY());
    }
};

enum class Speed : uint8_t {
    Slow,     // 0.5x (0.7f)
    Normal,   // 1x   (0.9f)
    Fast,     // 2x   (1.1f)
    VeryFast, // 3x   (1.3f)
    Hyper,    // 4x   (1.6f)
};

constexpr float speedToFloat(Speed s) {
    switch (s) {
        case Speed::Slow:     return 0.7f;
        case Speed::Normal:   return 0.9f;
        case Speed::Fast:     return 1.1f;
        case Speed::VeryFast: return 1.3f;
        case Speed::Hyper:    return 1.6f;
    }
    return 0.9f;
}

enum class GameMode : uint8_t {
    Cube,
    Ship,
    Ball,
    Ufo,
    Wave,
    Robot,
    Spider,
    Swing,
};

enum class SlopeDirection : int {
    FloorUphill = 0,     // '/' rising left-to-right, solid on bottom-right (isTop=false, uphill=true)
    CeilingDownhill = 1, // '\' falling left-to-right, solid on top-right   (isTop=true,  uphill=false)
    FloorDownhill = 2,   // '\' falling left-to-right, solid on bottom-left (isTop=false, uphill=false)
    CeilingUphill = 3,   // '/' rising left-to-right, solid on top-left     (isTop=true,  uphill=true)
};

enum class ObjectType : uint8_t {
    // Solids, breakables, hazards, slopes
    Solid,
    Breakable,
    Hazard,
    Slope,

    // Jump / Gravity / Spider Pads
    YellowJumpPad,
    PinkJumpPad,
    RedJumpPad,
    GravityPad,
    SpiderPad,

    // Jump / Gravity / Drop / Dash / Spider / Teleport Orbs (Rings)
    YellowJumpRing,
    PinkJumpRing,
    RedJumpRing,
    GravityRing,
    GreenRing,
    DropRing,
    DashRing,
    GravityDashRing,
    SpiderOrb,
    CustomRing,  // 1594: Toggle / Trigger Orb
    TeleportOrb, // 3027: 2.2 Teleport Orb

    // Gravity / Size / Speed / Dual / Teleport Portals
    NormalGravityPortal,
    InverseGravityPortal,
    GravityTogglePortal,
    RegularSizePortal,
    MiniSizePortal,
    SpeedPortal,
    DualPortal,
    SoloPortal,
    TeleportPortal, // 747 (classic blue) & 2902 (2.2 teleport portal)
    TeleportExit,   // 749 (classic orange exit marker)

    // Gamemode Portals
    CubePortal,
    ShipPortal,
    BallPortal,
    UfoPortal,
    WavePortal,
    RobotPortal,
    SpiderPortal,
    SwingPortal,

    // Special gameplay modifier blocks (0x14031ce00)
    DBlock,         // 1755 (0x6db): Wave can slide on solid blocks
    JBlock,         // 1813 (0x715): Prevents buffered auto-jump after orb
    SBlock,         // 1829 (0x725): Stops active Dash orb
    HBlock,         // 1859 (0x743): Cube survives hitting head on ceiling
    CollisionBlock, // 1816 (0x718): Invisible collision detector block (Block ID)

    // Triggers
    MoveTrigger,             // 901: Moves all objects in targetGroupId
    ToggleTrigger,           // 1049: Enables/disables all objects in targetGroupId
    SpawnTrigger,            // 1268: Triggers spawn-triggered triggers in targetGroupId after delay
    RotateTrigger,           // 1346: Rotates objects in targetGroupId around centerGroupId
    FollowTrigger,           // 1347: Target group mirrors center group delta * (xMod, yMod)
    TouchTrigger,            // 1595: Toggles/spawns target group on player jump/hold input
    StopTrigger,             // 1616: Stops active triggers belonging to targetGroupId
    FollowPlayerYTrigger,    // 1814: Moves objects in targetGroupId toward player Y
    CollisionTrigger,        // 1815: Fires on CollisionBlock A/B (or player) enter/exit
    ReverseTrigger,          // 1917: Reverses player horizontal travel direction
    TimeWarpTrigger,         // 1935: Changes simulation timeWarp factor
    GravityTrigger,          // 2066: Modifies player gravity multiplier (gravityMod)
    ScaleTrigger,            // 2067: Scales objects (and/or offsets around center group)
    InstantCollisionTrigger, // 3609: One-shot collision test branching True/False groups
};

// Exact Cocos2d-x / Geometry Dash EasingType enum (0..18)
enum class EasingType : int {
    None = 0,
    EaseInOut = 1,
    EaseIn = 2,
    EaseOut = 3,
    ElasticInOut = 4,
    ElasticIn = 5,
    ElasticOut = 6,
    BounceInOut = 7,
    BounceIn = 8,
    BounceOut = 9,
    ExponentialInOut = 10,
    ExponentialIn = 11,
    ExponentialOut = 12,
    SineInOut = 13,
    SineIn = 14,
    SineOut = 15,
    BackInOut = 16,
    BackIn = 17,
    BackOut = 18,
};

struct MoveTriggerData {
    int targetGroupId = 0;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float duration = 0.5f;
    EasingType easing = EasingType::None;
    float easingRate = 2.0f;
    bool lockToPlayerX = false;
    bool lockToPlayerY = false;
    float moveModX = 1.0f;
    float moveModY = 1.0f;
    bool useTarget = false;
    int centerGroupId = 0;
    int targetMode = 0; // 0 = Both, 1 = XOnly, 2 = YOnly
};

struct ToggleTriggerData {
    int targetGroupId = 0;
    bool activateGroup = false; // key 56: false = disable group, true = enable group
};

struct SpawnTriggerData {
    int targetGroupId = 0;
    float delay = 0.0f; // key 63: delay in seconds before firing spawned group
};

struct RotateTriggerData {
    int targetGroupId = 0;        // key 51
    int centerGroupId = 0;        // key 71 (0 = rotate each object in place around its own center)
    float degrees = 0.0f;         // key 68 (GD clockwise degrees)
    int times360 = 0;             // key 69 (extra full 360-deg turns)
    float duration = 0.5f;        // key 10
    EasingType easing = EasingType::None; // key 30
    float easingRate = 2.0f;      // key 85
    bool lockObjectRotation = false; // key 70: orbit position without rotating object itself
};

struct TimeWarpTriggerData {
    float timeMod = 1.0f; // key 120: 0.1..2.0
};

struct StopTriggerData {
    int targetGroupId = 0; // key 51: stops active triggers whose own groups contain this ID
};

struct FollowPlayerYTriggerData {
    int targetGroupId = 0; // key 51
    float duration = 0.5f; // key 10
    float speed = 1.0f;    // key 90 (m_followYSpeed)
    float delay = 0.0f;    // key 91 (m_followYDelay)
    int offset = 0;        // key 92 (m_followYOffset)
    float maxSpeed = 0.0f; // key 105 (m_followYMaxSpeed, 0 = unlimited)
};

// Exact TeleportPortalObject data (0x1406543f0, IDs 747, 2902, 3027)
struct TeleportData {
    int targetGroupId = 0;           // key 51
    float yOffset = 0.0f;            // key 54 (classic 747 vertical offset)
    bool teleportEase = false;       // key 55
    bool staticForceEnabled = false; // key 345
    float staticForce = 0.0f;        // key 346
    bool staticForceAdditive = false;// key 443
    bool redirectForceEnabled = false; // key 347
    float redirectForceMin = 0.0f;   // key 348
    float redirectForceMax = 0.0f;   // key 349
    float redirectForceMod = 1.0f;   // key 350
    bool saveOffset = false;         // key 351
    bool ignoreX = false;            // key 352
    bool ignoreY = false;            // key 353
    int gravityMode = 0;             // key 354: 0=keep, 1=normal, 2=upsideDown, 3=toggle
    bool redirectDash = false;       // key 591
};

// Exact Follow Trigger data (ID 1347, 0x14064a610)
struct FollowTriggerData {
    int targetGroupId = 0; // key 51
    int centerGroupId = 0; // key 71 (leader group)
    float duration = 0.5f; // key 10
    float xMod = 1.0f;     // key 72
    float yMod = 1.0f;     // key 73
};

// Exact Touch Trigger data (ID 1595, 0x14064a610)
struct TouchTriggerData {
    int targetGroupId = 0; // key 51
    bool holdMode = false; // key 81
    int toggleMode = 0;    // key 82: 0=Toggle, 1=ToggleOn, 2=ToggleOff
    bool dualMode = false; // key 89
    int playerMode = 0;    // key 198: 0=Both, 1=P1Only, 2=P2Only
};

// Exact Collision Block (1816), Collision Trigger (1815), Instant Collision (3609) data
struct CollisionData {
    int targetGroupId = 0;     // key 51 (True group for 3609)
    int falseGroupId = 0;      // key 71 (False group for 3609)
    int blockAId = 0;          // key 80 (m_itemID: Block ID on 1816, Block A on 1815/3609)
    int blockBId = 0;          // key 95 (m_itemID2: Block B on 1815/3609)
    bool isDynamicBlock = false; // key 94 (on CollisionBlock 1816)
    bool triggerOnExit = false;  // key 93 (on CollisionTrigger 1815)
    bool activateGroup = false;  // key 56
    bool targetPlayer1 = false;  // key 138 (Player 1 as Block A)
    bool targetPlayer2 = false;  // key 200 (Player 2 as Block A)
};

// Exact Gravity Trigger data (ID 2066, 0x14064a610)
struct GravityTriggerData {
    float gravityValue = 1.0f;  // key 148 (clamped [0.1, 2.0] or [-2.0, -0.1])
    bool targetPlayer1 = false; // key 138
    bool targetPlayer2 = false; // key 200
};

// Exact Scale Trigger data (ID 2067, TransformTriggerGameObject 0x14065d150)
struct ScaleTriggerData {
    int targetGroupId = 0;       // key 51
    int centerGroupId = 0;       // key 71
    float duration = 0.5f;       // key 10
    EasingType easing = EasingType::None; // key 30
    float easingRate = 2.0f;     // key 85
    float scaleX = 1.0f;         // key 150
    float scaleY = 1.0f;         // key 151
    bool divideX = false;        // key 153
    bool divideY = false;        // key 154
    bool onlyMove = false;       // key 133
    bool relativeRotation = false; // key 452
    bool relativeScale = false;  // key 577
};

constexpr bool isTriggerType(ObjectType t) {
    switch (t) {
        case ObjectType::MoveTrigger:
        case ObjectType::ToggleTrigger:
        case ObjectType::SpawnTrigger:
        case ObjectType::RotateTrigger:
        case ObjectType::FollowTrigger:
        case ObjectType::TouchTrigger:
        case ObjectType::StopTrigger:
        case ObjectType::FollowPlayerYTrigger:
        case ObjectType::CollisionTrigger:
        case ObjectType::ReverseTrigger:
        case ObjectType::TimeWarpTrigger:
        case ObjectType::GravityTrigger:
        case ObjectType::ScaleTrigger:
        case ObjectType::InstantCollisionTrigger:
            return true;
        default:
            return false;
    }
}

constexpr bool isOrbType(ObjectType t) {
    switch (t) {
        case ObjectType::YellowJumpRing:
        case ObjectType::PinkJumpRing:
        case ObjectType::RedJumpRing:
        case ObjectType::GravityRing:
        case ObjectType::GreenRing:
        case ObjectType::DropRing:
        case ObjectType::DashRing:
        case ObjectType::GravityDashRing:
        case ObjectType::SpiderOrb:
        case ObjectType::CustomRing:
        case ObjectType::TeleportOrb:
            return true;
        default:
            return false;
    }
}

struct OBB2D {
    Vec2 center{};
    Vec2 corners[4]{};
    Vec2 edges[2]{};
    double projections[2]{0.0, 0.0};

    // Exact implementation of OBB2D::calculateWithCenter (0x14007b480)
    static OBB2D fromCenter(Vec2 c, float w, float h, float angleRad) {
        OBB2D box;
        box.center = c;
        float ca = std::cos(angleRad);
        float sa = std::sin(angleRad);
        Vec2 axisX{ca * (w * 0.5f), sa * (w * 0.5f)};
        Vec2 axisY{-sa * (h * 0.5f), ca * (h * 0.5f)};

        box.corners[0] = {c.x - axisX.x - axisY.x, c.y - axisX.y - axisY.y};
        box.corners[1] = {c.x + axisX.x - axisY.x, c.y + axisX.y - axisY.y};
        box.corners[2] = {c.x + axisX.x + axisY.x, c.y + axisX.y + axisY.y};
        box.corners[3] = {c.x - axisX.x + axisY.x, c.y - axisX.y + axisY.y};

        Vec2 e0{box.corners[1].x - box.corners[0].x, box.corners[1].y - box.corners[0].y};
        Vec2 e1{box.corners[3].x - box.corners[0].x, box.corners[3].y - box.corners[0].y};
        float len0Sq = e0.x * e0.x + e0.y * e0.y;
        float len1Sq = e1.x * e1.x + e1.y * e1.y;
        if (len0Sq > 1e-8f) {
            box.edges[0] = {e0.x / len0Sq, e0.y / len0Sq};
        }
        if (len1Sq > 1e-8f) {
            box.edges[1] = {e1.x / len1Sq, e1.y / len1Sq};
        }
        box.projections[0] = static_cast<double>(box.edges[0].x * box.corners[0].x + box.edges[0].y * box.corners[0].y);
        box.projections[1] = static_cast<double>(box.edges[1].x * box.corners[0].x + box.edges[1].y * box.corners[0].y);
        return box;
    }

    // Exact implementation of OBB2D::overlaps1Way (0x14007bb70)
    bool overlaps1Way(const OBB2D& other) const {
        for (int a = 0; a < 2; ++a) {
            float ex = edges[a].x;
            float ey = edges[a].y;
            double tMin = static_cast<double>(ex * other.corners[0].x + ey * other.corners[0].y);
            double tMax = tMin;
            for (int i = 1; i < 4; ++i) {
                double t = static_cast<double>(ex * other.corners[i].x + ey * other.corners[i].y);
                if (t < tMin) tMin = t;
                if (t > tMax) tMax = t;
            }
            if (projections[a] + 1.0 < tMin || tMax < projections[a]) {
                return false;
            }
        }
        return true;
    }

    bool overlaps(const OBB2D& other) const {
        return overlaps1Way(other) && other.overlaps1Way(*this);
    }

    Rect boundingAABB() const {
        float minX = corners[0].x, maxX = corners[0].x;
        float minY = corners[0].y, maxY = corners[0].y;
        for (int i = 1; i < 4; ++i) {
            if (corners[i].x < minX) minX = corners[i].x;
            if (corners[i].x > maxX) maxX = corners[i].x;
            if (corners[i].y < minY) minY = corners[i].y;
            if (corners[i].y > maxY) maxY = corners[i].y;
        }
        return Rect{minX, minY, maxX - minX, maxY - minY};
    }
};

struct GameObject {
    int id = 0;
    int gdObjectId = 0; // Original Geometry Dash object ID (key "1"), 0 if synthetic
    ObjectType type = ObjectType::Solid;
    Vec2 position{};     // center position in world space (ground top = y 90)
    Vec2 lastPosition{}; // previous tick position (for moving platform collision)
    float width = 30.0f;
    float height = 30.0f;
    float rotationDeg = 0.0f;
    bool flipX = false;
    bool flipY = false;
    std::vector<int> groups = {}; // Group IDs (GD key "57")

    bool isPassable = false;
    bool isIceBlock = false;
    bool isBroken = false;      // Set true when a Breakable block is shattered
    bool isToggledOff = false;  // Set true/false by ToggleTrigger (ID 1049)
    bool multiActivate = false;
    bool claimTouch = false;    // RingObject::m_claimTouch
    bool touchTriggered = false; // GD key 11 (for triggers)
    bool spawnTriggered = false; // GD key 62 (only fires via SpawnTrigger)

    constexpr bool isDisabled() const { return isBroken || isToggledOff; }

    // Circular hazard & rotated OBB hitbox properties (0x140318cd0, 0x14007b480)
    float objectRadius = 0.0f; // > 0 for sawblades / circular hazards (uses playerCircleCollision)
    bool useOrientedBox = false; // true for non-90-deg rotated objects (uses OBB2D SAT)

    // Slope properties
    SlopeDirection slopeDir = SlopeDirection::FloorUphill;
    bool slopeIsHazard = false;

    // Portal / Pad / Dash Orb properties
    Speed portalSpeed = Speed::Normal;
    bool facingDown = false; // For GravityPad / SpiderPad / SpiderOrb
    bool freeModePortal = false; // 2.2 Free Mode flag on gamemode portals (key 111)
    float dashEndBoost = 0.0f;
    float dashMaxDuration = 0.0f;
    bool dashStopSlide = false;

    // Trigger & Teleport data
    MoveTriggerData moveTrigger{};
    ToggleTriggerData toggleTrigger{};
    SpawnTriggerData spawnTrigger{};
    RotateTriggerData rotateTrigger{};
    StopTriggerData stopTrigger{};
    FollowPlayerYTriggerData followPlayerYTrigger{};
    TimeWarpTriggerData timeWarpTrigger{};
    TeleportData teleport{};
    FollowTriggerData followTrigger{};
    TouchTriggerData touchTrigger{};
    CollisionData collision{};
    GravityTriggerData gravityTrigger{};
    ScaleTriggerData scaleTrigger{};

    constexpr bool slopeUphill() const {
        return slopeDir == SlopeDirection::FloorUphill || slopeDir == SlopeDirection::CeilingUphill;
    }

    constexpr bool slopeIsTop() const {
        return slopeDir == SlopeDirection::CeilingDownhill || slopeDir == SlopeDirection::CeilingUphill;
    }

    constexpr Rect rect(float scaleW = 1.0f, float scaleH = 1.0f) const {
        float w = width * scaleW;
        float h = height * scaleH;
        return Rect{
            position.x - w * 0.5f,
            position.y - h * 0.5f,
            w,
            h,
        };
    }

    // Oriented bounding box in world space (GD clockwise degrees -> CCW radians = -rotationDeg * pi/180)
    OBB2D orientedBox() const {
        constexpr float kDegToRad = 0.017453292519943295f;
        return OBB2D::fromCenter(position, width, height, -rotationDeg * kDegToRad);
    }

    // Enclosing axis-aligned broadphase box (handles circles, rotated OBBs, and 2x slopes)
    Rect broadphaseRect() const {
        if (objectRadius > 0.0f) {
            return Rect{
                position.x - objectRadius,
                position.y - objectRadius,
                objectRadius * 2.0f,
                objectRadius * 2.0f,
            };
        }
        if (type == ObjectType::Slope) {
            return rect(2.0f, 2.0f);
        }
        if (useOrientedBox) {
            return orientedBox().boundingAABB();
        }
        return rect();
    }

    // Exact implementation of GameObject::slopeYPos (0x14029e2b0)
    double slopeYPos(float x) const {
        Rect r = rect();
        float minX = r.minX();
        float maxX = r.maxX();
        float minY = r.minY();
        float maxY = r.maxY();
        bool uphill = slopeUphill();
        double ratio = static_cast<double>(r.height / r.width);

        double y = 0.0;
        if (static_cast<double>(minX) < static_cast<double>(x)) {
            double dy = (static_cast<double>(x) - static_cast<double>(maxX)) * ratio;
            y = uphill ? (dy + static_cast<double>(maxY)) : (static_cast<double>(minY) - dy);
        } else {
            double dy = (static_cast<double>(minX) - static_cast<double>(x)) * ratio;
            y = uphill ? (static_cast<double>(minY) - dy) : (dy + static_cast<double>(maxY));
        }

        if (slopeIsHazard) {
            y += slopeIsTop() ? -4.0 : 4.0;
        }
        return y;
    }
};

enum class PlayerButton : int {
    Jump = 1,
    Left = 2,
    Right = 3,
};

struct InputEvent {
    int tick = 0;         // 0-based physics tick index (240 Hz)
    bool isPush = true;   // true = press, false = release
    PlayerButton button = PlayerButton::Jump;
    bool isPlayer2 = false; // Used when Level::twoPlayerMode is true
};

} // namespace gd

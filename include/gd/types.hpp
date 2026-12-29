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
    // Solids, hazards, slopes
    Solid,
    Hazard,
    Slope,

    // Jump / Gravity / Spider Pads
    YellowJumpPad,
    PinkJumpPad,
    RedJumpPad,
    GravityPad,
    SpiderPad,

    // Jump / Gravity / Drop / Dash / Spider Orbs (Rings)
    YellowJumpRing,
    PinkJumpRing,
    RedJumpRing,
    GravityRing,
    GreenRing,
    DropRing,
    DashRing,
    GravityDashRing,
    SpiderOrb,

    // Gravity / Size / Speed / Dual Portals
    NormalGravityPortal,
    InverseGravityPortal,
    GravityTogglePortal,
    RegularSizePortal,
    MiniSizePortal,
    SpeedPortal,
    DualPortal,
    SoloPortal,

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
    DBlock, // 1755 (0x6db): Wave can slide on solid blocks
    JBlock, // 1813 (0x715): Prevents buffered auto-jump after orb
    SBlock, // 1829 (0x725): Stops active Dash orb
    HBlock, // 1859 (0x743): Cube survives hitting head on ceiling

    // Triggers
    MoveTrigger, // 901: Moves all objects in targetGroupId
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
    bool touchTriggered = false;
    bool useTarget = false;
    int centerGroupId = 0;
    int targetMode = 0; // 0 = Both, 1 = XOnly, 2 = YOnly
};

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
            return true;
        default:
            return false;
    }
}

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
    bool multiActivate = false;
    bool claimTouch = false; // RingObject::m_claimTouch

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

    // Trigger data (for MoveTrigger)
    MoveTriggerData moveTrigger{};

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

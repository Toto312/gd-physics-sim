#include "gd/player.hpp"

#include <algorithm>
#include <cmath>

namespace gd {

namespace {
constexpr float kRadToDeg = 57.29578f;
constexpr float kDegToRad = 0.017453292f;

// Exact implementation of FUN_140084c80 (shortest-arc 2D angle slerp in radians)
float slerpAngleRad(float fromRad, float toRad, float t) {
    float c1 = std::cos(fromRad * 0.5f);
    float s1 = std::sin(fromRad * 0.5f);
    float c2 = std::cos(toRad * 0.5f);
    float s2 = std::sin(toRad * 0.5f);
    float dot = s2 * s1 + c2 * c1;
    if (dot < 0.0f) {
        dot = -dot;
        s2 = -s2;
        c2 = -c2;
    }
    float w1 = 1.0f - t;
    float w2 = t;
    if (1.0f - dot > 0.0001f) {
        float theta = std::acos(std::min(1.0f, dot));
        float sinTheta = std::sin(theta);
        w1 = std::sin(theta * w1) / sinTheta;
        w2 = std::sin(theta * t) / sinTheta;
    }
    double ang = std::atan2(static_cast<double>(s1 * w1 + w2 * s2), static_cast<double>(c1 * w1 + w2 * c2));
    return static_cast<float>(ang + ang);
}
} // namespace

Player::Player() {
    updateTimeMod(0.9f);
    position = {0.0f, kGroundTopY + baseSize * 0.5f * vehicleSize};
    lastPosition = position;
    lastPlayerPos = position;
}

void Player::updateTimeMod(float speed) {
    // Exact speed table from PlayerObject::updateTimeMod (0x1404ff370)
    playerSpeed = speed;
    if (speed == 0.9f) {
        yStart = 11.180031776428223;
        gravity = 0.9581990242004395;
        speedMultiplier = 5.7700018882751465;
    } else if (speed == 0.7f) {
        yStart = 10.620032;
        gravity = 0.940199;
        speedMultiplier = 5.980002;
    } else if (speed == 1.1f) {
        yStart = 11.420032;
        gravity = 0.957199;
        speedMultiplier = 5.870002;
    } else if (speed == 1.3f || speed == 1.6f) {
        yStart = 11.230032;
        gravity = 0.961199;
        speedMultiplier = 6.000002;
    } else {
        speedMultiplier = 5.7700018882751465;
    }
}

void Player::flipGravity(bool flip) {
    // Exact physics behavior of PlayerObject::flipGravity (0x1404f8440)
    if (isUpsideDown == flip) {
        return;
    }
    isUpsideDown = flip;
    lastFlipTime = totalTime;
    if (wasOnSlope || isOnSlope) {
        slopeIsDownhill = !slopeIsDownhill;
    }
    prevCollisionBottom = -1;
    prevCollisionTop = -1;
    lastCollisionBottom = -1;
    lastCollisionTop = -1;
    yVelocity = yVelocity * 0.5;
    isOnGround = false;
    if (isBall()) {
        stopRotation();
        runBallRotation2();
    }
}

void Player::togglePlayerScale(bool mini) {
    // Exact physics behavior of PlayerObject::togglePlayerScale (0x1404fecb0)
    if (vehicleSize == 1.0f && !mini) {
        return;
    }
    if (mini) {
        if (vehicleSize != 1.0f) {
            return;
        }
        vehicleSize = 0.6f;
    } else {
        if (isPlatformer) {
            stateScale = 2;
        }
        vehicleSize = 1.0f;
    }
}

void Player::setGameMode(GameMode newMode) {
    if (mode == newMode) {
        return;
    }

    // 1) Exit old mode (matches toggleFlyMode/toggleBirdMode/toggleDartMode/toggleSwingMode(false),
    //    which halve yVelocity, clear ground flags, and call resetPlayerIcon on disable!)
    bool exitedFlying = isFlyingMode();
    if (exitedFlying) {
        yVelocity *= 0.5;
        touchingGround = false;
        isOnGround = false;
        stopRotation();
        rotationDeg = 0.0f;
    }

    // Restore standard 30x30 dimensions when leaving Wave or Spider
    if (mode == GameMode::Wave || mode == GameMode::Spider) {
        baseSize = kPlayerBaseSize;
        hitboxSize = kPlayerBaseSize;
    }

    mode = newMode;
    gameModeChangedTime = totalTime;

    // 2) Enter new mode
    switch (newMode) {
        case GameMode::Ship:
        case GameMode::Ufo:
        case GameMode::Swing:
            // toggleFlyMode / toggleBirdMode / toggleSwingMode (0x1404f8790/ad0/dd0)
            stopRotation();
            rotationDeg = 0.0f;
            yVelocity *= 0.5;
            touchingGround = false;
            isOnGround = false;
            isRising = false;
            break;
        case GameMode::Wave:
            // toggleDartMode (0x1404f9230): m_unkAngle1=20, m_width=10, m_height=10
            stopRotation();
            rotationDeg = 0.0f;
            baseSize = 20.0f;
            hitboxSize = 10.0f;
            yVelocity *= 0.5;
            touchingGround = false;
            isOnGround = false;
            isRising = false;
            break;
        case GameMode::Spider:
            // toggleSpiderMode (0x1404f9d80): m_unkAngle1=27, m_width=27, m_height=27
            stopRotation();
            rotationDeg = 0.0f;
            baseSize = 27.0f;
            hitboxSize = 27.0f;
            accelerationOrSpeed = 1.5;
            break;
        case GameMode::Robot:
            // toggleRobotMode (0x1404f99d0): prevents mid-air Cube jump from boosting on Robot entry
            stopRotation();
            rotationDeg = 0.0f;
            accelerationOrSpeed = 1.5;
            break;
        case GameMode::Cube:
            if (exitedFlying && !isLocked && !isDashing) {
                stopRotation();
                runNormalRotation(false, 1.0f);
            }
            break;
        case GameMode::Ball:
            if (!isLocked && !isDashing) {
                stopRotation();
                runBallRotation(1.0f);
            }
            break;
    }
}

void Player::setYVelocity(double velocity) {
    // Exact implementation of PlayerObject::setYVelocity (0x1404e6f50)
    double trunc = static_cast<double>(static_cast<int>(velocity));
    if (velocity == trunc) {
        yVelocity = velocity;
        return;
    }
    double frac = std::round((velocity - trunc) * 1000.0);
    yVelocity = frac / 1000.0 + trunc;
}

bool Player::isFallingBugged() const {
    // Exact implementation of PlayerObject::playerIsFallingBugged (0x1404f86d0)
    if (isPlatformer || isSwing() || fixGravityBug) {
        float thresh = static_cast<float>(gravity + gravity);
        if (!isUpsideDown) {
            return yVelocity < static_cast<double>(thresh);
        }
        return static_cast<double>(-thresh) < yVelocity;
    }
    double g = isInDual ? -gravity : gravity;
    if (!isUpsideDown) {
        float gf = static_cast<float>(g);
        return yVelocity < static_cast<double>(gf + gf);
    }
    return (gravity + gravity) < yVelocity;
}

void Player::copyAttributesFrom(const Player& other) {
    // Mirrors PlayerObject::copyAttributes called in GJBaseGameLayer::toggleDualMode (0x14031de10)
    position = other.position;
    lastPosition = other.lastPosition;
    lastPlayerPos = other.lastPlayerPos;
    yVelocity = other.yVelocity;
    rotationDeg = other.rotationDeg;
    rotationSpeed = other.rotationSpeed;
    rotateSpeed = other.rotateSpeed;
    isRotating = other.isRotating;
    isBallRotating = other.isBallRotating;
    ballSpinning = other.ballSpinning;
    isPlatformer = other.isPlatformer;
    platformerXVelocity = other.platformerXVelocity;
    holdingLeft = other.holdingLeft;
    holdingRight = other.holdingRight;
    leftPressedFirst = other.leftPressedFirst;
    playerSpeed = other.playerSpeed;
    speedMultiplier = other.speedMultiplier;
    yStart = other.yStart;
    gravity = other.gravity;
    gravityMod = other.gravityMod;
    mode = other.mode;
    baseSize = other.baseSize;
    hitboxSize = other.hitboxSize;
    vehicleSize = other.vehicleSize;
    isUpsideDown = other.isUpsideDown;
    isGoingLeft = other.isGoingLeft;
    jumpBuffered = other.jumpBuffered;
    wasJumpBuffered = other.wasJumpBuffered;
    stateJumpBuffered = other.stateJumpBuffered;
    stateRingJump = other.stateRingJump;
    statePreJump = other.statePreJump;
    isOnGround = other.isOnGround;
    touchingGround = other.touchingGround;
    isRising = other.isRising;
    isAccelerating = other.isAccelerating;
    isDashing = other.isDashing;
    dashRing = other.dashRing;
    dashStartTime = other.dashStartTime;
    dashAngle = other.dashAngle;
    dashX = other.dashX;
    dashY = other.dashY;
    totalTime = other.totalTime;
}

void Player::releaseAllButtons() {
    releaseButton(PlayerButton::Jump);
    releaseButton(PlayerButton::Left);
    releaseButton(PlayerButton::Right);
    touchingRings.clear();
    touchedRingsThisTick.clear();
    usedRings.clear();
}

void Player::switchedDirTo(PlayerButton button) {
    // Exact implementation of PlayerObject::switchedDirTo (0x1404f60e0)
    if (button == PlayerButton::Right) {
        holdingRight = true;
        leftPressedFirst = false;
        if (isSliding && lastSlideLeft) {
            isSliding = false;
            slopeSpeedBonus = 0.0;
        }
        if (platformerXVelocity < 0.0) {
            isMoving = false;
        }
    } else if (button == PlayerButton::Left) {
        holdingLeft = true;
        leftPressedFirst = true;
        if (isSliding && !lastSlideLeft) {
            isSliding = false;
            slopeSpeedBonus = 0.0;
        }
        if (platformerXVelocity > 0.0) {
            isMoving = false;
        }
    }
}

void Player::pushButton(PlayerButton button) {
    // Exact implementation of PlayerObject::pushButton (0x1404f6200)
    if (isLocked) {
        return;
    }
    if (button == PlayerButton::Jump) {
        jumpBuffered = true;
        stateRingJump = true;
        ringJumpedSincePress = false;
        usedRings.clear();
        stateJumpBuffered = jumpBuffered;
        statePreJump = stateRingJump;
        touchedRing = false;
        touchedCustomRing = false;
        touchedTeleportOrb = false;

        if (touchingRings.empty()) {
            if (isBall()) {
                if (isOnGround) {
                    updateJump(0.0f);
                }
            } else if (!isShip() && !isUfo() && !isWave() && !isSwing()) {
                if (jumpBuffered && isOnGround) {
                    updateJump(0.0f);
                }
            }
        } else {
            // Activate orbs currently overlapping player (claimTouch first)
            auto ringsCopy = touchingRings;
            for (const GameObject* orb : ringsCopy) {
                if (orb->claimTouch) {
                    ringJump(*orb);
                    jumpBuffered = false;
                    return;
                }
            }
            for (const GameObject* orb : ringsCopy) {
                ringJump(*orb);
            }
        }
    } else if (button == PlayerButton::Left || button == PlayerButton::Right) {
        switchedDirTo(button);
    }
}

void Player::releaseButton(PlayerButton button) {
    // Exact implementation of PlayerObject::releaseButton (0x1404f64c0)
    if (button == PlayerButton::Jump) {
        jumpBuffered = false;
        stateRingJump = false;
        touchedPad = true;
        if (isDashing) {
            stopDashing();
            return;
        }
    } else if (button == PlayerButton::Left) {
        holdingLeft = false;
        if (platformerXVelocity < 0.0) {
            isMoving = false;
        }
    } else if (button == PlayerButton::Right) {
        holdingRight = false;
        if (platformerXVelocity > 0.0) {
            isMoving = false;
        }
    }
}

void Player::resetTouchedRings() {
    // Remove rings no longer overlapped on the previous tick
    touchingRings.erase(
        std::remove_if(touchingRings.begin(), touchingRings.end(), [&](const GameObject* orb) {
            return touchedRingsThisTick.find(orb->id) == touchedRingsThisTick.end();
        }),
        touchingRings.end()
    );
    touchedRingsThisTick.clear();
}

void Player::propellPlayer(float bumpMod) {
    // Exact implementation of PlayerObject::propellPlayer (0x1404fdc90)
    isRising = true;
    touchingGround = false;
    isOnGround = false;
    isOnSlope = false;
    wasOnSlope = false;

    float sizeMult = (vehicleSize != 1.0f) ? 0.8f : 1.0f;
    int dir = isUpsideDown ? -1 : 1;
    setYVelocity(static_cast<double>(static_cast<float>(dir) * bumpMod * 16.0f * sizeMult));

    if (isBall() || isSpider() || isSwing()) {
        yVelocity = yVelocity * 0.6000000238418579;
    }
    if (!isLocked && !isDashing) {
        stopRotation();
        if (!isBall()) {
            runNormalRotation(false, 1.0f);
        } else {
            runBallRotation(1.0f);
        }
    }
}

void Player::bumpPlayer(float bumpMod, ObjectType padType, const GameObject* obj) {
    // Exact implementation of PlayerObject::bumpPlayer (0x1404fdae0)
    touchedPad = true;
    if (padType == ObjectType::SpiderPad) {
        if (obj != nullptr && obj->facingDown != isUpsideDown) {
            flipGravity(!isUpsideDown);
        }
        pendingSpiderTeleport = true;
        return;
    }
    propellPlayer(bumpMod);
    isAccelerating = (padType == ObjectType::RedJumpPad);
}

void Player::boostPlayer(float velocity) {
    // Exact implementation of PlayerObject::boostPlayer (0x1404fe2f0)
    isRising = true;
    touchingGround = false;
    isOnGround = false;
    isAccelerating = true;
    setYVelocity(static_cast<double>(velocity));
}

void Player::redirectPlayerForce(float rotationDeg, float modifier, float minimum, float maximum) {
    // Exact implementation of PlayerObject::redirectPlayerForce (0x1404fe0a0)
    constexpr float kDegToRad = 0.017453292519943295f;
    float targetRad = rotationDeg * kDegToRad;
    float vx = isPlatformer ? static_cast<float>(platformerXVelocity) : 0.0f;
    float vy = static_cast<float>(yVelocity);

    float mag = std::sqrt(vx * vx + vy * vy);
    float mod = (modifier != 0.0f) ? modifier : 1.0f;
    float newMag = mag * mod;
    if (maximum > 0.0f && newMag > maximum) {
        newMag = maximum;
    } else if (minimum > 0.0f && newMag < minimum) {
        newMag = minimum;
    }

    float nx = std::cos(targetRad) * newMag;
    float ny = std::sin(targetRad) * newMag;
    isAccelerating = true;
    yVelocity = static_cast<double>(ny);
    if (isPlatformer) {
        platformerXVelocity = static_cast<double>(nx);
        affectedByForces = true;
    }
}

void Player::ringJump(const GameObject& orb) {
    // Exact implementation of PlayerObject::ringJump (0x1404f6f50)
    if (isDead) {
        return;
    }
    if (usedRings.count(orb.id) != 0) {
        return;
    }
    bool isCustom = (orb.type == ObjectType::CustomRing);
    bool isTeleport = (orb.type == ObjectType::TeleportOrb);
    if (!statePreJump || isDashing || !stateJumpBuffered) {
        return;
    }
    if (isCustom) {
        if (touchedCustomRing) return;
    } else if (isTeleport) {
        if (touchedTeleportOrb) return;
    } else {
        if (touchedRing) return;
    }

    usedRings.insert(orb.id);
    if (isCustom) {
        touchedCustomRing = true;
    } else if (isTeleport) {
        touchedTeleportOrb = true;
    } else {
        touchedRing = true;
        ringJumpedSincePress = true;
    }
    if (!orb.multiActivate) {
        activatedObjects.insert(orb.id);
    }
    touchingRings.erase(
        std::remove(touchingRings.begin(), touchingRings.end(), &orb),
        touchingRings.end()
    );

    // Custom / Toggle Orb (ID 1594, 0x1404f71b0)
    if (isCustom) {
        pendingCustomRings.push_back(&orb);
        stateRingJump = false;
        return;
    }

    // Teleport Orb (ID 3027, 0x1404f71e0)
    if (isTeleport) {
        pendingTeleportOrbs.push_back(&orb);
        stateRingJump = false;
        return;
    }

    // Spider Orb (0x1404f7220)
    if (orb.type == ObjectType::SpiderOrb) {
        if (orb.facingDown != isUpsideDown) {
            flipGravity(!isUpsideDown);
        }
        pendingSpiderTeleport = true;
        return;
    }

    // Dash Orbs (0x1404f73d0 / 0x1404f7ab0)
    if (orb.type == ObjectType::DashRing) {
        startDashing(orb);
        return;
    }
    if (orb.type == ObjectType::GravityDashRing) {
        flipGravity(!isUpsideDown);
        pendingDualGravitySync = true;
        startDashing(orb);
        return;
    }

    stateRingJump = false;

    // Black (Drop) Orb
    if (orb.type == ObjectType::DropRing) {
        int dir = isUpsideDown ? -1 : 1;
        float vy = 0.0f;
        if (isFlyingMode()) {
            vy = static_cast<float>(dir) * -14.0f;
            if (isUfo()) {
                vy *= 0.8f;
            }
        } else {
            vy = static_cast<float>(dir) * -15.0f;
            if (isSpider()) {
                vy *= 1.1f;
            }
        }
        setYVelocity(static_cast<double>(vy));
        if (!isBall()) {
            if (!isLocked && !isDashing) {
                stopRotation();
                runNormalRotation(false, 1.0f);
            }
        } else {
            runBallRotation2();
        }
        isAccelerating = true;
        if (isBall() || isSwing()) {
            jumpBuffered = false;
        }
        return;
    }

    isRising = true;
    touchingGround = false;
    isOnGround = false;

    float sizeMult = (vehicleSize != 1.0f) ? 0.8f : 1.0f;
    float vel = static_cast<float>(yStart);

    switch (orb.type) {
        case ObjectType::GravityRing:
            vel *= 0.8f;
            break;
        case ObjectType::GreenRing:
            if (isShip()) {
                vel *= 0.7f;
            }
            break;
        case ObjectType::PinkJumpRing:
            if (isShip())      vel *= 0.37f;
            else if (isUfo())  vel *= 0.42f;
            else if (isBall()) vel *= 0.77f;
            else               vel *= 0.72f;
            break;
        case ObjectType::RedJumpRing:
            if (isShip()) {
                if (vehicleSize != 1.0f) vel *= 1.4f;
            } else if (isUfo()) {
                vel *= (vehicleSize == 1.0f) ? 1.02f : 1.36f;
            } else if (isBall() || isSpider()) {
                vel *= 1.34f;
            } else if (isRobot()) {
                vel *= 1.28f;
            } else {
                vel *= 1.38f;
            }
            break;
        case ObjectType::YellowJumpRing:
        default:
            if (isRobot()) {
                vel *= 0.9f;
            }
            break;
    }

    // Green orb flips gravity BEFORE setting yVelocity (calls GJBaseGameLayer::flipGravity)
    if (orb.type == ObjectType::GreenRing) {
        flipGravity(!isUpsideDown);
        pendingDualGravitySync = true;
    }

    int dir = isUpsideDown ? -1 : 1;
    setYVelocity(static_cast<double>(static_cast<float>(dir) * vel * sizeMult));

    // Exact GD order (0x1404f7780): runNormalRotation / runBallRotation2 BEFORE GravityRing flipGravity!
    if (!isBall()) {
        if (!isLocked && !isDashing) {
            stopRotation();
            runNormalRotation(false, 1.0f);
        }
    } else {
        runBallRotation2();
    }

    if (isBall() || isSpider()) {
        yVelocity = yVelocity * 0.699999988079071;
        jumpBuffered = false;
    } else if (isSwing()) {
        yVelocity = yVelocity * 0.6000000238418579;
        jumpBuffered = false;
    }

    // Blue (Gravity) orb flips gravity AFTER setting yVelocity & starting rotation (0x1404f7880)
    if (orb.type == ObjectType::GravityRing) {
        flipGravity(!isUpsideDown);
        pendingDualGravitySync = true;
    }

    if (orb.type == ObjectType::RedJumpRing) {
        isAccelerating = true;
    }
}

void Player::update(float physDt) {
    // Exact implementation of PlayerObject::update (0x1404e6fc0)
    float scaledDt = physDt * 0.9f;

    yVelocity = std::clamp(yVelocity, -1000.0, 1000.0);
    if (isPlatformer) {
        platformerXVelocity = std::clamp(platformerXVelocity, -1000.0, 1000.0);
    }

    if (isDead) {
        return;
    }

    lastPosition = position;

    if (!isLocked) {
        updateJump(scaledDt);

        if (isDashing) {
            yVelocity = 0.0;
        }

        double dy = static_cast<double>(scaledDt) * yVelocity;
        if (isPlatformer) {
            updateMove(scaledDt);
        }

        double baseXVel = isPlatformer
            ? platformerXVelocity
            : (static_cast<double>(playerSpeed) * speedMultiplier);
        double dx = baseXVel * static_cast<double>(physDt);

        if (isDashing) {
            if (!isPlatformer) {
                dy = dashY * dx;
            } else {
                dx = dashX * static_cast<double>(scaledDt);
                dy = dashY * static_cast<double>(scaledDt);
                platformerXVelocity = dashX;
                yVelocity = dashY;
            }
        } else if (isWave()) {
            int gDir = isUpsideDown ? -1 : 1;
            int holdDir = jumpBuffered ? 1 : -1;
            dy = std::abs(dx) * static_cast<double>(gDir) * static_cast<double>(holdDir);
            if (vehicleSize != 1.0f) {
                dy = dy + dy;
            }
        }

        if (isGoingLeft && !isPlatformer) {
            dx = -dx;
        }

        position.x += static_cast<float>(dx);
        position.y += static_cast<float>(dy);
    }

    // Platformer dash max-duration timeout (0x1404e8290)
    if (isPlatformer && isDashing && dashRing != nullptr &&
        dashRing->dashMaxDuration > 0.0f &&
        (totalTime - dashStartTime) > static_cast<double>(dashRing->dashMaxDuration)) {
        stopDashing();
        jumpBuffered = false;
    }

    // End-of-update state sync & countdowns (0x1404e8120)
    stateJumpBuffered = jumpBuffered;
    statePreJump = stateRingJump;
    touchedRing = false;
    --stateNoAutoJump;
    --stateDartSlide;
    --stateFlipGravity;
    --stateHitHead;
    --stateScale;
}

void Player::updateJump(float scaledDt) {
    // Exact implementation of PlayerObject::updateJump (0x1404e9b80)
    bool holdLeft = holdingLeft;
    bool holdRight = holdingRight;
    if (holdLeft && holdRight) {
        if (leftPressedFirst) holdRight = false;
        else                  holdLeft = false;
    }

    if (isPlatformer && isOnSlope) {
        float deg = std::abs(slopeAngleRadians * kRadToDeg);
        if (deg >= 80.0f || (deg >= 40.0f && currentSlope && currentSlope->isIceBlock)) {
            isOnGround = false;
        }
    }

    float baseGrav = static_cast<float>(gravity);
    bool wantJump = jumpBuffered;
    if (isRobot()) {
        wantJump = stateRingJump && jumpBuffered;
    }

    if (isBall() || isShip() || isUfo() || isWave() || isSwing() || isSpider()) {
        baseGrav = 0.958199f;
    }

    float effectiveGrav = (gravityMod != 1.0f) ? (baseGrav * gravityMod) : baseGrav;
    float sizeMult = (vehicleSize != 1.0f) ? 0.8f : 1.0f;

    // ---------------------------------------------------------
    // Flying modes: Ship, UFO, Wave, Swing
    // ---------------------------------------------------------
    if (isFlyingMode()) {
        if (vehicleSize != 1.0f) {
            sizeMult = 0.85f;
        }

        if (!isUpsideDown) {
            if ((0.0 <= yVelocity && yVelocity < static_cast<double>(8.0f / sizeMult)) ||
                (yVelocity <= 0.0 && static_cast<double>(-6.4f / sizeMult) < yVelocity)) {
                isAccelerating = false;
            }
        } else {
            if ((yVelocity <= 0.0 && static_cast<double>(-(8.0f / sizeMult)) < yVelocity) ||
                (0.0 <= yVelocity && yVelocity < static_cast<double>(-(-6.4f / sizeMult)))) {
                isAccelerating = false;
            }
        }

        float fallClampScale = 0.8f;

        if (isShip()) {
            float accelSign = 0.8f;
            if (jumpBuffered) {
                if (!isAccelerating) {
                    accelSign = -1.0f;
                } else {
                    bool movingAgainst = (!isUpsideDown) ? (yVelocity < 0.0) : (yVelocity > 0.0);
                    if (movingAgainst) accelSign = -1.0f;
                }
            } else {
                if (isAccelerating) {
                    bool movingAgainst = (!isUpsideDown) ? (yVelocity < 0.0) : (yVelocity > 0.0);
                    if (movingAgainst) accelSign = -1.0f;
                }
                if (!isFallingBugged()) {
                    accelSign = 1.2f;
                }
            }
            float shipGrav = isPlatformer ? (effectiveGrav * 0.8f) : effectiveGrav;
            float gToUse = (accelSign >= 0.0f) ? shipGrav : baseGrav;
            float mult = 0.4f;
            if (jumpBuffered && isFallingBugged()) {
                mult = 0.5f;
            }
            int dir = isUpsideDown ? -1 : 1;
            setYVelocity(yVelocity - static_cast<double>((static_cast<float>(dir) * scaledDt * gToUse * accelSign * mult) / sizeMult));
            if (jumpBuffered) {
                touchingGround = false;
            }
        } else if (isUfo()) {
            if (stateRingJump && jumpBuffered) {
                stateRingJump = false;
                float ufoJump = (vehicleSize != 1.0f) ? 8.0f : 7.0f;
                int dir = isUpsideDown ? -1 : 1;
                double targetVel = static_cast<double>(ufoJump * static_cast<float>(dir) * sizeMult);
                bool canBoost = (!isUpsideDown) ? (yVelocity < targetVel) : (yVelocity > targetVel);
                if (canBoost) {
                    setYVelocity(targetVel);
                    if ((wasOnSlope || isOnSlope) && slopeVelocity > 0.0f) {
                        double base = yVelocity;
                        setYVelocity(static_cast<double>(slopeVelocity * 0.5f) + base);
                        double cap = static_cast<double>(static_cast<float>(base * 1.399999976158142));
                        if (yVelocity > cap) {
                            setYVelocity(cap);
                        }
                    }
                }
            }
            float ufoGravScale = isFallingBugged() ? 0.8f : 1.2f;
            int dir = isUpsideDown ? -1 : 1;
            float dv = (static_cast<float>(dir) * scaledDt * effectiveGrav * ufoGravScale * 0.5f) / sizeMult;
            setYVelocity(yVelocity - static_cast<double>(dv));
            if (jumpBuffered) {
                touchingGround = false;
            }
        } else if (isSwing()) {
            if (stateRingJump && jumpBuffered) {
                stateRingJump = false;
                double prevVel = yVelocity;
                flipGravity(!isUpsideDown);
                setYVelocity(static_cast<double>(static_cast<float>(prevVel) * 0.8f));
            }
            sizeMult = 1.0f;
            fallClampScale = 1.0f;
            float swingScale = (vehicleSize != 1.0f) ? 0.6f : 0.4f;
            int dir = isUpsideDown ? -1 : 1;
            float dv = static_cast<float>(dir) * scaledDt * effectiveGrav * swingScale;
            setYVelocity(yVelocity - static_cast<double>(dv));
            if (jumpBuffered) {
                touchingGround = false;
            }
        } else if (isWave()) {
            int gDir = isUpsideDown ? -1 : 1;
            int holdDir = jumpBuffered ? 1 : -1;
            setYVelocity(static_cast<double>(playerSpeed) * speedMultiplier * static_cast<double>(gDir) * static_cast<double>(holdDir));
        }

        if (!isAccelerating && !isWave()) {
            if (!isUpsideDown) {
                double minV = static_cast<double>((fallClampScale * -8.0f) / sizeMult);
                double maxV = static_cast<double>(8.0f / sizeMult);
                setYVelocity(std::max(yVelocity, minV));
                setYVelocity(std::min(yVelocity, maxV));
            } else {
                double minV = static_cast<double>(-8.0f / sizeMult);
                double maxV = static_cast<double>((fallClampScale * 8.0f) / sizeMult);
                setYVelocity(std::max(yVelocity, minV));
                setYVelocity(std::min(yVelocity, maxV));
            }
        }
        if (isFallingBugged()) {
            isRising = false;
        }
        wasJumpBuffered = jumpBuffered;
        return;
    }

    // ---------------------------------------------------------
    // Grounded modes: Cube, Ball, Robot, Spider
    // ---------------------------------------------------------
    float modeGravMult = 1.0f;
    if (isBall() || isSpider()) {
        modeGravMult = 0.6f;
    } else if (isRobot()) {
        modeGravMult = 0.9f;
    }

    // Start jump if holding jump while grounded
    if (wantJump && isOnGround && !isDashing) {
        if (isSpider()) {
            pendingSpiderTeleport = true;
            wasJumpBuffered = jumpBuffered;
            return;
        }
        isRising = true;
        touchingGround = false;
        isOnGround = false;
        stateRingJump = false;
        touchedPad = false;
        accelerationOrSpeed = 0.0;

        float jumpVel = static_cast<float>(yStart);
        if (isRobot()) {
            jumpVel *= 0.5f;
        }

        int dir = isUpsideDown ? -1 : 1;
        setYVelocity(static_cast<double>(static_cast<float>(dir) * jumpVel * sizeMult));

        // Exact uphill slope jump boost (0x1404e9fc0)
        if (wasOnSlope || isOnSlope) {
            if ((static_cast<float>(dir) * slopeVelocity > 0.0f) &&
                (!isPlatformer || std::abs(platformerXVelocity) > 4.0)) {
                double baseVel = yVelocity;
                double dtSlope = totalTime - slopeStartTime;
                double ramp = 1.0;
                if (dtSlope < 0.10000000149011612) {
                    ramp = std::max(0.4000000059604645, dtSlope * 10.0);
                }
                float sv = isBall() ? slopeVelocity : static_cast<float>(static_cast<double>(slopeVelocity) * ramp);
                setYVelocity(static_cast<double>(sv * 0.25f) + baseVel);

                double cap = static_cast<double>(static_cast<float>(baseVel * 1.399999976158142));
                if (!isUpsideDown) {
                    if (yVelocity > cap) setYVelocity(cap);
                } else {
                    if (yVelocity < cap) setYVelocity(cap);
                }
            }
        }

        if (isBall()) {
            flipGravity(!isUpsideDown);
            yVelocity = yVelocity * 0.6000000238418579;
            jumpBuffered = false;
        } else if (!isRobot() && !isSpider() && !isLocked && !isDashing) {
            stopRotation();
            runNormalRotation(false, 1.0f);
        }

        wasJumpBuffered = jumpBuffered;
        return;
    }

    if (isRising) {
        int dir = isUpsideDown ? -1 : 1;
        if (isRobot() && jumpBuffered && !touchedPad && accelerationOrSpeed < 1.5) {
            accelerationOrSpeed += static_cast<double>(scaledDt * 0.1f);
            setYVelocity(yVelocity + static_cast<double>(static_cast<float>(dir) * scaledDt * effectiveGrav * modeGravMult));
        }
        setYVelocity(yVelocity - static_cast<double>(static_cast<float>(dir) * scaledDt * effectiveGrav * modeGravMult));

        bool stoppedRising = isFallingBugged();
        if (!stoppedRising && isPlatformer) {
            stoppedRising = (!isUpsideDown) ? (yVelocity <= 0.0) : (yVelocity >= 0.0);
        }
        if (stoppedRising) {
            isRising = false;
            hasStartedFalling = true;
            touchingGround = false;
        }
        wasJumpBuffered = jumpBuffered;
        return;
    }

    // Falling / grounded gravity integration
    if (isFallingBugged() &&
        (!isPlatformer || !isRobot() || (totalTime - lastLandTime) >= 0.05000000447034836)) {
        isOnGround = false;
    }

    int dir = isUpsideDown ? -1 : 1;
    setYVelocity(yVelocity - static_cast<double>(static_cast<float>(dir) * scaledDt * effectiveGrav * modeGravMult));

    double vel = yVelocity;
    if (!isUpsideDown) {
        if (vel <= -15.0) vel = -15.0;
    } else {
        if (vel >= 15.0) vel = 15.0;
    }
    setYVelocity(vel);

    // Start Cube rotation when falling off an edge (0x1404ea620)
    bool pastFallRot = (!isUpsideDown) ? (yVelocity <= -0.25) : (yVelocity >= 0.25);
    if (pastFallRot && !isBall() && !isSpider() && !isRobot() && !isRotating &&
        !isOnSlope && (!isPlatformer || !touchingGround) && !isLocked && !isDashing) {
        stopRotation();
        runNormalRotation(false, 1.0f);
    }

    if (isFallingBugged()) {
        bool pastGroundDetach = (!isUpsideDown) ? (yVelocity < -4.0) : (yVelocity > 4.0);
        if (pastGroundDetach) {
            touchingGround = false;
        }
    }

    wasJumpBuffered = jumpBuffered;
}

void Player::updateMove(float scaledDt) {
    // Exact implementation of platformer movement from PlayerObject::updateMove (0x1404e8310)
    double maxSpeed = static_cast<double>(playerSpeed) * speedMultiplier;
    if (isOnSlope && !slopeIsDownhill && !slopeResnapped) {
        maxSpeed *= static_cast<double>(std::cos(slopeAngle));
    }

    bool shouldDecel = true;
    double prevVx = platformerXVelocity;
    float friction = isOnIce ? 0.2f : 1.0f;

    bool holdLeft = holdingLeft;
    bool holdRight = holdingRight;
    bool anyDir = holdLeft || holdRight || forcedSlideLeft || forcedSlideRight;
    if (holdLeft && holdRight) {
        if (leftPressedFirst) holdRight = false;
        else                  holdLeft = false;
    }

    if (!isOnIce && !touchingGround && (holdLeft != lastSlideLeft)) {
        if (slopeJumpCount < 1) {
            double dtReset = totalTime - slopeJumpResetTime;
            if (dtReset < 0.5) {
                friction = static_cast<float>((dtReset + dtReset) * 0.800000011920929 + 0.20000000298023224);
            }
        } else {
            friction = 0.2f;
        }
    }

    int moveDir = holdLeft ? -1 : 1;
    double accel = static_cast<double>(scaledDt) * 0.5 * static_cast<double>(friction);

    bool slidingDownSlope =
        ((forcedSlideLeft && holdLeft) || (forcedSlideRight && holdRight)) &&
        std::abs(prevVx) >= maxSpeed * 0.949999988079071 &&
        isOnSlope && !slopeResnapped;

    if (isSliding || slidingDownSlope) {
        double bonusScale = 1.0;
        if (yVelocityBeforeSlope < 0.0) {
            bonusScale = 1.0 - (yVelocityBeforeSlope / 15.0) * 0.30000001192092896;
        }
        if (slidingDownSlope) {
            slopeSpeedBonus += static_cast<double>(scaledDt * 0.25f) * bonusScale;
        }
        maxSpeed += slopeSpeedBonus;
        isSliding = true;
    }

    if ((holdLeft && platformerXVelocity > 0.0) || (holdRight && platformerXVelocity < 0.0)) {
        accel *= 1.5;
    }

    double decelRate = 0.05000000074505806;
    if (!holdLeft && !holdRight) {
        decelRate = 0.20000000298023224;
        if (!isOnIce) {
            float rampVal = std::min(1.0f, decelerationRamp + 0.2f);
            float rampRate = 0.2f;
            if (!touchingGround) {
                if (isShip() || isBall() || isUfo())       rampRate = 0.02f;
                else if (isRobot() || isSpider())          rampRate = 0.1f;
                else                                       rampRate = 0.05f;
            }
            decelerationRamp += scaledDt * rampRate;
            decelRate = static_cast<double>(rampVal);
        }
    } else {
        decelerationRamp = 0.0f;
        shouldDecel = false;
        if ((holdLeft && platformerXVelocity > -maxSpeed) ||
            (holdRight && platformerXVelocity < maxSpeed)) {
            platformerXVelocity += static_cast<double>(moveDir) * accel;
        }
        decelRate = 0.05000000074505806;
    }

    if (std::abs(platformerXVelocity) < 0.5) {
        affectedByForces = false;
    }
    if (affectedByForces || isMoving) {
        shouldDecel = true;
    }
    if ((hasPlatformMomentum || affectedByForces || isMoving) && !isOnIce) {
        decelRate = anyDir ? 0.05000000074505806 : 0.20000000298023224;
    } else if (forcedSlopeSlide && !isOnIce) {
        decelRate = 0.10000000149011612;
    }

    // Apply deceleration / drag or speed clamp
    if (shouldDecel || std::abs(platformerXVelocity) > maxSpeed) {
        float iceMult = (isOnIce || isMoving) ? 0.15f : 1.0f;
        double vx = platformerXVelocity;
        vx -= vx * decelRate * static_cast<double>(scaledDt) * static_cast<double>(iceMult);
        platformerXVelocity = vx;

        bool crossedZero = (prevVx > 0.0 && vx < 0.0) || (prevVx < 0.0 && vx > 0.0);
        if (std::abs(vx) < 0.009999999776482582 || crossedZero) {
            platformerXVelocity = 0.0;
            isMoving = false;
            forcedSlopeSlide = false;
            affectedByForces = false;
            hasPlatformMomentum = false;
        }
    } else {
        double vx = platformerXVelocity;
        bool crossedZero = (prevVx > 0.0 && vx < 0.0) || (prevVx < 0.0 && vx > 0.0);
        if (std::abs(vx) < 0.009999999776482582 || crossedZero) {
            isMoving = false;
            forcedSlopeSlide = false;
            affectedByForces = false;
            hasPlatformMomentum = false;
        }
    }

    if (holdLeft)       isGoingLeft = true;
    else if (holdRight) isGoingLeft = false;
}

void Player::hitGround(const GameObject* obj, bool /*notFlipped*/) {
    // Core physics state from PlayerObject::hitGround (0x1404fa250)
    int dir = isUpsideDown ? -1 : 1;
    double prevVel = yVelocity;

    isOnIce = (obj != nullptr && obj->isIceBlock);
    yVelocity = 0.0;
    isSliding = false;
    touchingGround = true;
    if (static_cast<double>(dir) * prevVel <= 5.0) {
        lastLandTime = totalTime;
        isOnGround = true;
    }

    if (!isBall()) {
        if (isRotating || wasOnSlope) {
            stopRotation();
        }
    } else {
        if (isBallRotating && !isOnSlope) {
            stopRotation();
        }
        if (ballSpinning) {
            stopRotation();
        }
        if (!isRotating && !isLocked && !isDashing) {
            stopRotation();
            runBallRotation(1.0f);
        }
    }
    if (!isBall() && !isShip() && !isUfo() && !isWave() && !isSwing() &&
        !isOnSlope && !wasOnSlope) {
        int rotInt = static_cast<int>(rotationDeg);
        if (rotInt != (rotInt / 90) * 90) {
            stopRotation();
        }
    }
}

void Player::stopRotation() {
    isRotating = false;
    ballSpinning = false;
    isBallRotating = false;
    rotationSpeed = 0.0f;
}

void Player::runNormalRotation(bool notNormalMode, float speed) {
    // Exact implementation of PlayerObject::runNormalRotation (0x1404eb4d0)
    if (!notNormalMode &&
        (isShip() || isUfo() || isWave() || isSwing() || isRobot() || isSpider() || isDashing ||
         (isPlatformer && !holdingLeft && !holdingRight && !forcedSlideLeft && !forcedSlideRight))) {
        return;
    }
    float denom = (vehicleSize == 1.0f) ? 0.43333334f : 0.33333334f;
    isRotating = true;
    int gravDir = isUpsideDown ? -180 : 180;
    int moveDir = isGoingLeft ? -1 : 1;
    rotationSpeed = (static_cast<float>(gravDir * moveDir) * gravityMod * speed) / denom;
}

void Player::runBallRotation(float speed) {
    // Exact implementation of PlayerObject::runBallRotation (0x1404eb600)
    if (isDashing || isPlatformer) {
        return;
    }
    isBallRotating = (speed != 1.0f);
    rotateSpeed = speed;
    float sizeFactor = (vehicleSize == 1.0f) ? 1.0f : 0.8f;
    float speedFactor = 1.0f;
    if (playerSpeed == 0.7f)      speedFactor = 1.2405638f;
    else if (playerSpeed == 1.1f) speedFactor = 0.80424345f;
    else if (playerSpeed == 1.3f) speedFactor = 0.6657693f;
    else if (playerSpeed == 1.6f) speedFactor = 0.5409375f;
    int gravDir = isUpsideDown ? -120 : 120;
    int moveDir = isGoingLeft ? -1 : 1;
    rotationSpeed = static_cast<float>(gravDir * moveDir) / (sizeFactor * 0.2f * speedFactor);
    isRotating = true;
}

void Player::runBallRotation2() {
    // Exact implementation of PlayerObject::runBallRotation2 (0x1404eb730)
    if (isDashing) {
        return;
    }
    float sizeFactor = (vehicleSize == 1.0f) ? 1.0f : 0.8f;
    float speedFactor = 1.0f;
    if (playerSpeed == 0.7f)      speedFactor = 1.2405638f;
    else if (playerSpeed == 1.1f) speedFactor = 0.80424345f;
    else if (playerSpeed == 1.3f) speedFactor = 0.6657693f;
    else if (playerSpeed == 1.6f) speedFactor = 0.5409375f;
    int gravDir = isUpsideDown ? 340 : -340;
    int moveDir = isGoingLeft ? -1 : 1;
    ballSpinning = true;
    rotationSpeed = (static_cast<float>(gravDir * moveDir) * gravityMod) / (sizeFactor * 0.8f * speedFactor);
}

float Player::convertToClosestRotation(float targetDeg) const {
    // Exact implementation of PlayerObject::convertToClosestRotation (0x1404eb3b0)
    if (isShip() || isUfo() || isWave() || isSwing() || isRobot() || isSpider() || isDashing) {
        return targetDeg;
    }
    float cur = static_cast<float>(static_cast<int>(rotationDeg) % 360);
    float lo = targetDeg;
    float hi = targetDeg;
    if (targetDeg <= cur) {
        while (hi < cur) {
            lo = hi;
            hi += 90.0f;
        }
    } else {
        do {
            lo = hi;
            hi = lo - 90.0f;
        } while (cur < hi);
    }
    return (std::abs(cur - lo) <= std::abs(cur - hi)) ? lo : hi;
}

void Player::updateRotationTo(float physDt, float targetDeg) {
    // Exact implementation of PlayerObject::updateRotation(dt, rotation) (0x1404ef5b0)
    if (isDashing) {
        return;
    }
    float rate = playerSpeed * 0.175f;
    if (isShip()) {
        rate *= 0.5f;
    } else if (!isUfo() && !isWave() && !isSwing() && !isBall() &&
               touchingGround && !isOnSlope && !wasOnSlope) {
        rate *= 3.0f;
    }
    float alpha = (rate * physDt <= physDt) ? (rate * physDt) : physDt;
    float newRad = slerpAngleRad(rotationDeg * kDegToRad, targetDeg * kDegToRad, alpha);
    rotationDeg = newRad * kRadToDeg;
}

void Player::updateShipRotation(float physDt) {
    // Exact implementation of PlayerObject::updateShipRotation (0x1404eefa0)
    if (isOnSlope || isDashing) {
        return;
    }
    float dx = (isFlyingMode() && isGoingLeft)
        ? std::abs(position.x - lastPlayerPos.x)
        : (position.x - lastPlayerPos.x);
    float negDy = -(position.y - lastPlayerPos.y);
    if (negDy * negDy + dx * dx < physDt * 1.2f && !(isPlatformer && (isShip() || isUfo()))) {
        return;
    }
    float targetRad = std::atan2(negDy, dx);
    float curRad = rotationDeg * kDegToRad;
    if (isUfo()) {
        targetRad *= -0.4f;
    }
    float slerpRate = 0.15f;
    if (touchingGround && isFlyingMode()) {
        targetRad = 0.0f;
    }
    if (isUfo()) {
        slerpRate = 0.07f;
        if (isUpsideDown == isGoingLeft) {
            targetRad = std::max(-0.1f, targetRad);
        } else {
            targetRad = std::min(0.1f, targetRad);
        }
    } else if (isWave()) {
        slerpRate = (vehicleSize == 1.0f) ? 0.25f : 0.4f;
    }
    if (touchingGround && isFlyingMode()) {
        slerpRate *= 0.25f;
    }
    float alpha = std::min(physDt, slerpRate * physDt);
    rotationDeg = slerpAngleRad(curRad, targetRad, alpha) * kRadToDeg;
}

void Player::updateRotation(float physDt) {
    // Exact implementation of PlayerObject::updateRotation(dt) (0x1404ef390)
    if (isLocked || isDashing) {
        return;
    }
    if (!isBall()) {
        if (isOnSlope) {
            float target = convertToClosestRotation(static_cast<float>(slopeRotation * static_cast<double>(kRadToDeg)));
            updateRotationTo(physDt, target);
        } else if (isFlyingMode()) {
            updateShipRotation(physDt);
        } else {
            bool groundSnap = false;
            if (touchingGround) {
                bool slowFall = (!isUpsideDown) ? (yVelocity >= -0.25) : (yVelocity <= 0.25);
                if (slowFall && !wasOnSlope) {
                    if (!isPlatformer || !isRotating) {
                        stopRotation();
                        updateRotationTo(physDt, convertToClosestRotation(0.0f));
                    }
                    groundSnap = true;
                }
            }
            if (!groundSnap && (isRobot() || isSpider()) && !wasOnSlope) {
                updateRotationTo(physDt * 0.5f, 0.0f);
            }
        }
    }
    if (rotationSpeed != 0.0f) {
        float mul = (isBallRotating && isBall()) ? rotateSpeed : 1.0f;
        rotationDeg += (physDt / 60.0f) * rotationSpeed * mul;
    }
}

void Player::checkSnapJumpToObject(const GameObject* obj) {
    // Exact logic of PlayerObject::checkSnapJumpToObject (0x1404f1eb0):
    // Cube staircase X-alignment snap when landing on consecutive solid blocks at stair-step spacing.
    if (obj == nullptr) {
        return;
    }

    const GameObject* prev = objectSnappedTo;
    if (prev != nullptr && prev->id != obj->id && prev->type == ObjectType::Solid) {
        const Vec2& prevPos = prev->position;
        const Vec2& curPos = obj->position;

        float dx1 = 120.0f;
        float dx2 = 90.0f;
        float dx3 = 150.0f;
        float maxSnap = 1.0f;

        if (playerSpeed == 0.9f) {
            if (vehicleSize != 1.0f) {
                dx1 = 90.0f;
            }
        } else if (playerSpeed == 0.7f) {
            dx2 = 60.0f;
            dx3 = 120.0f;
            dx1 = 90.0f;
        } else if (playerSpeed == 1.1f) {
            dx1 = 150.0f;
            dx2 = 120.0f;
            dx3 = 195.0f;
            maxSnap = 2.0f;
            if (vehicleSize != 1.0f) {
                dx1 = 90.0f;
            }
        } else if (playerSpeed == 1.3f) {
            dx1 = 180.0f;
            dx3 = 225.0f;
            dx2 = 135.0f;
            maxSnap = 2.0f;
            if (vehicleSize != 1.0f) {
                dx1 = 90.0f;
            }
        }

        const int dir = isUpsideDown ? -1 : 1;
        bool matched = false;
        if (std::abs(curPos.x - (prevPos.x + dx1)) <= maxSnap &&
            std::abs(curPos.y - (prevPos.y + static_cast<float>(dir) * 30.0f)) <= maxSnap) {
            matched = true;
        } else if (std::abs(curPos.x - (prevPos.x + dx3)) <= maxSnap &&
                   std::abs(curPos.y - (prevPos.y - static_cast<float>(dir) * 30.0f)) <= maxSnap) {
            matched = true;
        } else if (std::abs(curPos.x - (prevPos.x + dx2)) <= maxSnap &&
                   std::abs(curPos.y - (prevPos.y + static_cast<float>(dir) * 60.0f)) <= maxSnap) {
            matched = true;
        }

        if (matched) {
            double targetX = static_cast<double>(obj->position.x) + snapDistance;
            double curX = static_cast<double>(position.x);
            double lim = static_cast<double>(maxSnap);
            if (std::abs(targetX - curX) > lim) {
                targetX = (targetX <= curX) ? (curX - lim) : (curX + lim);
            }
            position.x = static_cast<float>(targetX);
        }
    }

    objectSnappedTo = obj;
    snapDistance = static_cast<double>(position.x - obj->position.x);
}

Rect Player::outerRect() const {
    float sz = hitboxSize * vehicleSize;
    return Rect{
        position.x - sz * 0.5f,
        position.y - sz * 0.5f,
        sz,
        sz,
    };
}

Rect Player::innerRect() const {
    float sz = hitboxSize * vehicleSize * kInnerHitboxScale;
    return Rect{
        position.x - sz * 0.5f,
        position.y - sz * 0.5f,
        sz,
        sz,
    };
}

OBB2D Player::orientedBox() const {
    float sz = hitboxSize * vehicleSize;
    return OBB2D::fromCenter(position, sz, sz, -rotationDeg * kDegToRad);
}

bool Player::collidedWithSolid(float physDt, GameObject& obj, const Rect* overrideRect) {
    // Core static, moving-block & breakable path from PlayerObject::collidedWithObjectInternal (0x1404efd50)
    if (obj.isDisabled()) {
        return false;
    }

    Rect pRect = outerRect();
    Rect oRect = overrideRect ? *overrideRect : obj.rect();

    if (obj.useOrientedBox && overrideRect == nullptr) {
        if (!pRect.intersects(obj.broadphaseRect())) {
            return false;
        }
        if (!obj.orientedBox().overlaps(orientedBox())) {
            return false;
        }
    } else if (!pRect.intersects(oRect)) {
        return false;
    }

    bool isBreakable = (obj.type == ObjectType::Breakable);

    float platSideTrim = isPlatformer ? 5.0f : 0.0f;
    double snapMargin = (!isPlatformer || wasOnSlope || isOnSlope) ? 10.0 : 5.0;
    if (stateScale > 0) {
        snapMargin = 15.0;
    }

    int dir = isUpsideDown ? -1 : 1;
    double signedMargin = static_cast<double>(dir) * snapMargin;
    if (isFlyingMode() && !isPlatformer) {
        signedMargin = static_cast<double>(static_cast<float>(dir) * 6.0f);
    }
    if (wasOnSlope) {
        signedMargin += static_cast<double>(dir) * slopeCenterOffset;
    }

    // Moving platform vertical snap boost (0x1404f0080)
    float objDeltaY = obj.position.y - obj.lastPosition.y;
    bool movingUpTowardPlayer = (!isUpsideDown) ? (objDeltaY > 0.0f) : (objDeltaY < 0.0f);
    if (physDt > 0.0f && movingUpTowardPlayer) {
        double objVelY = static_cast<double>(std::abs(objDeltaY) / physDt);
        signedMargin += static_cast<double>(dir) * objVelY;
    }

    double deltaY = static_cast<double>(position.y - lastPosition.y);
    double bottomWithSnap =
        static_cast<double>(position.y - pRect.height * 0.5f * static_cast<float>(dir)) + signedMargin;
    double prevBottomWithSnap = bottomWithSnap - deltaY;

    double topWithSnap =
        static_cast<double>(position.y + pRect.height * 0.5f * static_cast<float>(dir)) - signedMargin;
    double prevTopWithSnap = topWithSnap - deltaY;

    double blockTop = static_cast<double>(oRect.maxY());
    double blockBottom = static_cast<double>(oRect.minY());
    double blockMinX = static_cast<double>(oRect.minX());
    double blockMaxX = static_cast<double>(oRect.maxX());
    double blockCenterX = static_cast<double>(oRect.x + oRect.width * 0.5f);

    // Narrowed horizontal rect for top/bottom checks in platformer (0x1404f05d0)
    Rect vertCheckRect{
        pRect.x + platSideTrim * 0.5f,
        pRect.y,
        pRect.width - platSideTrim,
        pRect.height,
    };

    bool canHeadBonk = isPlatformer || isFlyingMode() || isBall() || isBreakable || stateHitHead > 0 || stateFlipGravity > 0;
    bool handledVertical = false;
    bool waveCanSlide = !isWave() || stateDartSlide > 0; // Wave dies on solid blocks unless touching D-block (0x1404f0280)
    const GameObject* snapObj = (overrideRect == nullptr) ? &obj : nullptr;

    if (waveCanSlide && vertCheckRect.intersects(oRect)) {
        if (!isUpsideDown) {
            bool aboveTop = (bottomWithSnap >= blockTop) || (prevBottomWithSnap >= blockTop);
            if (aboveTop && yVelocity <= 0.0) {
                position.y = static_cast<float>(static_cast<double>(pRect.height * 0.5f) + blockTop);
                if (mode == GameMode::Cube) {
                    checkSnapJumpToObject(snapObj);
                }
                hitGround(&obj, false);
                lastCollisionBottom = obj.id;
                if (mode == GameMode::Cube && stateNoAutoJump > 0 && ringJumpedSincePress) {
                    jumpBuffered = false;
                }
                return true;
            }
            // Ceiling / head bonk (normal gravity)
            bool belowBottom = (topWithSnap <= blockBottom) || (prevTopWithSnap <= blockBottom);
            if (canHeadBonk && !obj.isPassable && belowBottom && yVelocity >= 0.0) {
                position.y = static_cast<float>(blockBottom - static_cast<double>(pRect.height * 0.5f));
                if (mode == GameMode::Cube) {
                    checkSnapJumpToObject(snapObj);
                }
                yVelocity = 0.0;
                lastCollisionTop = obj.id;
                if (isBreakable) {
                    obj.isBroken = true;
                }
                handledVertical = true;
            }
        } else {
            bool belowBottom = (bottomWithSnap <= blockBottom) || (prevBottomWithSnap <= blockBottom);
            if (belowBottom && yVelocity >= 0.0) {
                position.y = static_cast<float>(blockBottom - static_cast<double>(pRect.height * 0.5f));
                if (mode == GameMode::Cube) {
                    checkSnapJumpToObject(snapObj);
                }
                hitGround(&obj, false);
                lastCollisionBottom = obj.id;
                if (mode == GameMode::Cube && stateNoAutoJump > 0 && ringJumpedSincePress) {
                    jumpBuffered = false;
                }
                return true;
            }
            // Ceiling / head bonk (upside down)
            bool aboveTop = (topWithSnap >= blockTop) || (prevTopWithSnap >= blockTop);
            if (canHeadBonk && !obj.isPassable && aboveTop && yVelocity <= 0.0) {
                position.y = static_cast<float>(blockTop + static_cast<double>(pRect.height * 0.5f));
                if (mode == GameMode::Cube) {
                    checkSnapJumpToObject(snapObj);
                }
                yVelocity = 0.0;
                lastCollisionTop = obj.id;
                if (isBreakable) {
                    obj.isBroken = true;
                }
                handledVertical = true;
            }
        }
    }

    if (handledVertical) {
        return true;
    }

    // Platformer horizontal wall pushout (0x1404f15f0)
    if (isPlatformer && !obj.isPassable) {
        Rect horizCheckRect{
            pRect.x,
            pRect.y + platSideTrim * 0.5f,
            pRect.width,
            pRect.height - platSideTrim,
        };
        double upperProbe = static_cast<double>(position.y + pRect.height * 0.5f) - snapMargin;
        double lowerProbe = static_cast<double>(position.y - pRect.height * 0.5f) + snapMargin;
        bool yOverlap = (upperProbe < blockTop && blockBottom < upperProbe) ||
                        (lowerProbe < blockTop && blockBottom < lowerProbe);
        if (horizCheckRect.intersects(oRect) && yOverlap) {
            if (static_cast<double>(position.x) > blockCenterX) {
                position.x = static_cast<float>(blockMaxX + static_cast<double>(pRect.width * 0.5f));
                if (platformerXVelocity < 0.0) {
                    platformerXVelocity = 0.0;
                }
            } else {
                position.x = static_cast<float>(blockMinX - static_cast<double>(pRect.width * 0.5f));
                if (platformerXVelocity > 0.0) {
                    platformerXVelocity = 0.0;
                }
            }
            if (isDashing) {
                stopDashing();
                jumpBuffered = false;
            }
            return true;
        }
        return false;
    }

    // Classic mode: 0.3x inner hitbox check -> gravity-flip head-bonk grace, Breakable shatter, or lethal impact (0x1404f1da1)
    if (!isPlatformer && !obj.isPassable && innerRect().intersects(oRect)) {
        // Exact GD head-side check (bVar22 in PlayerObject::collidedWithObjectInternal, 0x1404f0640)
        bool onHeadSide = !isUpsideDown
            ? (bottomWithSnap <= blockBottom || prevBottomWithSnap <= blockBottom)
            : (bottomWithSnap >= blockTop || prevBottomWithSnap >= blockTop);

        if (onHeadSide && lastFlipTime != 0.0 &&
            (totalTime - lastFlipTime) < 0.10000000149011612) {
            // 0.1s post-flipGravity head-bonk grace: snap out to head surface without dying (0x1404f1a00)
            double snapY = !isUpsideDown
                ? (blockBottom - static_cast<double>(pRect.height * 0.5f))
                : (blockTop + static_cast<double>(pRect.height * 0.5f));
            position.y = static_cast<float>(snapY);
            hitGround(&obj, true);
            touchingGround = false;
            return true;
        }
        if (isSpider() && lastSpiderFlipTime != 0.0 &&
            oRect.maxX() < innerRect().maxX() &&
            (totalTime - lastSpiderFlipTime) < 0.03999999910593033) {
            return true;
        }
        if (isBreakable) {
            obj.isBroken = true;
            return true;
        }
        isDead = true;
        return true;
    }

    return false;
}

bool Player::preSlopeCollision(float physDt, GameObject& slope) {
    // Exact logic of PlayerObject::preSlopeCollision (0x1404ed660)
    if (slope.id == collidingWithSlopeId) {
        return false;
    }

    Rect sRect = slope.rect();
    Rect pRect = outerRect();

    bool solidLeft = (slope.slopeDir == SlopeDirection::FloorDownhill ||
                      slope.slopeDir == SlopeDirection::CeilingUphill);
    bool solidTop = slope.slopeIsTop();
    float vertTrim = (isPlatformer && (isOnSlope || wasOnSlope)) ? 5.0f : 0.0f;

    bool handledSide = false;
    float horizTrim = 0.0f;

    if (solidLeft) {
        if (position.x < sRect.x) {
            handledSide = true;
            horizTrim = (!isGoingLeft || isPlatformer) ? 0.0f : 1.0f;
            float trim = horizTrim + vertTrim;
            Rect edge{sRect.x, sRect.y + trim, 1.0f, sRect.height - trim * 2.0f};
            if (pRect.intersects(edge)) {
                collidedWithSolid(physDt, slope, &edge);
            }
        }
    } else {
        if (position.x > sRect.maxX()) {
            handledSide = true;
            horizTrim = (!isGoingLeft && !isPlatformer) ? 1.0f : 0.0f;
            float trim = horizTrim + vertTrim;
            Rect edge{sRect.maxX() - 1.0f, sRect.y + trim, 1.0f, sRect.height - trim * 2.0f};
            if (pRect.intersects(edge)) {
                collidedWithSolid(physDt, slope, &edge);
            }
        }
    }

    // Back horizontal face (bottom edge of floor slope, top edge of ceiling slope)
    Rect baseEdge = solidTop
        ? Rect{sRect.x + horizTrim, sRect.maxY() - 1.0f, sRect.width - horizTrim * 2.0f, 1.0f}
        : Rect{sRect.x + horizTrim, sRect.y, sRect.width - horizTrim * 2.0f, 1.0f};

    bool onSlopeSideOfBase = solidTop
        ? (position.y < baseEdge.maxY())
        : (position.y > baseEdge.maxY());

    if (!onSlopeSideOfBase) {
        handledSide = true;
        if (pRect.intersects(baseEdge)) {
            collidedWithSolid(physDt, slope, &baseEdge);
        }
    }

    if (!sRect.intersects(pRect)) {
        return true;
    }
    return handledSide;
}

void Player::collidedWithSlope(float physDt, GameObject& slope, bool forced) {
    // Exact logic of PlayerObject::collidedWithSlopeInternal (0x1404edb90)
    if (!forced && preSlopeCollision(physDt, slope)) {
        return;
    }

    Rect pRect = outerRect();
    Rect sRect = slope.rect();

    bool uphill = slope.slopeUphill();
    bool isDownhill = !uphill;
    bool movingLeft = isPlatformer ? (platformerXVelocity < 0.0) : isGoingLeft;
    if (movingLeft) {
        isDownhill = uphill;
    }

    bool isTop = slope.slopeIsTop();
    if (isUpsideDown) {
        isDownhill = !isDownhill;
    }

    int dir = isUpsideDown ? -1 : 1;
    if (wasOnSlope && (static_cast<float>(dir) * slopeVelocity > 0.0f) &&
        isDownhill && isCurrentSlopeTop == isTop && isCurrentSlopeTop == isUpsideDown) {
        return;
    }

    float slopeVertSpeed = sRect.height /
        static_cast<float>(static_cast<double>(sRect.width) /
                           (static_cast<double>(playerSpeed) * speedMultiplier));
    if (wasOnSlope && (static_cast<float>(dir) * slopeVelocity > 0.0f) &&
        static_cast<double>(slopeVertSpeed) < currentSlopeYVelocity) {
        return;
    }

    float snapPadding = static_cast<float>(isDownhill ? (wasOnSlope ? 4 : 1) : 0);

    // Quick vertical bounds reject
    float prevHalfDiag = (pRect.height * 0.5f) / std::cos(static_cast<float>(slopeRotation));
    float probeY = isUpsideDown
        ? (position.y + prevHalfDiag + snapPadding)
        : (position.y - prevHalfDiag - snapPadding);

    if (!wasOnSlope) {
        Rect innerSlope{sRect.x, sRect.y + 1.0f, sRect.width, sRect.height - 2.0f};
        if (!pRect.intersects(innerSlope)) {
            return;
        }
    } else {
        if (!isUpsideDown) {
            if (sRect.maxY() < probeY) return;
        } else {
            if (probeY < sRect.y) return;
        }
    }

    float angle = std::atan(sRect.height / sRect.width);
    float halfDiag = (pRect.height / std::cos(angle)) * 0.5f;

    float minY = sRect.minY();
    float maxY = sRect.maxY();
    double surfY = slope.slopeYPos(position.x);

    float snapY = 0.0f;
    bool atFarEdge = false;
    bool atNearEdge = false;
    if (!isTop) {
        float topClamp = maxY + pRect.height * 0.5f;
        float raw = static_cast<float>(surfY) + halfDiag;
        atFarEdge = (raw >= topClamp);
        snapY = atFarEdge ? topClamp : raw;
        atNearEdge = (snapY <= minY);
        if (atNearEdge) snapY = minY;
    } else {
        float botClamp = minY - pRect.height * 0.5f;
        float raw = static_cast<float>(surfY) - halfDiag;
        atFarEdge = (raw <= botClamp);
        snapY = atFarEdge ? botClamp : raw;
        atNearEdge = (snapY >= maxY);
        if (atNearEdge) snapY = maxY;
    }

    bool isCeilingContact = (isUpsideDown != isTop);
    bool shouldSnap = false;

    if (!isCeilingContact) {
        bool allowPadding = isDownhill && !isOnSlope &&
                            (!isRising || isFlyingMode()) &&
                            !(isShip() && jumpBuffered);
        if (!isUpsideDown) {
            if (position.y <= snapY) {
                shouldSnap = true;
            } else if (allowPadding && position.y < snapY + snapPadding) {
                if (!isUfo() || yVelocity <= 0.0) {
                    shouldSnap = true;
                }
            }
        } else {
            if (position.y >= snapY) {
                shouldSnap = true;
            } else if (allowPadding && position.y > snapY - snapPadding) {
                if (!isUfo() || yVelocity >= 0.0) {
                    shouldSnap = true;
                }
            }
        }
    } else {
        // Ceiling slope contact
        float ceilPad = isDownhill ? 0.0f : snapPadding;
        if (!isUpsideDown) {
            shouldSnap = (position.y >= snapY - ceilPad);
        } else {
            shouldSnap = (position.y <= snapY + ceilPad);
        }
        if (shouldSnap && !isFlyingMode() && !isBall() && !isPlatformer && stateHitHead < 1) {
            bool grace = (gameModeChangedTime != 0.0 && (totalTime - gameModeChangedTime) < 0.10000000149011612) ||
                         (lastFlipTime != 0.0 && (totalTime - lastFlipTime) < 0.10000000149011612);
            if (!grace) {
                float testY = isUpsideDown ? (position.y + 2.0f) : (position.y - 2.0f);
                bool pastMargin = isUpsideDown ? (testY <= snapY) : (testY >= snapY);
                if (pastMargin) {
                    isDead = true;
                    return;
                }
                isOnGround = false;
                touchingGround = false;
                return;
            }
        }
    }

    if (!shouldSnap) {
        return;
    }

    if (slope.slopeIsHazard || (isWave() && stateDartSlide < 1 && !isPlatformer && stateHitHead < 1)) {
        isDead = true;
        return;
    }

    if (wasOnSlope) {
        bool sameSnapY = (lastSlopeSnapY == static_cast<double>(snapY));
        bool platStopped = isPlatformer && std::abs(platformerXVelocity) < 0.10000000149011612;
        if (sameSnapY && !platStopped) {
            return;
        }
        // Moving slope far-edge / near-edge detach (PlayerObject::collidedWithSlopeInternal, 0x1404ee7b0)
        float slopeDeltaY = slope.position.y - slope.lastPosition.y;
        bool repeatedEdge = (atFarEdge && lastSlopeSnapAtFarEdge) || (atNearEdge && lastSlopeSnapAtNearEdge);
        if (slopeDeltaY != 0.0f && repeatedEdge && !isDashing && !platStopped) {
            return;
        }
    }

    currentSlope = &slope;
    slopeAngle = angle;
    slopeAngleRadians = angle;
    slopeCenterOffset = static_cast<double>(halfDiag - pRect.height * 0.5f);
    isCurrentSlopeTop = isTop;
    lastSlopeSnapY = static_cast<double>(snapY);
    collidingWithSlopeId = slope.id;
    slopeIsDownhill = isDownhill;
    lastSlopeSnapAtFarEdge = atFarEdge;
    lastSlopeSnapAtNearEdge = atNearEdge;

    int rotSign = isUpsideDown ? -1 : 1;
    if (!isDownhill) rotSign = -rotSign;
    if (movingLeft)  rotSign = -rotSign;
    slopeRotation = static_cast<double>(static_cast<float>(rotSign) * angle * kRadToDeg * kDegToRad);

    position.y = snapY;
    isOnSlope = true;
    if (!wasOnSlope) {
        slopeStartTime = totalTime;
        yVelocityBeforeSlope = yVelocity;
    }
    slopeResnapped = isCeilingContact;

    if (!isCeilingContact) {
        float prevVy = static_cast<float>(yVelocity);
        hitGround(&slope, false);
        if ((!isUpsideDown && prevVy > 5.0f) || (isUpsideDown && prevVy < -5.0f)) {
            setYVelocity(static_cast<double>(prevVy));
        }
        if (isPlatformer && std::abs(slopeAngleRadians * kRadToDeg) > 40.0f &&
            prevVy < -5.0f && platformerXVelocity > 0.0) {
            platformerXVelocity *= 0.5;
        }
    } else {
        if (!isUpsideDown && yVelocity > 0.0) {
            setYVelocity(0.0);
        } else if (isUpsideDown && yVelocity < 0.0) {
            setYVelocity(0.0);
        }
        isOnGround = false;
        touchingGround = false;
    }

    currentSlopeYVelocity = static_cast<double>(slopeVertSpeed);
    float angleFactor = std::min(1.1f, 0.8f / angle);
    float sv = angleFactor * slopeVertSpeed * 1.4f;
    if (isDownhill) {
        sv = -sv;
    }
    slopeVelocity = static_cast<float>(dir) * sv;
    if (isFlyingMode() || isBall()) {
        slopeVelocity *= 0.75f;
    }
}

void Player::postCollision(float /*physDt*/) {
    // Core slope exit & launch boost from PlayerObject::postCollision (0x1404eb830)
    if (isOnSlope && currentSlope != nullptr && !slopeResnapped) {
        isOnIce = currentSlope->isIceBlock;
    }

    if (wasOnSlope && !isOnSlope) {
        slopeEndTime = totalTime;

        bool canLaunch = false;
        if (!isUpsideDown) {
            if ((slopeVelocity < 0.0f && yVelocity > static_cast<double>(slopeVelocity) && isCurrentSlopeTop) ||
                (slopeVelocity > 0.0f && yVelocity < static_cast<double>(slopeVelocity) && !isCurrentSlopeTop)) {
                canLaunch = true;
            }
        } else {
            if ((slopeVelocity < 0.0f && yVelocity > static_cast<double>(slopeVelocity) && isCurrentSlopeTop) ||
                (slopeVelocity > 0.0f && yVelocity < static_cast<double>(slopeVelocity) && !isCurrentSlopeTop)) {
                canLaunch = true;
            }
        }

        bool isCubeLikeRising = isRising && !isFlyingMode() && !isBall();
        if (!isCubeLikeRising && canLaunch) {
            double dtSlope = totalTime - slopeStartTime;
            double ramp = 1.0;
            if (dtSlope < 0.10000000149011612) {
                ramp = std::max(0.4000000059604645, dtSlope * 10.0);
            }
            float launchVel = static_cast<float>(static_cast<double>(slopeVelocity) * ramp);
            float cosA = std::cos(slopeAngle);
            if (isPlatformer) {
                int sign = (launchVel < 0.0f) ? -1 : 1;
                launchVel = static_cast<float>(
                    std::abs(static_cast<double>(std::tan(slopeAngle)) * platformerXVelocity) *
                    1.100000023841858 * static_cast<double>(sign)
                );
            }

            bool velHigher = false;
            if ((!isUpsideDown && !(isCurrentSlopeTop && slopeIsDownhill)) ||
                (isUpsideDown && !isCurrentSlopeTop && slopeIsDownhill)) {
                velHigher = (static_cast<double>(launchVel) > yVelocity);
            } else {
                velHigher = (static_cast<double>(launchVel) < yVelocity);
            }

            bool platAllows = !isPlatformer ||
                ((holdingLeft || holdingRight) &&
                 std::abs(platformerXVelocity) >= static_cast<double>(cosA * 5.0f - 1.0f));

            if (velHigher && platAllows) {
                boostPlayer(launchVel);
            }
        } else {
            // Smoothly detach off a downhill slope
            bool goingDown = (!isUpsideDown) ? (slopeVelocity < 0.0f) : (slopeVelocity > 0.0f);
            if (goingDown && !isRising && !jumpBuffered && !stateRingJump &&
                isCurrentSlopeTop == isUpsideDown) {
                touchingGround = false;
                int dir = isUpsideDown ? -1 : 1;
                setYVelocity(static_cast<double>(dir) * -currentSlopeYVelocity);
                isOnGround = false;
            }
        }

        if (slopeSpeedBonus > 0.0 &&
            ((holdingLeft && lastSlideLeft) || (holdingRight && !lastSlideLeft))) {
            isSliding = false;
            slopeSpeedBonus = 0.0;
            isMoving = true;
        }

        currentSlopeYVelocity = 0.0;
        slopeVelocity = 0.0f;
        slopeRotation = 0.0;
        currentSlope = nullptr;
        collidingWithSlopeId = -1;
    }
}

void Player::startDashing(const GameObject& orb) {
    // Exact logic of PlayerObject::startDashing (0x1404f3b20)
    if (isDashing) {
        return;
    }
    isDashing = true;
    lastLandTime = 0.0;
    dashRing = &orb;
    dashStartTime = totalTime;

    float deg = orb.rotationDeg;
    if (orb.flipX) {
        deg += 180.0f;
    }
    float angle = std::fmod(-deg, 360.0f);
    if (angle > 180.0f)       angle -= 360.0f;
    else if (angle < -180.0f) angle += 360.0f;

    if (!isPlatformer) {
        float offset = isGoingLeft ? 180.0f : 0.0f;
        if (offset != 0.0f) {
            angle += offset;
            if (angle > 180.0f)       angle -= 360.0f;
            else if (angle < -180.0f) angle += 360.0f;
        }
        if (std::abs(angle) > 90.0f) {
            angle = (angle <= 0.0f ? -180.0f : 180.0f) - angle;
            if (angle > 180.0f)       angle -= 360.0f;
            else if (angle < -180.0f) angle += 360.0f;
        }
        angle = std::clamp(angle, -70.0f, 70.0f);
        if (offset != 0.0f) {
            angle -= offset;
            if (angle > 180.0f)       angle -= 360.0f;
            else if (angle < -180.0f) angle += 360.0f;
        }
    }

    float rad = angle * kDegToRad;
    float vx = std::cos(rad);
    float vy = std::sin(rad);

    if (!isPlatformer) {
        float absVx = std::max(1e-5f, std::abs(vx));
        dashY = static_cast<double>(vy / absVx);
        dashX = std::abs(dashY);
    } else {
        double dashSpeed = static_cast<double>(playerSpeed) * speedMultiplier;
        dashX = static_cast<double>(vx) * dashSpeed;
        dashY = static_cast<double>(vy) * dashSpeed;
        if (dashX < 0.0)      isGoingLeft = true;
        else if (dashX > 0.0) isGoingLeft = false;
    }
    dashAngle = static_cast<double>(angle);
}

void Player::stopDashing() {
    // Exact logic of PlayerObject::stopDashing (0x1404f4850)
    if (!isDashing) {
        return;
    }
    isDashing = false;
    lastLandTime = 0.0;
    if (isPlatformer && dashRing != nullptr) {
        double boost = static_cast<double>(dashRing->dashEndBoost);
        float vx = static_cast<float>(boost * dashX);
        float vy = static_cast<float>(boost * dashY);
        isAccelerating = true;
        yVelocity = static_cast<double>(vy);
        platformerXVelocity = static_cast<double>(vx);
        affectedByForces = true;
        if (dashRing->dashStopSlide) {
            isAccelerating = false;
            affectedByForces = false;
        }
    }
    dashRing = nullptr;
}

void Player::spiderTeleport(const std::vector<GameObject>& objects, float minBoundY, float maxBoundY, bool dynamic) {
    // Exact logic of PlayerObject::spiderTestJumpInternal (0x1404f25f0)
    pendingSpiderTeleport = false;
    if (isDead || isLocked) {
        return;
    }

    Rect pRect = outerRect();
    float hazardStripW = vehicleSize * 8.0f;

    // Build vertical sweep rect (local_198) and narrow hazard sweep rect (local_178)
    Rect sweep = pRect;
    if (!isUpsideDown) {
        sweep.y = pRect.y + (pRect.height - 2.0f);
        sweep.height = maxBoundY - sweep.y;
    } else {
        sweep.height = (pRect.y - minBoundY) + 2.0f;
        sweep.y = minBoundY;
    }

    Rect hazardSweep = sweep;
    hazardSweep.x = pRect.x + (pRect.width - hazardStripW) * 0.5f;
    hazardSweep.width = hazardStripW;

    Rect wideSolidSweep = sweep;
    wideSolidSweep.x = pRect.x;
    wideSolidSweep.width = pRect.width + 4.0f;

    if (!isPlatformer) {
        sweep.width = pRect.width * 0.5f + 1.0f;
        sweep.x = isGoingLeft
            ? (pRect.x - pRect.width * 0.5f - 1.0f)
            : (pRect.x + pRect.width * 0.5f);
    } else {
        sweep.x += 1.0f;
        sweep.width -= 2.0f;
    }

    auto collectSolids = [&](const Rect& r) {
        std::vector<const GameObject*> res;
        for (const auto& obj : objects) {
            if (obj.isDisabled() || obj.isPassable) {
                continue;
            }
            if (obj.type != ObjectType::Solid &&
                obj.type != ObjectType::Breakable &&
                obj.type != ObjectType::Slope) {
                continue;
            }
            if (r.intersects(obj.rect())) {
                res.push_back(&obj);
            }
        }
        std::sort(res.begin(), res.end(), [&](const GameObject* a, const GameObject* b) {
            if (!isUpsideDown) {
                return a->rect().minY() < b->rect().minY();
            }
            return a->rect().maxY() > b->rect().maxY();
        });
        return res;
    };

    std::vector<const GameObject*> hazards;
    for (const auto& obj : objects) {
        if (!obj.isDisabled() && obj.type == ObjectType::Hazard && hazardSweep.intersects(obj.broadphaseRect())) {
            hazards.push_back(&obj);
        }
    }
    std::sort(hazards.begin(), hazards.end(), [&](const GameObject* a, const GameObject* b) {
        if (!isUpsideDown) return a->position.y < b->position.y;
        return a->position.y > b->position.y;
    });

    bool usedWide = dynamic;
    auto solids = collectSolids(dynamic ? wideSolidSweep : sweep);
    if (solids.empty() && !hazards.empty() && !dynamic) {
        usedWide = true;
        solids = collectSolids(wideSolidSweep);
    }

    float targetY = 0.0f;
    bool hitHazardDirectly = false;

    if (solids.empty()) {
        if (!hazards.empty()) {
            hitHazardDirectly = true;
            targetY = hazards.front()->position.y;
        }
    } else {
        for (size_t i = 0; i < solids.size(); ++i) {
            const GameObject* s = solids[i];
            Rect sr = s->rect();
            float candY = !isUpsideDown
                ? (sr.minY() - pRect.height * 0.5f)
                : (sr.maxY() + pRect.height * 0.5f);

            bool isSlopeSurface = false;
            if (s->type == ObjectType::Slope && s->slopeIsTop() != isUpsideDown) {
                int dir = isUpsideDown ? -1 : 1;
                candY = static_cast<float>(s->slopeYPos(position.x)) - pRect.height * 0.5f * static_cast<float>(dir);
                isSlopeSurface = true;
            }

            // Ignore surfaces behind the player's current position (> 10u behind)
            bool behind = !isUpsideDown ? (candY < position.y - 10.0f) : (candY > position.y + 10.0f);
            if (behind) {
                continue;
            }

            // Check if landing at candY would clip inside another solid
            bool blocked = false;
            Rect testBox = pRect;
            testBox.y = candY - pRect.height * 0.5f;
            for (size_t j = 0; j < solids.size(); ++j) {
                if (i == j) continue;
                Rect other = solids[j]->rect();
                if (!isSlopeSurface) {
                    other.y += 2.0f;
                    other.height -= 4.0f;
                }
                if (other.intersects(testBox)) {
                    blocked = true;
                    break;
                }
            }
            if (!blocked) {
                targetY = candY;
                break;
            }
        }
    }

    if (targetY == 0.0f) {
        targetY = !isUpsideDown
            ? (maxBoundY - pRect.height * 0.5f)
            : (minBoundY + pRect.height * 0.5f);
    }

    // If a hazard sits strictly closer along the ray than the landing surface, stop on the hazard!
    if (!hitHazardDirectly && !hazards.empty()) {
        float hzY = hazards.front()->position.y;
        bool hazardCloser = !isUpsideDown ? (hzY < targetY) : (hzY > targetY);
        if (hazardCloser) {
            if (!usedWide) {
                spiderTeleport(objects, minBoundY, maxBoundY, true);
                return;
            }
            targetY = hzY;
        }
    }

    position.y = targetY;
    flipGravity(!isUpsideDown);
    setYVelocity(isUpsideDown ? 1.0 : -1.0);
    jumpBuffered = false;
    lastSpiderFlipTime = totalTime;
}

} // namespace gd

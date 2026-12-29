#include "gd/simulation.hpp"

#include <algorithm>
#include <cmath>

namespace gd {

namespace {

constexpr double kPi = 3.14159265358979323846;

double easeBounceOut(double t) {
    if (t < 1.0 / 2.75) {
        return 7.5625 * t * t;
    } else if (t < 2.0 / 2.75) {
        t -= 1.5 / 2.75;
        return 7.5625 * t * t + 0.75;
    } else if (t < 2.5 / 2.75) {
        t -= 2.25 / 2.75;
        return 7.5625 * t * t + 0.9375;
    } else {
        t -= 2.625 / 2.75;
        return 7.5625 * t * t + 0.984375;
    }
}

// Standard Cocos2d-x / Geometry Dash easing curve evaluation (t in [0, 1])
double evaluateEase(double t, EasingType type, float rate) {
    t = std::clamp(t, 0.0, 1.0);
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;

    double r = (rate > 0.0f) ? static_cast<double>(rate) : 2.0;

    switch (type) {
        case EasingType::None:
            return t;
        case EasingType::EaseIn:
            return std::pow(t, r);
        case EasingType::EaseOut:
            return 1.0 - std::pow(1.0 - t, r);
        case EasingType::EaseInOut: {
            double x = t * 2.0;
            if (x < 1.0) return 0.5 * std::pow(x, r);
            return 1.0 - 0.5 * std::pow(2.0 - x, r);
        }
        case EasingType::ElasticIn: {
            double p = 0.3;
            double s = p / 4.0;
            double u = t - 1.0;
            return -std::pow(2.0, 10.0 * u) * std::sin((u - s) * (2.0 * kPi) / p);
        }
        case EasingType::ElasticOut: {
            double p = 0.3;
            double s = p / 4.0;
            return std::pow(2.0, -10.0 * t) * std::sin((t - s) * (2.0 * kPi) / p) + 1.0;
        }
        case EasingType::ElasticInOut: {
            double p = 0.45;
            double s = p / 4.0;
            double u = t * 2.0 - 1.0;
            if (u < 0.0) {
                return -0.5 * std::pow(2.0, 10.0 * u) * std::sin((u - s) * (2.0 * kPi) / p);
            }
            return std::pow(2.0, -10.0 * u) * std::sin((u - s) * (2.0 * kPi) / p) * 0.5 + 1.0;
        }
        case EasingType::BounceOut:
            return easeBounceOut(t);
        case EasingType::BounceIn:
            return 1.0 - easeBounceOut(1.0 - t);
        case EasingType::BounceInOut:
            return (t < 0.5)
                ? (0.5 * (1.0 - easeBounceOut(1.0 - t * 2.0)))
                : (0.5 * easeBounceOut(t * 2.0 - 1.0) + 0.5);
        case EasingType::ExponentialIn:
            return std::pow(2.0, 10.0 * (t - 1.0));
        case EasingType::ExponentialOut:
            return 1.0 - std::pow(2.0, -10.0 * t);
        case EasingType::ExponentialInOut: {
            double x = t * 2.0;
            if (x < 1.0) return 0.5 * std::pow(2.0, 10.0 * (x - 1.0));
            return 0.5 * (2.0 - std::pow(2.0, -10.0 * (x - 1.0)));
        }
        case EasingType::SineIn:
            return 1.0 - std::cos(t * (kPi * 0.5));
        case EasingType::SineOut:
            return std::sin(t * (kPi * 0.5));
        case EasingType::SineInOut:
            return -0.5 * (std::cos(kPi * t) - 1.0);
        case EasingType::BackIn: {
            constexpr double c = 1.70158;
            return t * t * ((c + 1.0) * t - c);
        }
        case EasingType::BackOut: {
            constexpr double c = 1.70158;
            double u = t - 1.0;
            return u * u * ((c + 1.0) * u + c) + 1.0;
        }
        case EasingType::BackInOut: {
            constexpr double c = 1.70158 * 1.525;
            double x = t * 2.0;
            if (x < 1.0) return 0.5 * (x * x * ((c + 1.0) * x - c));
            x -= 2.0;
            return 0.5 * (x * x * ((c + 1.0) * x + c) + 2.0);
        }
    }
    return t;
}

} // namespace

Simulation::Simulation(Level level) : level_(std::move(level)) {
    reset();
}

void Simulation::reset() {
    objects_ = level_.objects;
    for (auto& obj : objects_) {
        obj.lastPosition = obj.position;
    }
    activeMoves_.clear();
    activeRotates_.clear();
    activeFollowPlayerY_.clear();
    pendingSpawns_.clear();
    triggeredIds_.clear();

    player_ = Player{};
    player2_ = Player{};
    player_.isPlatformer = level_.isPlatformer;
    player2_.isPlatformer = level_.isPlatformer;
    player_.setSpeed(level_.startSpeed);
    player2_.setSpeed(level_.startSpeed);

    isDualMode_ = false;
    playerDied_ = false;
    flyGroundActive_ = false;
    isFreeMode_ = false;
    minPortalY_ = kGroundTopY;
    maxPortalY_ = kGroundTopY + 300.0f;
    dualPortalY_ = kGroundTopY + 135.0f;

    activateModePortal(player_, level_.startMode, nullptr);
    if (level_.startMini) {
        player_.togglePlayerScale(true);
        player_.isOnGround = false;
        player_.touchingGround = false;
    }
    if (level_.startUpsideDown) {
        player_.isUpsideDown = true;
    }
    // In real GD (PlayLayer::resetLevel), the player always spawns at (0, 105) even in Mini mode
    player_.position = {0.0f, kGroundTopY + kPlayerBaseSize * 0.5f};
    player_.lastPosition = player_.position;
    player_.lastPlayerPos = player_.position;

    if (level_.startDual) {
        toggleDualMode(nullptr, true, player_);
    }

    nextInputIdx_ = 0;
    tickIndex_ = 0;
    totalTime_ = 0.0;
    extraDelta_ = 0.0;
    timeWarp_ = 1.0f;

    rebuildSpatialGrid();
}

void Simulation::rebuildSpatialGrid() {
    // Mirrors GJBaseGameLayer::m_nonEffectObjects (100x100u X/Y sections) + m_calcNonEffectObjects
    spatialGrid_.clear();
    groupObjects_.clear();
    dynamicIndices_.clear();
    movableTriggerIndices_.clear();
    xLineTriggerIndices_.clear();

    std::unordered_set<int> dynamicGroups;
    for (size_t i = 0; i < objects_.size(); ++i) {
        const auto& obj = objects_[i];
        for (int g : obj.groups) {
            if (g > 0) {
                groupObjects_[g].push_back(i);
            }
        }
        if (obj.type == ObjectType::MoveTrigger && obj.moveTrigger.targetGroupId > 0) {
            dynamicGroups.insert(obj.moveTrigger.targetGroupId);
        } else if (obj.type == ObjectType::RotateTrigger && obj.rotateTrigger.targetGroupId > 0) {
            dynamicGroups.insert(obj.rotateTrigger.targetGroupId);
        } else if (obj.type == ObjectType::FollowPlayerYTrigger && obj.followPlayerYTrigger.targetGroupId > 0) {
            dynamicGroups.insert(obj.followPlayerYTrigger.targetGroupId);
        }
    }

    for (size_t i = 0; i < objects_.size(); ++i) {
        const auto& obj = objects_[i];
        if (isTriggerType(obj.type)) {
            bool isDynamic = false;
            for (int g : obj.groups) {
                if (dynamicGroups.count(g) != 0) {
                    isDynamic = true;
                    break;
                }
            }
            if (!obj.touchTriggered && !obj.spawnTriggered) {
                xLineTriggerIndices_.push_back(i);
                if (isDynamic) {
                    movableTriggerIndices_.push_back(i);
                }
            } else if (obj.touchTriggered && !obj.spawnTriggered) {
                // Touch triggers participate in collision broadphase
                if (isDynamic) {
                    dynamicIndices_.push_back(i);
                } else {
                    Rect br = obj.broadphaseRect();
                    int minSx = static_cast<int>(std::floor(br.minX() * kSectionFactor));
                    int maxSx = static_cast<int>(std::floor(br.maxX() * kSectionFactor));
                    int minSy = static_cast<int>(std::floor(br.minY() * kSectionFactor));
                    int maxSy = static_cast<int>(std::floor(br.maxY() * kSectionFactor));
                    for (int sx = minSx; sx <= maxSx; ++sx) {
                        for (int sy = minSy; sy <= maxSy; ++sy) {
                            spatialGrid_[packCell(sx, sy)].push_back(i);
                        }
                    }
                }
            } else if (isDynamic) {
                movableTriggerIndices_.push_back(i);
            }
            continue;
        }

        bool isDynamic = false;
        for (int g : obj.groups) {
            if (dynamicGroups.count(g) != 0) {
                isDynamic = true;
                break;
            }
        }

        if (isDynamic) {
            dynamicIndices_.push_back(i);
        } else {
            Rect br = obj.broadphaseRect();
            int minSx = static_cast<int>(std::floor(br.minX() * kSectionFactor));
            int maxSx = static_cast<int>(std::floor(br.maxX() * kSectionFactor));
            int minSy = static_cast<int>(std::floor(br.minY() * kSectionFactor));
            int maxSy = static_cast<int>(std::floor(br.maxY() * kSectionFactor));
            for (int sx = minSx; sx <= maxSx; ++sx) {
                for (int sy = minSy; sy <= maxSy; ++sy) {
                    spatialGrid_[packCell(sx, sy)].push_back(i);
                }
            }
        }
    }

    queryStamps_.assign(objects_.size(), 0);
    currentQueryStamp_ = 0;
    nearbyScratch_.reserve(64);
    solidScratch_.reserve(32);
    hazardScratch_.reserve(32);
}

void Simulation::gatherNearbyObjects(const Rect& queryRect, std::vector<size_t>& outIndices) {
    outIndices.clear();
    ++currentQueryStamp_;
    if (currentQueryStamp_ == 0) {
        std::fill(queryStamps_.begin(), queryStamps_.end(), 0);
        currentQueryStamp_ = 1;
    }

    // Small 16u query padding ensures slope snaps & boundary-adjacent objects are never missed
    constexpr float kPad = 16.0f;
    Rect paddedQuery{
        queryRect.x - kPad,
        queryRect.y - kPad,
        queryRect.width + kPad * 2.0f,
        queryRect.height + kPad * 2.0f,
    };
    int minSx = static_cast<int>(std::floor(paddedQuery.minX() * kSectionFactor));
    int maxSx = static_cast<int>(std::floor(paddedQuery.maxX() * kSectionFactor));
    int minSy = static_cast<int>(std::floor(paddedQuery.minY() * kSectionFactor));
    int maxSy = static_cast<int>(std::floor(paddedQuery.maxY() * kSectionFactor));

    for (int sx = minSx; sx <= maxSx; ++sx) {
        for (int sy = minSy; sy <= maxSy; ++sy) {
            auto it = spatialGrid_.find(packCell(sx, sy));
            if (it == spatialGrid_.end()) {
                continue;
            }
            for (size_t idx : it->second) {
                if (objects_[idx].isDisabled()) {
                    continue;
                }
                if (queryStamps_[idx] != currentQueryStamp_) {
                    queryStamps_[idx] = currentQueryStamp_;
                    outIndices.push_back(idx);
                }
            }
        }
    }

    for (size_t idx : dynamicIndices_) {
        const auto& obj = objects_[idx];
        if (obj.isDisabled()) {
            continue;
        }
        // Fast AABB reject so levels with thousands of Move-grouped objects stay O(1) per tick
        if (!paddedQuery.intersects(obj.broadphaseRect())) {
            continue;
        }
        if (queryStamps_[idx] != currentQueryStamp_) {
            queryStamps_[idx] = currentQueryStamp_;
            outIndices.push_back(idx);
        }
    }

    // Preserve exact deterministic level-array order across candidate checks
    if (outIndices.size() > 1) {
        std::sort(outIndices.begin(), outIndices.end());
    }
}

bool Simulation::playerCircleCollision(const Player& p, const GameObject& obj) const {
    // Exact implementation of GJBaseGameLayer::playerCircleCollision (0x140318cd0)
    Rect pRect = p.outerRect();
    float r = obj.objectRadius;
    float cx = obj.position.x;
    float cy = obj.position.y;

    if (level_.fixRadiusCollision) {
        float dx = p.position.x - cx;
        float dy = p.position.y - cy;
        float sumR = pRect.width * 0.5f + r;
        return (dx * dx + dy * dy) <= (sumR * sumR);
    }

    // Pre-2.2 radius check: player rect contains circle center OR any corner within < radius
    if (cx >= pRect.minX() && cx <= pRect.maxX() &&
        cy >= pRect.minY() && cy <= pRect.maxY()) {
        return true;
    }
    float rSq = r * r;
    const Vec2 corners[4] = {
        {pRect.minX(), pRect.minY()},
        {pRect.maxX(), pRect.minY()},
        {pRect.maxX(), pRect.maxY()},
        {pRect.minX(), pRect.maxY()},
    };
    for (const Vec2& c : corners) {
        float dx = c.x - cx;
        float dy = c.y - cy;
        if (dx * dx + dy * dy < rSq) {
            return true;
        }
    }
    return false;
}

bool Simulation::playerIntersectsHazard(const Player& p, const GameObject& obj) const {
    if (obj.isDisabled()) {
        return false;
    }
    if (obj.objectRadius > 0.0f) {
        return playerCircleCollision(p, obj);
    }
    Rect pRect = p.outerRect();
    if (obj.useOrientedBox) {
        if (!pRect.intersects(obj.broadphaseRect())) {
            return false;
        }
        return obj.orientedBox().overlaps(p.orientedBox());
    }
    return pRect.intersects(obj.rect());
}

void Simulation::setInputs(std::vector<InputEvent> events) {
    std::stable_sort(events.begin(), events.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });
    inputs_ = std::move(events);
    nextInputIdx_ = 0;
}

double Simulation::getModifiedDelta(float dt) {
    // Exact implementation of GJBaseGameLayer::getModifiedDelta (0x140340630)
    float tw = std::min(timeWarp_, 1.0f);
    double accum = static_cast<double>(static_cast<float>(static_cast<double>(dt) + extraDelta_));
    float stepsF = std::roundf(static_cast<float>(accum / (static_cast<double>(tw) * kTickDt)));
    double modifiedDelta = static_cast<double>(static_cast<int>(stepsF)) * static_cast<double>(tw) * kTickDt;
    extraDelta_ = accum - modifiedDelta;
    return modifiedDelta;
}

void Simulation::handleButton(bool down, PlayerButton button, bool isPlayer1) {
    // Exact logic of GJBaseGameLayer::handleButton (0x14033c5b0)
    if (!level_.isPlatformer && (button == PlayerButton::Left || button == PlayerButton::Right)) {
        return;
    }

    bool twoPlayer = level_.twoPlayerMode;
    if (isPlayer1 || !twoPlayer) {
        if (down) player_.pushButton(button);
        else      player_.releaseButton(button);
    }

    if (isDualMode_ && (!isPlayer1 || !twoPlayer)) {
        if (down) player2_.pushButton(button);
        else      player2_.releaseButton(button);
    }
}

void Simulation::processInputsForTick(int tick) {
    while (nextInputIdx_ < inputs_.size() && inputs_[nextInputIdx_].tick <= tick) {
        const auto& ev = inputs_[nextInputIdx_++];
        handleButton(ev.isPush, ev.button, !ev.isPlayer2);
    }
}

void Simulation::applyGroupMove(int groupId, float dx, float dy) {
    if (groupId <= 0 || (dx == 0.0f && dy == 0.0f)) {
        return;
    }
    auto it = groupObjects_.find(groupId);
    if (it == groupObjects_.end()) {
        return;
    }
    for (size_t idx : it->second) {
        auto& obj = objects_[idx];
        obj.position.x += dx;
        obj.position.y += dy;
        dirtyLastPosIndices_.push_back(idx);

        // Carry player horizontally in platformer mode when standing on this moving solid/breakable
        if ((obj.type == ObjectType::Solid || obj.type == ObjectType::Breakable) && level_.isPlatformer) {
            if (player_.prevCollisionBottom == obj.id && player_.isOnGround) {
                player_.position.x += dx;
                player_.position.y += dy;
            }
            if (isDualMode_ && player2_.prevCollisionBottom == obj.id && player2_.isOnGround) {
                player2_.position.x += dx;
                player2_.position.y += dy;
            }
        }
    }
}

void Simulation::applyGroupRotate(int targetGroupId, int centerGroupId, float deltaDeg, bool lockObjectRotation) {
    if (targetGroupId <= 0 || std::abs(deltaDeg) < 1e-6f) {
        return;
    }
    auto tIt = groupObjects_.find(targetGroupId);
    if (tIt == groupObjects_.end()) {
        return;
    }

    const GameObject* centerObj = nullptr;
    if (centerGroupId > 0) {
        auto cIt = groupObjects_.find(centerGroupId);
        if (cIt != groupObjects_.end() && !cIt->second.empty()) {
            centerObj = &objects_[cIt->second.front()];
        }
    }

    // GD positive degrees are clockwise -> standard math (Y-up) angle is -deltaDeg
    constexpr float kDegToRad = 0.017453292519943295f;
    float rad = -deltaDeg * kDegToRad;
    float cosR = std::cos(rad);
    float sinR = std::sin(rad);

    for (size_t idx : tIt->second) {
        auto& obj = objects_[idx];
        if (centerObj != nullptr && obj.id != centerObj->id) {
            float rx = obj.position.x - centerObj->position.x;
            float ry = obj.position.y - centerObj->position.y;
            float newX = centerObj->position.x + rx * cosR - ry * sinR;
            float newY = centerObj->position.y + rx * sinR + ry * cosR;
            float dx = newX - obj.position.x;
            float dy = newY - obj.position.y;
            obj.position.x = newX;
            obj.position.y = newY;
            dirtyLastPosIndices_.push_back(idx);

            if ((obj.type == ObjectType::Solid || obj.type == ObjectType::Breakable) && level_.isPlatformer) {
                if (player_.prevCollisionBottom == obj.id && player_.isOnGround) {
                    player_.position.x += dx;
                    player_.position.y += dy;
                }
                if (isDualMode_ && player2_.prevCollisionBottom == obj.id && player2_.isOnGround) {
                    player2_.position.x += dx;
                    player2_.position.y += dy;
                }
            }
        }

        if (!lockObjectRotation) {
            obj.rotationDeg += deltaDeg;
            if (obj.objectRadius <= 0.0f && obj.type != ObjectType::Slope) {
                float rem90 = std::fmod(std::abs(obj.rotationDeg), 90.0f);
                obj.useOrientedBox = (rem90 > 0.01f && rem90 < 89.99f);
            }
        }
    }
}

void Simulation::activateTrigger(const GameObject& trigger) {
    if (trigger.isDisabled()) {
        return;
    }
    switch (trigger.type) {
        case ObjectType::MoveTrigger:
            triggerMoveCommand(trigger);
            break;
        case ObjectType::ToggleTrigger:
            triggerToggleCommand(trigger);
            break;
        case ObjectType::SpawnTrigger:
            triggerSpawnCommand(trigger);
            break;
        case ObjectType::RotateTrigger:
            triggerRotateCommand(trigger);
            break;
        case ObjectType::StopTrigger:
            triggerStopCommand(trigger);
            break;
        case ObjectType::FollowPlayerYTrigger:
            triggerFollowPlayerYCommand(trigger);
            break;
        case ObjectType::TimeWarpTrigger:
            timeWarp_ = std::clamp(trigger.timeWarpTrigger.timeMod, 0.1f, 2.0f);
            break;
        case ObjectType::ReverseTrigger:
            player_.isGoingLeft = !player_.isGoingLeft;
            if (isDualMode_) {
                player2_.isGoingLeft = !player2_.isGoingLeft;
            }
            break;
        default:
            break;
    }
}

void Simulation::triggerToggleCommand(const GameObject& trigger) {
    const auto& tt = trigger.toggleTrigger;
    if (tt.targetGroupId <= 0) {
        return;
    }
    auto it = groupObjects_.find(tt.targetGroupId);
    if (it == groupObjects_.end()) {
        return;
    }
    bool disable = !tt.activateGroup;
    for (size_t idx : it->second) {
        objects_[idx].isToggledOff = disable;
    }
}

void Simulation::triggerSpawnCommand(const GameObject& trigger) {
    const auto& st = trigger.spawnTrigger;
    if (st.targetGroupId <= 0) {
        return;
    }
    if (st.delay <= 0.0f) {
        executeSpawnGroup(st.targetGroupId, 0);
        return;
    }
    pendingSpawns_.push_back(PendingSpawnAction{
        st.targetGroupId,
        static_cast<double>(st.delay),
        trigger.groups,
    });
}

void Simulation::executeSpawnGroup(int groupId, int depth) {
    if (groupId <= 0 || depth > 16) {
        return;
    }
    auto it = groupObjects_.find(groupId);
    if (it == groupObjects_.end()) {
        return;
    }
    // Copy indices in case nested actions inspect triggers
    auto indices = it->second;
    for (size_t idx : indices) {
        const auto& obj = objects_[idx];
        if (!isTriggerType(obj.type) || !obj.spawnTriggered || obj.isDisabled()) {
            continue;
        }
        if (!obj.multiActivate && triggeredIds_.count(obj.id) != 0) {
            continue;
        }
        if (!obj.multiActivate) {
            triggeredIds_.insert(obj.id);
        }
        if (obj.type == ObjectType::SpawnTrigger && obj.spawnTrigger.delay <= 0.0f) {
            executeSpawnGroup(obj.spawnTrigger.targetGroupId, depth + 1);
        } else {
            activateTrigger(obj);
        }
    }
}

void Simulation::triggerRotateCommand(const GameObject& trigger) {
    const auto& rt = trigger.rotateTrigger;
    if (rt.targetGroupId <= 0) {
        return;
    }
    float totalDeg = rt.degrees + static_cast<float>(rt.times360) * 360.0f;
    if (rt.duration <= 0.0f) {
        applyGroupRotate(rt.targetGroupId, rt.centerGroupId, totalDeg, rt.lockObjectRotation);
        return;
    }

    ActiveRotateAction act;
    act.targetGroupId = rt.targetGroupId;
    act.centerGroupId = rt.centerGroupId;
    act.totalDegrees = totalDeg;
    act.duration = rt.duration;
    act.easing = rt.easing;
    act.easingRate = rt.easingRate;
    act.lockObjectRotation = rt.lockObjectRotation;
    act.sourceGroups = trigger.groups;
    activeRotates_.push_back(std::move(act));
}

void Simulation::triggerStopCommand(const GameObject& trigger) {
    int gid = trigger.stopTrigger.targetGroupId;
    if (gid <= 0) {
        return;
    }
    auto hasGroup = [gid](const std::vector<int>& gs) {
        return std::find(gs.begin(), gs.end(), gid) != gs.end();
    };
    activeMoves_.erase(
        std::remove_if(activeMoves_.begin(), activeMoves_.end(),
                       [&](const ActiveMoveAction& a) { return hasGroup(a.sourceGroups); }),
        activeMoves_.end()
    );
    activeRotates_.erase(
        std::remove_if(activeRotates_.begin(), activeRotates_.end(),
                       [&](const ActiveRotateAction& a) { return hasGroup(a.sourceGroups); }),
        activeRotates_.end()
    );
    activeFollowPlayerY_.erase(
        std::remove_if(activeFollowPlayerY_.begin(), activeFollowPlayerY_.end(),
                       [&](const ActiveFollowPlayerYAction& a) { return hasGroup(a.sourceGroups); }),
        activeFollowPlayerY_.end()
    );
    pendingSpawns_.erase(
        std::remove_if(pendingSpawns_.begin(), pendingSpawns_.end(),
                       [&](const PendingSpawnAction& s) { return hasGroup(s.sourceGroups); }),
        pendingSpawns_.end()
    );
}

void Simulation::triggerFollowPlayerYCommand(const GameObject& trigger) {
    const auto& fy = trigger.followPlayerYTrigger;
    if (fy.targetGroupId <= 0 || fy.duration <= 0.0f) {
        return;
    }
    ActiveFollowPlayerYAction act;
    act.targetGroupId = fy.targetGroupId;
    act.duration = fy.duration;
    act.speed = fy.speed;
    act.offset = fy.offset;
    act.maxSpeed = fy.maxSpeed;
    act.sourceGroups = trigger.groups;
    activeFollowPlayerY_.push_back(std::move(act));
}

void Simulation::triggerMoveCommand(const GameObject& trigger) {
    // Mirrors GJBaseGameLayer::triggerMoveCommand (0x1403264c0)
    const auto& mt = trigger.moveTrigger;
    if (mt.targetGroupId <= 0) {
        return;
    }

    float offX = mt.offsetX;
    float offY = mt.offsetY;

    // Target-mode Move Trigger: move targetGroupId to centerGroupId
    if (mt.useTarget && mt.centerGroupId > 0) {
        const GameObject* src = nullptr;
        const GameObject* dst = nullptr;
        if (auto it = groupObjects_.find(mt.targetGroupId); it != groupObjects_.end() && !it->second.empty()) {
            src = &objects_[it->second.front()];
        }
        if (auto it = groupObjects_.find(mt.centerGroupId); it != groupObjects_.end() && !it->second.empty()) {
            dst = &objects_[it->second.front()];
        }
        if (src && dst) {
            offX = dst->position.x - src->position.x;
            offY = dst->position.y - src->position.y;
            if (mt.targetMode == 1) offY = 0.0f;      // XOnly
            else if (mt.targetMode == 2) offX = 0.0f; // YOnly
        }
    }

    if (mt.duration <= 0.0f && !mt.lockToPlayerX && !mt.lockToPlayerY) {
        applyGroupMove(mt.targetGroupId, offX, offY);
        return;
    }

    ActiveMoveAction act;
    act.targetGroupId = mt.targetGroupId;
    act.offsetX = offX;
    act.offsetY = offY;
    act.duration = mt.duration;
    act.easing = mt.easing;
    act.easingRate = mt.easingRate;
    act.lockToPlayerX = mt.lockToPlayerX;
    act.lockToPlayerY = mt.lockToPlayerY;
    act.moveModX = mt.moveModX;
    act.moveModY = mt.moveModY;
    act.prevPlayerX = player_.position.x;
    act.prevPlayerY = player_.position.y;
    act.sourceGroups = trigger.groups;
    activeMoves_.push_back(std::move(act));
}

void Simulation::processTriggers(double stepDt) {
    // 1) Sync lastPosition only for objects that actually moved on the previous tick
    if (!dirtyLastPosIndices_.empty()) {
        for (size_t idx : dirtyLastPosIndices_) {
            objects_[idx].lastPosition = objects_[idx].position;
        }
        dirtyLastPosIndices_.clear();
    }

    // 2) Advance active Move & Rotate actions BEFORE firing newly crossed X-line triggers
    // (matches real GD tick timing where timed Move actions step starting on the next physics tick)
    for (auto& act : activeMoves_) {
        if (act.finished) {
            continue;
        }

        act.elapsed += stepDt;
        double dx = 0.0;
        double dy = 0.0;

        if (act.duration > 0.0f) {
            double progress = std::min(1.0, act.elapsed / static_cast<double>(act.duration));
            double eased = evaluateEase(progress, act.easing, act.easingRate);
            double dEase = eased - act.prevEased;
            act.prevEased = eased;

            if (!act.lockToPlayerX) {
                dx += static_cast<double>(act.offsetX) * dEase;
            }
            if (!act.lockToPlayerY) {
                dy += static_cast<double>(act.offsetY) * dEase;
            }
            if (progress >= 1.0) {
                act.finished = true;
            }
        } else {
            act.finished = true;
        }

        if (act.lockToPlayerX) {
            dx += static_cast<double>(player_.position.x - act.prevPlayerX) * static_cast<double>(act.moveModX);
        }
        if (act.lockToPlayerY) {
            dy += static_cast<double>(player_.position.y - act.prevPlayerY) * static_cast<double>(act.moveModY);
        }
        act.prevPlayerX = player_.position.x;
        act.prevPlayerY = player_.position.y;

        applyGroupMove(act.targetGroupId, static_cast<float>(dx), static_cast<float>(dy));
    }

    activeMoves_.erase(
        std::remove_if(activeMoves_.begin(), activeMoves_.end(),
                       [](const ActiveMoveAction& a) { return a.finished; }),
        activeMoves_.end()
    );

    for (auto& act : activeRotates_) {
        if (act.finished) {
            continue;
        }
        act.elapsed += stepDt;
        double progress = (act.duration > 0.0f)
            ? std::min(1.0, act.elapsed / static_cast<double>(act.duration))
            : 1.0;
        double eased = evaluateEase(progress, act.easing, act.easingRate);
        double dEase = eased - act.prevEased;
        act.prevEased = eased;

        float dDeg = static_cast<float>(static_cast<double>(act.totalDegrees) * dEase);
        applyGroupRotate(act.targetGroupId, act.centerGroupId, dDeg, act.lockObjectRotation);

        if (progress >= 1.0) {
            act.finished = true;
        }
    }

    activeRotates_.erase(
        std::remove_if(activeRotates_.begin(), activeRotates_.end(),
                       [](const ActiveRotateAction& a) { return a.finished; }),
        activeRotates_.end()
    );

    // Advance Follow Player Y actions (GJBaseGameLayer::processPlayerFollowActions, 0x140336a50)
    for (auto& act : activeFollowPlayerY_) {
        if (act.finished) {
            continue;
        }
        act.elapsed += stepDt;
        auto it = groupObjects_.find(act.targetGroupId);
        if (it != groupObjects_.end()) {
            double factor = std::clamp(stepDt * 60.0 * static_cast<double>(act.speed), 0.0, 1.0);
            float maxStep = static_cast<float>(stepDt * 60.0 * static_cast<double>(act.maxSpeed));
            float targetY = player_.position.y + static_cast<float>(act.offset);
            for (size_t idx : it->second) {
                auto& obj = objects_[idx];
                float dy = (targetY - obj.position.y) * static_cast<float>(factor);
                if (maxStep > 0.0f) {
                    dy = std::clamp(dy, -maxStep, maxStep);
                }
                if (dy != 0.0f) {
                    obj.position.y += dy;
                    dirtyLastPosIndices_.push_back(idx);
                }
            }
        }
        if (act.elapsed >= static_cast<double>(act.duration)) {
            act.finished = true;
        }
    }

    activeFollowPlayerY_.erase(
        std::remove_if(activeFollowPlayerY_.begin(), activeFollowPlayerY_.end(),
                       [](const ActiveFollowPlayerYAction& a) { return a.finished; }),
        activeFollowPlayerY_.end()
    );

    // 3) Advance delayed Spawn triggers
    if (!pendingSpawns_.empty()) {
        std::vector<int> readyGroups;
        for (auto& sp : pendingSpawns_) {
            sp.remainingDelay -= stepDt;
            if (sp.remainingDelay <= 1e-9) {
                readyGroups.push_back(sp.targetGroupId);
            }
        }
        pendingSpawns_.erase(
            std::remove_if(pendingSpawns_.begin(), pendingSpawns_.end(),
                           [](const PendingSpawnAction& s) { return s.remainingDelay <= 1e-9; }),
            pendingSpawns_.end()
        );
        for (int gid : readyGroups) {
            executeSpawnGroup(gid, 0);
        }
    }

    // 4) Fire X-line triggers when player1 crosses trigger.position.x (O(T))
    for (size_t idx : xLineTriggerIndices_) {
        const auto& obj = objects_[idx];
        if (obj.isDisabled()) {
            continue;
        }
        if (triggeredIds_.count(obj.id) != 0) {
            continue;
        }
        bool crossed = !player_.isGoingLeft
            ? (player_.position.x >= obj.position.x)
            : (player_.position.x <= obj.position.x && player_.lastPosition.x >= obj.position.x);
        if (crossed) {
            triggeredIds_.insert(obj.id);
            activateTrigger(obj);
        }
    }
}

void Simulation::updateDualGround(const GameObject* portal) {
    // Mirrors GJBaseGameLayer::updateDualGround (0x14031a4a0) + animateInDualGroundNew (0x14031a690)
    if (portal != nullptr) {
        isFreeMode_ = portal->freeModePortal;
    }

    float h1 = Player::groundHeightForMode(player_.mode);
    float modeH = h1;
    if (isDualMode_) {
        if (modeH == 240.0f) {
            modeH = 270.0f;
        }
        float h2 = Player::groundHeightForMode(player2_.mode);
        if (h2 == 240.0f) {
            h2 = 270.0f;
        }
        modeH = std::max(modeH, h2);
    }

    bool needsBounds = !isFreeMode_ && (player_.isBoundedMode() || isDualMode_);
    if (needsBounds) {
        float portalY = isDualMode_
            ? dualPortalY_
            : (portal ? portal->position.y : (kGroundTopY + modeH * 0.5f));
        float halfH = modeH * 0.5f;
        float minY = std::floor((portalY - halfH) / 30.0f) * 30.0f;
        minPortalY_ = std::max(kGroundTopY, minY);
        maxPortalY_ = minPortalY_ + modeH;
        flyGroundActive_ = true;
    } else {
        flyGroundActive_ = false;
    }
}

void Simulation::activateModePortal(Player& p, GameMode newMode, const GameObject* portal) {
    // Mirrors GJBaseGameLayer::playerWillSwitchMode (0x14031a210)
    p.setGameMode(newMode);
    updateDualGround(portal);

    if (isDualMode_ && !level_.twoPlayerMode && !level_.unlinkDualGravity) {
        Player& other = (&p == &player_) ? player2_ : player_;
        if (other.mode == newMode) {
            p.flipGravity(!other.isUpsideDown);
        }
    }
}

void Simulation::toggleDualMode(const GameObject* portal, bool dual, Player& triggeringPlayer) {
    // Exact logic of GJBaseGameLayer::toggleDualMode (0x14031de10)
    if (isDualMode_ == dual) {
        return;
    }

    isDualMode_ = dual;
    player_.isInDual = dual;
    player2_.isInDual = dual;

    if (dual) {
        player2_ = Player{};
        player2_.isInDual = true;
        player2_.copyAttributesFrom(player_);

        if (!level_.unlinkDualGravity) {
            player2_.flipGravity(!player_.isUpsideDown);
            player2_.setYVelocity(-player_.yVelocity);
        } else {
            player2_.flipGravity(player_.isUpsideDown);
            player2_.setYVelocity(player_.yVelocity);
        }

        player2_.isOnGround = false;
        player2_.touchingGround = false;

        if (level_.twoPlayerMode) {
            player2_.jumpBuffered = false;
            player2_.stateRingJump = false;
            player2_.touchedPad = true;
            if (player2_.isDashing) {
                player2_.stopDashing();
            }
        }

        dualPortalY_ = portal ? portal->position.y : (kGroundTopY + 135.0f);
        updateDualGround(portal);
    } else {
        if (&triggeringPlayer == &player2_) {
            player_.copyAttributesFrom(player2_);
            player_.isInDual = false;
        }
        player2_.releaseAllButtons();
        updateDualGround(portal);
    }
}

void Simulation::syncDualGravity(Player& flippedPlayer) {
    // Exact dual gravity linking from GJBaseGameLayer::flipGravity (0x140319e20)
    if (!isDualMode_ || level_.unlinkDualGravity || level_.twoPlayerMode) {
        return;
    }
    bool sameLinkedMode =
        (player_.isShip() == player2_.isShip()) &&
        (player_.isBall() == player2_.isBall()) &&
        (player_.isUfo() == player2_.isUfo()) &&
        (player_.isSpider() == player2_.isSpider()) &&
        (player_.isRobot() == player2_.isRobot()) &&
        (player_.isSwing() == player2_.isSwing());
    if (!sameLinkedMode) {
        return;
    }
    Player& other = (&flippedPlayer == &player_) ? player2_ : player_;
    other.flipGravity(!flippedPlayer.isUpsideDown);
}

void Simulation::flipGravityLinked(Player& p, bool flip) {
    if (p.isUpsideDown == flip) {
        return;
    }
    p.flipGravity(flip);
    syncDualGravity(p);
}

void Simulation::triggerPad(Player& p, const GameObject& pad) {
    if (!pad.multiActivate && p.activatedObjects.count(pad.id) != 0) {
        return;
    }

    if (pad.type == ObjectType::GravityPad) {
        bool targetUpsideDown = !pad.facingDown;
        if (p.isUpsideDown != targetUpsideDown) {
            if (!pad.multiActivate) {
                p.activatedObjects.insert(pad.id);
            }
            p.propellPlayer(0.8f);
            flipGravityLinked(p, targetUpsideDown);
            p.ringJumpedSincePress = true;
        }
        return;
    }

    if (!pad.multiActivate) {
        p.activatedObjects.insert(pad.id);
    }

    float bumpMod = 1.0f;
    if (pad.type == ObjectType::PinkJumpPad) {
        if (p.isShip())                       bumpMod = 0.35f;
        else if (p.isUfo())                   bumpMod = 0.4f;
        else if (p.isBall() || p.isSpider())  bumpMod = 0.7f;
        else                                  bumpMod = 0.65f;
    } else if (pad.type == ObjectType::RedJumpPad) {
        if (p.isShip()) {
            bumpMod = (p.vehicleSize >= 1.0f) ? 0.63f : 0.95f;
        } else if (p.isUfo()) {
            bumpMod = (p.vehicleSize >= 1.0f) ? 0.6f : 0.98f;
        } else {
            bumpMod = 1.25f;
        }
    }

    p.bumpPlayer(bumpMod, pad.type, &pad);
}

void Simulation::playerTouchedRing(Player& p, const GameObject& orb) {
    if (!orb.multiActivate && p.activatedObjects.count(orb.id) != 0) {
        return;
    }
    if (std::find(p.touchingRings.begin(), p.touchingRings.end(), &orb) ==
        p.touchingRings.end()) {
        p.touchingRings.push_back(&orb);
    }
    p.touchedRingsThisTick.insert(orb.id);

    if (!p.isFlyingMode() && !orb.claimTouch) {
        p.ringJump(orb);
        if (!p.pendingCustomRings.empty()) {
            auto customOrbs = std::move(p.pendingCustomRings);
            p.pendingCustomRings.clear();
            for (const GameObject* co : customOrbs) {
                triggerToggleCommand(*co);
            }
        }
    }
}

void Simulation::collisionCheckCandidates(Player& p, float physDt) {
    Rect pRect = p.outerRect();
    solidScratch_.clear();
    hazardScratch_.clear();

    for (size_t idx : nearbyScratch_) {
        GameObject& obj = objects_[idx];
        if (obj.isDisabled()) {
            continue;
        }
        if (obj.type == ObjectType::Solid || obj.type == ObjectType::Breakable) {
            solidScratch_.push_back(idx);
            continue;
        }
        if (obj.type == ObjectType::Hazard) {
            hazardScratch_.push_back(idx);
            continue;
        }
        if (isTriggerType(obj.type) && (!obj.touchTriggered || obj.spawnTriggered)) {
            continue;
        }
        if (!obj.multiActivate && !isOrbType(obj.type) &&
            obj.type != ObjectType::Slope &&
            p.activatedObjects.count(obj.id) != 0) {
            continue;
        }

        Rect testRect = obj.broadphaseRect();
        if (!pRect.intersects(testRect)) {
            continue;
        }
        if (obj.useOrientedBox && obj.type != ObjectType::Slope && obj.objectRadius <= 0.0f) {
            if (!obj.orientedBox().overlaps(p.orientedBox())) {
                continue;
            }
        }

        switch (obj.type) {
            case ObjectType::MoveTrigger:
            case ObjectType::ToggleTrigger:
            case ObjectType::SpawnTrigger:
            case ObjectType::RotateTrigger:
            case ObjectType::StopTrigger:
            case ObjectType::FollowPlayerYTrigger:
            case ObjectType::ReverseTrigger:
            case ObjectType::TimeWarpTrigger:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateTrigger(obj);
                break;

            case ObjectType::Slope:
                p.collidedWithSlope(physDt, obj, false);
                pRect = p.outerRect();
                break;

            case ObjectType::YellowJumpPad:
            case ObjectType::PinkJumpPad:
            case ObjectType::RedJumpPad:
            case ObjectType::GravityPad:
            case ObjectType::SpiderPad:
                triggerPad(p, obj);
                if (p.pendingSpiderTeleport) {
                    float spMin = hasPortalBounds() ? minPortalY_ : std::max(kGroundTopY, p.position.y - 3000.0f);
                    float spMax = hasPortalBounds() ? maxPortalY_ : std::min(level_.maxGameplayY, p.position.y + 3000.0f);
                    p.spiderTeleport(objects_, spMin, spMax);
                    pRect = p.outerRect();
                }
                break;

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
                playerTouchedRing(p, obj);
                if (p.pendingDualGravitySync) {
                    p.pendingDualGravitySync = false;
                    syncDualGravity(p);
                }
                if (p.pendingSpiderTeleport) {
                    float spMin = hasPortalBounds() ? minPortalY_ : std::max(kGroundTopY, p.position.y - 3000.0f);
                    float spMax = hasPortalBounds() ? maxPortalY_ : std::min(level_.maxGameplayY, p.position.y + 3000.0f);
                    p.spiderTeleport(objects_, spMin, spMax);
                    pRect = p.outerRect();
                }
                break;

            case ObjectType::InverseGravityPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                flipGravityLinked(p, true);
                break;
            case ObjectType::NormalGravityPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                flipGravityLinked(p, false);
                break;
            case ObjectType::GravityTogglePortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                flipGravityLinked(p, !p.isUpsideDown);
                break;

            case ObjectType::MiniSizePortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                p.togglePlayerScale(true);
                pRect = p.outerRect();
                break;
            case ObjectType::RegularSizePortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                p.togglePlayerScale(false);
                pRect = p.outerRect();
                break;

            case ObjectType::SpeedPortal:
                if (!obj.multiActivate) {
                    player_.activatedObjects.insert(obj.id);
                    player2_.activatedObjects.insert(obj.id);
                }
                player_.setSpeed(obj.portalSpeed);
                if (isDualMode_) {
                    player2_.setSpeed(obj.portalSpeed);
                }
                break;

            case ObjectType::DualPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                toggleDualMode(&obj, true, p);
                break;
            case ObjectType::SoloPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                toggleDualMode(&obj, false, p);
                return;

            case ObjectType::CubePortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Cube, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::ShipPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Ship, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::BallPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Ball, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::UfoPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Ufo, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::WavePortal:
                if (!level_.isPlatformer) {
                    if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                    activateModePortal(p, GameMode::Wave, &obj);
                    pRect = p.outerRect();
                }
                break;
            case ObjectType::RobotPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Robot, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::SpiderPortal:
                if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                activateModePortal(p, GameMode::Spider, &obj);
                pRect = p.outerRect();
                break;
            case ObjectType::SwingPortal:
                if (!level_.isPlatformer) {
                    if (!obj.multiActivate) p.activatedObjects.insert(obj.id);
                    activateModePortal(p, GameMode::Swing, &obj);
                    pRect = p.outerRect();
                }
                break;

            case ObjectType::DBlock:
                p.stateDartSlide = 2;
                break;
            case ObjectType::JBlock:
                p.stateNoAutoJump = 2;
                break;
            case ObjectType::SBlock:
                if (p.isDashing) {
                    p.stopDashing();
                    p.jumpBuffered = false;
                }
                break;
            case ObjectType::HBlock:
                p.stateHitHead = 2;
                break;

            default:
                break;
        }

        if (p.isDead) {
            return;
        }
    }
}

bool Simulation::checkCollisions(Player& p, float physDt) {
    p.wasOnSlope = p.isOnSlope;
    p.isOnSlope = false;
    p.wasTouchingGround = p.touchingGround;

    if (level_.isPlatformer && p.position.x < -30.0f) {
        p.platformerXVelocity = 0.0;
        p.position.x = -30.0f;
    }

    float miniOffset = 0.0f;
    if (p.vehicleSize != 1.0f) {
        miniOffset = (1.0f - p.vehicleSize) * p.baseSize * 0.5f;
    }
    float halfSize = p.baseSize * 0.5f;
    float groundCenterY = (halfSize + kGroundTopY) - miniOffset;

    if (hasPortalBounds()) {
        float topCenterY = (maxPortalY_ - halfSize) + miniOffset;
        float botCenterY = (minPortalY_ + halfSize) - miniOffset;
        bool isCubeOrRobot = (p.mode == GameMode::Cube || p.mode == GameMode::Robot);

        if (p.position.y > topCenterY) {
            if (isCubeOrRobot && !p.isUpsideDown && p.stateHitHead < 1) {
                bool grace = (p.lastFlipTime != 0.0 && (p.totalTime - p.lastFlipTime) < 0.20000000298023224) ||
                             (p.gameModeChangedTime != 0.0 && (p.totalTime - p.gameModeChangedTime) < 0.20000000298023224);
                if (!grace) {
                    p.isDead = true;
                    return true;
                }
                p.position.y = topCenterY;
                p.yVelocity = 0.0;
                p.touchingGround = false;
                p.isOnGround = false;
            } else {
                p.position.y = topCenterY;
                if (p.yVelocity > 0.0 || p.isWave()) {
                    p.hitGround(nullptr, !p.isUpsideDown);
                }
            }
            p.wasOnSlope = false;
        } else if (p.position.y < botCenterY) {
            if (isCubeOrRobot && p.isUpsideDown && p.stateHitHead < 1) {
                bool grace = (p.lastFlipTime != 0.0 && (p.totalTime - p.lastFlipTime) < 0.20000000298023224) ||
                             (p.gameModeChangedTime != 0.0 && (p.totalTime - p.gameModeChangedTime) < 0.20000000298023224);
                if (!grace) {
                    p.isDead = true;
                    return true;
                }
                p.position.y = botCenterY;
                p.yVelocity = 0.0;
                p.touchingGround = false;
                p.isOnGround = false;
            } else {
                p.position.y = botCenterY;
                if ((!p.isShip() && !p.isSwing()) || p.yVelocity < 0.0 || p.isWave()) {
                    p.hitGround(nullptr, p.isUpsideDown);
                }
            }
            p.wasOnSlope = false;
        }
    } else if (p.position.y < groundCenterY) {
        if (!p.isUpsideDown) {
            if (!p.isRising) {
                p.position.y = groundCenterY;
                p.hitGround(nullptr, false);
            }
        } else {
            p.isDead = true;
            return true;
        }
    } else if (p.position.y > miniOffset + level_.maxGameplayY) {
        p.isDead = true;
        return true;
    }

    // 1) Gather spatial-grid + dynamic candidates and process non-solids (slopes, pads, orbs, portals)
    float preY = p.position.y;
    gatherNearbyObjects(p.outerRect(), nearbyScratch_);
    collisionCheckCandidates(p, physDt);
    if (p.isDead) {
        return true;
    }

    // If a Spider pad/orb teleported the player to a distant Y, refresh nearby solids/hazards at destination
    if (std::abs(p.position.y - preY) > 16.0f) {
        gatherNearbyObjects(p.outerRect(), nearbyScratch_);
        solidScratch_.clear();
        hazardScratch_.clear();
        for (size_t idx : nearbyScratch_) {
            const auto& obj = objects_[idx];
            if (obj.isDisabled()) continue;
            if (obj.type == ObjectType::Solid || obj.type == ObjectType::Breakable) {
                solidScratch_.push_back(idx);
            } else if (obj.type == ObjectType::Hazard) {
                hazardScratch_.push_back(idx);
            }
        }
    }

    // 2) Solid & Breakable objects (m_solidCollisionObjects — GD iterates in REVERSE order, 0x14031b890)
    for (size_t i = solidScratch_.size(); i-- > 0;) {
        p.collidedWithSolid(physDt, objects_[solidScratch_[i]]);
        if (p.isDead) {
            return true;
        }
    }

    // 3) Hazard objects (m_hazardCollisionObjects: AABB, OBB2D SAT, or playerCircleCollision)
    for (size_t idx : hazardScratch_) {
        if (playerIntersectsHazard(p, objects_[idx])) {
            p.isDead = true;
            return true;
        }
    }

    // 4) Post-collision
    p.postCollision(physDt);
    return p.isDead;
}

void Simulation::stepTick() {
    float tw = std::clamp(timeWarp_, 0.1f, 2.0f);
    double stepDt = static_cast<double>(tw) * kTickDt;
    double physDt = stepDt * 60.0; // 0.25 at timeWarp == 1.0

    totalTime_ += stepDt;
    player_.totalTime = totalTime_;
    player2_.totalTime = totalTime_;

    auto resolvePending = [&](Player& p) {
        if (p.pendingDualGravitySync) {
            p.pendingDualGravitySync = false;
            syncDualGravity(p);
        }
        if (!p.pendingCustomRings.empty()) {
            auto customOrbs = std::move(p.pendingCustomRings);
            p.pendingCustomRings.clear();
            for (const GameObject* co : customOrbs) {
                triggerToggleCommand(*co);
            }
        }
        if (p.pendingSpiderTeleport) {
            float spMin = hasPortalBounds() ? minPortalY_ : std::max(kGroundTopY, p.position.y - 3000.0f);
            float spMax = hasPortalBounds() ? maxPortalY_ : std::min(level_.maxGameplayY, p.position.y + 3000.0f);
            p.spiderTeleport(objects_, spMin, spMax);
        }
    };

    // 1) Process queued inputs (GJBaseGameLayer::processCommands)
    if (!playerDied_) {
        processInputsForTick(tickIndex_);
        resolvePending(player_);
        if (isDualMode_) {
            resolvePending(player2_);
        }
    }

    // 2) Reset per-tick rings & collision logs
    auto resetLogs = [](Player& p) {
        p.resetTouchedRings();
        p.prevCollisionBottom = p.lastCollisionBottom;
        p.prevCollisionTop = p.lastCollisionTop;
        p.lastCollisionBottom = -1;
        p.lastCollisionTop = -1;
    };
    resetLogs(player_);
    if (isDualMode_) {
        resetLogs(player2_);
    }

    // 3) Process Triggers BEFORE player movement (GJBaseGameLayer::update line 445)
    if (!playerDied_) {
        processTriggers(stepDt);
    }

    bool wasDual = isDualMode_;

    // 4) Player 1 physics integration + collision check
    if (!playerDied_) {
        player_.update(static_cast<float>(physDt));
        resolvePending(player_);
        if (checkCollisions(player_, static_cast<float>(physDt))) {
            playerDied_ = true;
            player_.isDead = true;
        }
    }

    // 5) Player 2 physics integration + collision check
    if (!playerDied_ && wasDual && isDualMode_) {
        player2_.update(static_cast<float>(physDt));
        resolvePending(player2_);
        if (checkCollisions(player2_, static_cast<float>(physDt))) {
            playerDied_ = true;
            player_.isDead = true;
            player2_.isDead = true;
        }
    }

    // 6) Player rotation update & lastPlayerPos snapshot (GJBaseGameLayer::update lines 533-550)
    if (!playerDied_) {
        player_.updateRotation(static_cast<float>(physDt));
        if (isDualMode_) {
            player2_.updateRotation(static_cast<float>(physDt));
        }
        player_.lastPlayerPos = player_.position;
        if (isDualMode_) {
            player2_.lastPlayerPos = player2_.position;
        }
    }

    ++tickIndex_;
}

int Simulation::update(float dt) {
    double modifiedDelta = getModifiedDelta(dt);
    if (modifiedDelta <= 0.0) {
        return 0;
    }

    float tw = std::min(timeWarp_, 1.0f);
    int nSteps = std::max(
        1,
        static_cast<int>(std::roundf(static_cast<float>((modifiedDelta * 60.0 / static_cast<double>(tw)) * 4.0)))
    );

    for (int i = 0; i < nSteps; ++i) {
        stepTick();
    }
    return nSteps;
}

void Simulation::runTicks(int count, std::vector<TickSnapshot>* trace) {
    for (int i = 0; i < count; ++i) {
        stepTick();
        if (trace) {
            trace->push_back(TickSnapshot{
                tickIndex_,
                totalTime_,
                player_.position.x,
                player_.position.y,
                player_.isPlatformer
                    ? player_.platformerXVelocity
                    : static_cast<double>(player_.playerSpeed) * player_.speedMultiplier,
                player_.yVelocity,
                player_.isOnGround,
                player_.isOnSlope,
                player_.isUpsideDown,
                playerDied_,
                isDualMode_,
                player2_.position.x,
                player2_.position.y,
                player2_.yVelocity,
                player2_.isUpsideDown,
            });
        }
        if (playerDied_) {
            break;
        }
    }
}

SimulationState Simulation::captureState() const {
    auto ptrToIndex = [&](const GameObject* ptr) -> int {
        if (!ptr || objects_.empty()) return -1;
        const GameObject* base = objects_.data();
        if (ptr >= base && ptr < base + objects_.size()) {
            return static_cast<int>(ptr - base);
        }
        return -1;
    };

    SimulationState st;
    st.player1 = player_;
    st.player2 = player2_;
    st.p1CurrentSlopeIdx = ptrToIndex(player_.currentSlope);
    st.p1DashRingIdx = ptrToIndex(player_.dashRing);
    st.p1SnappedObjIdx = ptrToIndex(player_.objectSnappedTo);
    st.p1TouchingRingIndices.reserve(player_.touchingRings.size());
    for (const GameObject* r : player_.touchingRings) {
        int idx = ptrToIndex(r);
        if (idx >= 0) st.p1TouchingRingIndices.push_back(idx);
    }
    st.p2CurrentSlopeIdx = ptrToIndex(player2_.currentSlope);
    st.p2DashRingIdx = ptrToIndex(player2_.dashRing);
    st.p2SnappedObjIdx = ptrToIndex(player2_.objectSnappedTo);
    st.p2TouchingRingIndices.reserve(player2_.touchingRings.size());
    for (const GameObject* r : player2_.touchingRings) {
        int idx = ptrToIndex(r);
        if (idx >= 0) st.p2TouchingRingIndices.push_back(idx);
    }

    st.isDualMode = isDualMode_;
    st.playerDied = playerDied_;
    st.nextInputIdx = nextInputIdx_;
    st.tickIndex = tickIndex_;
    st.totalTime = totalTime_;
    st.extraDelta = extraDelta_;
    st.timeWarp = timeWarp_;
    st.flyGroundActive = flyGroundActive_;
    st.isFreeMode = isFreeMode_;
    st.minPortalY = minPortalY_;
    st.maxPortalY = maxPortalY_;
    st.dualPortalY = dualPortalY_;

    st.activeMoves = activeMoves_;
    st.activeRotates = activeRotates_;
    st.activeFollowPlayerY = activeFollowPlayerY_;
    st.pendingSpawns = pendingSpawns_;
    st.triggeredIds = triggeredIds_;

    st.dynamicObjects.reserve(dynamicIndices_.size() + movableTriggerIndices_.size());
    for (size_t idx : dynamicIndices_) {
        const auto& o = objects_[idx];
        st.dynamicObjects.push_back(DynamicObjectState{
            idx, o.position, o.lastPosition, o.rotationDeg, o.useOrientedBox
        });
    }
    for (size_t idx : movableTriggerIndices_) {
        const auto& o = objects_[idx];
        st.dynamicObjects.push_back(DynamicObjectState{
            idx, o.position, o.lastPosition, o.rotationDeg, o.useOrientedBox
        });
    }
    st.dirtyLastPosIndices = dirtyLastPosIndices_;

    for (size_t i = 0; i < objects_.size(); ++i) {
        if (objects_[i].isBroken) st.brokenIndices.push_back(i);
        if (objects_[i].isToggledOff) st.toggledOffIndices.push_back(i);
    }
    return st;
}

void Simulation::restoreState(const SimulationState& st) {
    auto indexToPtr = [&](int idx) -> const GameObject* {
        if (idx < 0 || static_cast<size_t>(idx) >= objects_.size()) return nullptr;
        return &objects_[static_cast<size_t>(idx)];
    };

    player_ = st.player1;
    player2_ = st.player2;
    player_.currentSlope = indexToPtr(st.p1CurrentSlopeIdx);
    player_.dashRing = indexToPtr(st.p1DashRingIdx);
    player_.objectSnappedTo = indexToPtr(st.p1SnappedObjIdx);
    player_.touchingRings.clear();
    player_.touchingRings.reserve(st.p1TouchingRingIndices.size());
    for (int idx : st.p1TouchingRingIndices) {
        if (const auto* p = indexToPtr(idx)) player_.touchingRings.push_back(p);
    }
    player2_.currentSlope = indexToPtr(st.p2CurrentSlopeIdx);
    player2_.dashRing = indexToPtr(st.p2DashRingIdx);
    player2_.objectSnappedTo = indexToPtr(st.p2SnappedObjIdx);
    player2_.touchingRings.clear();
    player2_.touchingRings.reserve(st.p2TouchingRingIndices.size());
    for (int idx : st.p2TouchingRingIndices) {
        if (const auto* p = indexToPtr(idx)) player2_.touchingRings.push_back(p);
    }

    isDualMode_ = st.isDualMode;
    playerDied_ = st.playerDied;
    nextInputIdx_ = st.nextInputIdx;
    tickIndex_ = st.tickIndex;
    totalTime_ = st.totalTime;
    extraDelta_ = st.extraDelta;
    timeWarp_ = st.timeWarp;
    flyGroundActive_ = st.flyGroundActive;
    isFreeMode_ = st.isFreeMode;
    minPortalY_ = st.minPortalY;
    maxPortalY_ = st.maxPortalY;
    dualPortalY_ = st.dualPortalY;

    activeMoves_ = st.activeMoves;
    activeRotates_ = st.activeRotates;
    activeFollowPlayerY_ = st.activeFollowPlayerY;
    pendingSpawns_ = st.pendingSpawns;
    triggeredIds_ = st.triggeredIds;
    dirtyLastPosIndices_ = st.dirtyLastPosIndices;

    for (const auto& d : st.dynamicObjects) {
        auto& o = objects_[d.index];
        o.position = d.position;
        o.lastPosition = d.lastPosition;
        o.rotationDeg = d.rotationDeg;
        o.useOrientedBox = d.useOrientedBox;
    }

    for (auto& o : objects_) {
        o.isBroken = false;
        o.isToggledOff = false;
    }
    for (size_t idx : st.brokenIndices) {
        objects_[idx].isBroken = true;
    }
    for (size_t idx : st.toggledOffIndices) {
        objects_[idx].isToggledOff = true;
    }
}

} // namespace gd

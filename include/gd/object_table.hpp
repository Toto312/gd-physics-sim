#pragma once

#include "gd/types.hpp"

namespace gd {

struct ObjectSpec {
    bool recognized = false;
    ObjectType type = ObjectType::Solid;
    float width = 30.0f;
    float height = 30.0f;
    float boxOffsetX = 0.0f;   // Local m_customBoxOffset.x (e.g., ±5.0 for side-offset spikes)
    float boxOffsetY = 0.0f;   // Local m_customBoxOffset.y
    Speed portalSpeed = Speed::Normal;
    bool isSlope = false;
    bool slopeHazard = false;
    float objectRadius = 0.0f; // > 0 for circular hazards (sawblades, spikeballs, fireballs)
};

// Exact GD 2.2091 Object ID lookup auto-generated from GeometryDash.exe
// (GameObject::customSetup 0x14028e020, EnhancedGameObject::customSetup 0x1402a1f80,
//  and GameObject::setupSpriteSize 0x1402a0640).
// Covers all 4,540 GD 2.2091 Object IDs in O(1) array lookup.
ObjectSpec lookupObjectSpec(int gdId);

} // namespace gd

#!/usr/bin/env python3
"""
Auto-generates src/object_table.cpp directly from GeometryDash.exe (2.2091)
decompiled data extracted via GhidraMCP:
  - GameObject::customSetup (0x14028e020) + jump table DAT_140291cb4 (IDs 5..4540)
  - EnhancedGameObject::customSetup (0x1402a1f80) (exact sawblade radii & deco gears)
  - GameObject::setupSpriteSize (0x1402a0640) + UINT_1402a0f8c (exact base width/height)
  - GameObject::createWithKey (0x140288930) & GameObject::isTrigger (0x14029f1e0)
"""

import json
import re
from pathlib import Path

SCRATCH = Path("/home/toto/.gemini/antigravity-cli/brain/0d0991c0-6249-44c7-a8e1-3212b6b78557")
STEPS = SCRATCH / ".system_generated/steps"
OUT_CPP = Path("/home/toto/gd-physics-sim/src/object_table.cpp")

MAX_ID = 4540

# 1. Load GameObject::customSetup switch table (IDs 5..4540)
with open(STEPS / "632/output.txt") as f:
    custom_setup_table = json.load(f)["data"]

# 2. Exact GameObject::setupSpriteSize table for IDs 1..471 (0x1402a0f8c)
SIZE_CASE_TABLE = {
    0:  (30.0, 30.0),
    1:  (30.0, 27.0),
    2:  (25.0, 75.0),
    3:  (34.0, 86.0),
    4:  (37.0, 23.0),
    5:  (25.0, 4.0),
    6:  (30.0, 14.0),
    7:  (44.0, 92.0),
    8:  (20.0, 20.0),
    9:  (30.0, 18.0),
    10: (30.0, 16.0),
    11: (15.0, 15.0),
    12: (25.0, 6.0),
    13: (44.0, 85.0),
    14: (60.0, 60.0),
    15: (40.0, 40.0),
    16: (31.0, 90.0),
    17: (20.0, 19.0),
    18: (47.0, 50.0),
    19: (25.0, 5.0),
    20: (30.0, 21.0),
    21: (14.0, 21.0),
    22: (43.0, 43.0),
    23: (60.0, 53.0),
    24: (10.0, 40.0),
    25: (61.0, 61.0),
    26: (42.0, 42.0),
    27: (21.0, 21.0),
    28: (15.0, 8.0),
    29: (22.0, 21.0),
    30: (35.0, 44.0),
    31: (33.0, 56.0),
    32: (51.0, 56.0),
    33: (65.0, 56.0),
    34: (30.0, 17.0),
    35: (41.0, 91.0),
    36: (60.0, 30.0),
    37: (22.0, 22.0),
    38: (43.0, 22.0),
    39: (30.0, 15.0),
    40: (30.0, 10.0),
    41: (13.0, 12.0),
    42: (55.0, 63.0),
    43: (30.0, 13.0),
    44: (30.0, 11.0),
    45: (26.0, 18.0),
    46: (30.0, 1.5),
}

UINT_1402a0f8c = [
    0,0,0,0,47,0,0,0,1,2,2,3,3,47,47,47,47,47,47,47,47,0,0,0,0,0,0,0,0,0,0,0,0,4,5,0,47,47,6,6,
    47,47,47,47,7,7,3,47,47,47,47,47,47,47,8,0,0,0,0,47,9,10,0,11,10,10,12,10,0,0,0,0,47,0,0,0,0,
    0,47,47,0,0,0,0,47,47,47,13,14,0,0,0,0,0,0,0,47,15,16,47,16,47,17,47,0,47,47,47,47,47,3,47,47,
    47,47,0,0,0,0,47,0,0,47,47,47,47,47,47,47,47,47,47,47,47,18,47,47,47,47,19,0,15,0,0,17,0,6,47,
    47,47,47,47,47,47,47,47,47,47,47,0,0,0,0,47,0,0,0,0,0,20,20,20,0,20,0,21,0,10,8,47,47,47,22,23,
    24,22,25,26,47,47,47,20,47,27,11,28,29,47,47,30,31,32,33,28,6,11,0,0,0,0,47,0,0,47,6,0,6,17,28,
    11,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,9,34,47,47,0,0,0,0,47,0,0,
    0,0,0,0,0,47,0,0,47,0,0,0,47,0,0,0,0,0,0,47,0,0,47,47,47,47,47,47,47,47,47,47,35,35,47,0,47,36,
    47,47,0,36,47,47,47,0,47,36,47,47,47,0,47,36,47,0,47,36,47,47,47,0,47,36,47,47,47,0,47,36,47,47,
    0,36,37,38,47,0,47,36,47,47,47,0,47,36,47,47,47,0,47,36,47,47,47,0,47,36,47,0,47,36,47,47,47,47,
    47,47,47,0,36,39,0,36,40,6,6,0,36,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,41,
    47,47,47,47,22,42,22,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,43,44,47,47,
    47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,9,45,47,47,47,47,47,47,47,47,47,
    47,41,41,47,47,47,47,47,47,47,0,46,0,0,0
]

# Explicit setupSpriteSize overrides for IDs >= 472 (from setupSpriteSize.c)
SIZE_OVERRIDES = {
    0x1db: (30.0, 1.5),
    0x1e4: (60.0, 30.0), 0x1ed: (60.0, 30.0), 0x28c: (60.0, 30.0),
    0x29a: (60.0, 30.0), 0x2a2: (60.0, 30.0), 0x2c6: (60.0, 30.0),
    0x2c8: (60.0, 30.0), 0x2d7: (60.0, 30.0), 0x2d9: (60.0, 30.0),
    0x294: (34.0, 86.0),
    0x295: (15.0, 15.0),
    0x296: (30.0, 15.0), 0x297: (30.0, 15.0), 0x298: (30.0, 15.0), 0x29b: (30.0, 15.0),
    0x2a3: (41.0, 41.0), 0x2a4: (52.0, 53.0), 0x2a5: (39.0, 39.0),
    0x2a6: (40.0, 41.0), 0x2a7: (52.0, 54.0), 0x2a8: (36.0, 36.0),
    0x2d0: (8.0, 8.0),
    0x2e4: (43.0, 43.0), 0x2e5: (61.0, 61.0), 0x2e6: (42.0, 42.0),
    0x2e9: (34.0, 86.0), 0x2eb: (25.0, 90.0), 0x300: (15.0, 13.0),
    0x377: (60.0, 30.0), 0x396: (48.0, 48.0), 0x397: (25.0, 6.0), 0x3df: (8.0, 8.0),
    0x482: (15.0, 1.5),
    0x483: (15.0, 15.0), 0x484: (15.0, 15.0), 0x485: (15.0, 15.0), 0x4b8: (15.0, 15.0),
    0x4b2: (30.0, 3.0), 0x4c4: (30.0, 6.0), 0x4cb: (30.0, 7.0),
    0x4ec: (30.0, 1.5), 0x4ee: (30.0, 3.0), 0x4f0: (30.0, 6.0),
    0x4fb: (25.0, 20.0), 0x52f: (8.0, 8.0), 0x530: (8.0, 15.0), 0x531: (40.0, 40.0),
    0x533: (34.0, 86.0), 0x534: (29.0, 7.0), 0x536: (69.0, 56.0),
    0x53b: (60.0, 30.0), 0x53e: (60.0, 30.0), 0x541: (60.0, 30.0),
    0x53c: (27.0, 2.0), 0x53f: (25.0, 3.0),
    0x619: (30.0, 10.0), 0x6ba: (30.0, 10.0),
    0x61a: (30.0, 2.0), 0x61b: (15.0, 2.0),
    0x61c: (12.0, 12.0), 0x61e: (12.0, 12.0), 0x61d: (17.0, 17.0),
    0x61f: (15.0, 10.0), 0x620: (62.0, 32.0), 0x621: (32.0, 32.0), 0x654: (32.0, 32.0),
    0x62e: (27.0, 26.0), 0x62f: (31.0, 23.0),
    0x630: (8.0, 8.0), 0x6c3: (8.0, 8.0), 0x6c5: (8.0, 8.0),
    0x633: (25.0, 20.0), 0x635: (25.0, 20.0), 0x63e: (25.0, 20.0), 0x64e: (25.0, 20.0),
    0x653: (49.0, 39.0),
    0x6a5: (20.0, 28.0), 0x6a6: (15.0, 29.0), 0x6a7: (13.0, 22.0),
    0x6a9: (44.0, 85.0), 0x6aa: (60.0, 60.0), 0x6ab: (40.0, 40.0),
    0x6ac: (43.0, 43.0), 0x6ae: (43.0, 43.0), 0x6ad: (55.0, 63.0), 0x6af: (47.0, 50.0),
    0x6b0: (45.0, 56.0), 0x6b1: (39.0, 50.0), 0x6b2: (38.0, 41.0),
    0x6b3: (30.0, 27.0), 0x6b4: (30.0, 15.0), 0x6c2: (30.0, 15.0),
    0x6b6: (60.0, 30.0), 0x6bc: (60.0, 30.0), 0x6d0: (60.0, 30.0),
    0x6d2: (60.0, 30.0), 0x6d4: (60.0, 30.0), 0x6d6: (60.0, 30.0),
    0x6b7: (30.0, 18.0), 0x6b8: (30.0, 18.0), 0x6c0: (30.0, 18.0),
    0x6b9: (30.0, 17.0), 0x6bd: (30.0, 13.0), 0x6be: (30.0, 11.0),
    0x6bf: (15.0, 13.0), 0x6c1: (26.0, 18.0),
    0x6c6: (41.0, 41.0), 0x6c7: (52.0, 53.0), 0x6c8: (39.0, 39.0),
    0x76f: (30.0, 14.0), 0x770: (30.0, 14.0), 0x771: (30.0, 14.0),
    0x773: (60.0, 30.0), 0x776: (15.0, 15.0), 0x777: (15.0, 8.0),
    # 2.2 Swing portal & Spider orb/pad & Gravity toggle portal & Teleport portal/orb
    1933: (34.0, 86.0),
    2902: (25.0, 90.0),
    2926: (25.0, 75.0),
    3004: (30.0, 30.0),
    3005: (25.0, 6.0),
    3027: (36.0, 36.0),
}

def base_size(oid):
    if 1 <= oid <= len(UINT_1402a0f8c):
        sc = UINT_1402a0f8c[oid - 1]
        if sc in SIZE_CASE_TABLE:
            return SIZE_CASE_TABLE[sc]
    if oid in SIZE_OVERRIDES:
        return SIZE_OVERRIDES[oid]
    return (30.0, 30.0)

# 3. Extract all EnhancedGameObject & EffectGameObject & Trigger IDs from createWithKey & isTrigger
# Exact circular hazards from EnhancedGameObject::customSetup (0x1402a1f80)
# Value is either float (fixed radius) or ('mult', factor) meaning width * factor
ENHANCED_HAZARDS = {
    0x58: 32.3,            # 88 large sawblade
    0x59: ("mult", 0.36),  # 89 medium sawblade (60*0.36 = 21.6)
    0x62: ("mult", 0.30),  # 98 small sawblade (40*0.30 = 12.0)
    0xb7: ("mult", 0.36),  # 183
    0xb8: ("mult", 0.34),  # 184
    0xb9: ("mult", 0.30),  # 185
    0xba: 32.3,            # 186
    0xbb: ("mult", 0.36),  # 187
    0xbc: ("mult", 0.30),  # 188
    0x18d: 28.9,           # 397
    0x18e: ("mult", 0.32), # 398
    399:   ("mult", 0.32), # 399
    0x2a3: 32.0,           # 675
    0x2a4: ("mult", 0.34), # 676
    0x2a5: ("mult", 0.32), # 677
    0x2a6: 30.4,           # 678
    0x2a7: ("mult", 0.36), # 679
    0x2a8: ("mult", 0.30), # 680
    0x2e4: 32.3,           # 740
    0x2e5: ("mult", 0.36), # 741
    0x2e6: ("mult", 0.30), # 742
    0x62e: 4.0,            # 1582 fireball
    0x62f: 4.0,            # 1583 fireball
    0x653: 25.0,           # 1619
    0x654: 15.0,           # 1620
    0x6a9: 32.3,           # 1705
    0x6aa: ("mult", 0.36), # 1706
    0x6ab: ("mult", 0.30), # 1707
    0x6ac: 28.9,           # 1708
    0x6ad: ("mult", 0.32), # 1709
    0x6ae: ("mult", 0.30), # 1710
    0x6c6: 32.0,           # 1734
    0x6c7: ("mult", 0.34), # 1735
    0x6c8: ("mult", 0.32), # 1736
}

# Decorative spinning gears / animated EnhancedGameObjects from createWithKey (caseD_55) that are Decoration
ENHANCED_DECO = {
    0x55, 0x56, 0x57, 0x61, 0x89, 0x8a, 0x8b, 0x9a, 0x9b, 0x9c,
    0xb4, 0xb5, 0xb6, 0xde, 0xdf, 0xe0,
    0x177, 0x178, 0x179, 0x17a, 0x18a, 0x18b, 0x18c,
    0x398, 0x399, 0x39b, 0x39c,
    0x3e5, 0x3e6, 999, 1000, 0x3fb, 0x3fc, 0x3fd,
    0x41a, 0x41b, 0x41c, 0x41d, 0x41e, 0x41f, 0x420, 0x421, 0x422, 0x423, 0x424, 0x425,
    0x5ec, 0x5ee, 0x5ef, 0x5f1, 0x5f2, 0x5f3, 0x5f4, 0x5f5, 0x5f6, 0x5f7, 0x5f8,
    0x637, 0x638, 0x639, 0x652, 0x6a1, 0x6a2, 0x6a3, 0x6d8,
    0x727, 0x728, 0x729, 0x72a, 0x72f, 0x730, 0x731, 0x732,
    0x739, 0x73a, 0x73b, 0x73c, 0x73d, 0x73e, 0x73f, 0x740, 0x741, 0x742, 0x744,
    0x790, 0x791, 0x792, 0x793,
    0x7e4, 0x7e5, 0x7e6, 0x7e7, 0x7e8, 0x7e9, 0x7ea, 0x7eb, 0x7ec, 0x7ed, 0x7ee, 0x7ef,
    0x7f0, 0x7f1, 0x7f2, 0x7f3, 0x7f4, 0x7f5, 0x7f6, 0x7f7, 0x7f8, 0x7f9, 0x7fa, 0x7fb,
    0x7fc, 0x7fd, 0x7fe, 0x7ff, 0x800, 0x801, 0x802, 0x803, 0x804, 0x805, 0x806, 0x807,
    0x8af, 0x8c6, 0xa2d, 0xa45, 0xa46, 0xa86, 0xb30, 0xc93, 0x10cc,
    # AnimatedGameObject / TextGameObject / non-solid special objects from createWithKey
    0x392, 0x396, 0x397, 0x52f, 0x530, 0x630, 0x64f, 0x7dc, 0x80f, 0x810, 0x811, 0x815,
    # Background/enter/color triggers & non-physics EffectGameObjects
    0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21,
    0x37, 0x38, 0x39, 0x3a, 0x3b, 0x69, 0x2e8, 899, 900, 0x393,
    0x3ee, 0x3ef, 0x5f0, 0x631, 0x633, 0x635, 0x63a, 0x63e,
    0x64b, 0x64c, 0x64d, 0x64e, 0x713, 0x714, 0x719, 0x71a, 0x71b,
    0x778, 0x779, 0x77a, 0x77b, 0x77c, 0x78b, 0x78c, 0x78e, 0x7df, 0x7e0, 0x80e, 0x814,
}
# Also exclude all 2.2 triggers & non-physics IDs from isTrigger (0x14029f1e0) and createWithKey (0x1131..0x11bb, 0xb31..0xc31)
NON_SOLID_RANGES = [
    (0xb31, 0xc31),   # 2865..3121 2.2 effect/shader/camera/sequence triggers (except SpiderOrb 3004, SpiderPad 3005, GravityToggle 2926 handled explicitly)
    (0xe10, 0xe50),   # 3600..3664 2.2 triggers (except 3610/3611 hazards handled by customSetup)
    (0x1131, 0x11bb), # 4401..4539 2.2 collectibles / effects
]

# Non-solid decorative IDs in case 153:
#   - 192 perspective-outline IDs marked m_objectType = Decoration (7) inside GameObject::setupCustomSprites (0x1402b7922)
#   - Non-solid collectibles / particle / UI objects (34, 1329 User Coin, 3800 Particle) and pure deco slots
SETUP_CUSTOM_SPRITES_DECO = (
    set(range(506, 641))
    | {902}
    | set(range(943, 952))
    | set(range(980, 989))
    | set(range(1024, 1033))
    | set(range(1063, 1072))
    | {1529}
    | set(range(1531, 1541))
    | set(range(1552, 1561))
)
EXTRA_DECO_IDS = SETUP_CUSTOM_SPRITES_DECO | {
    14, 34, 42, 43, 142, 192, 194, 197, 215, 221, 1329, 1516, 1518, 1519,
    1591, 1593, 1614, 1752, 2065, 2629, 2630, 2694, 3000, 3482, 3800, 4300,
}

# Custom box X offset spikes from GameObject::customSetup (lines 94-108, 672)
OFFSET_NEG5_SPIKES = {0xf3, 0x6b8, 0x1a6, 0x1bf, 0x6be, 0x6c1}
OFFSET_POS5_SPIKES = {0xf4, 0x6b9}

# Solid cases in GameObject::customSetup
SOLID_CASES = {0x15, 0x17, 0x18, 0x19, 0x23, 0x27, 0x29, 0x39, 0x58, 0x5b, 0x5c}
SLOPE_CASES = {0x2e, 0x30, 0x31, 0x3d, 0x40, 0x43, 0x73}
HAZARD_SLOPE_CASES = {0x32, 0x33}

# Speed portals
SPEED_PORTALS = {
    200: "Speed::Slow",
    201: "Speed::Normal",
    202: "Speed::Fast",
    203: "Speed::VeryFast",
    1334: "Speed::Hyper",
}

# Special gameplay blocks
SPECIAL_BLOCKS = {
    1755: "ObjectType::DBlock",
    1813: "ObjectType::JBlock",
    1816: "ObjectType::CollisionBlock",
    1829: "ObjectType::SBlock",
    1859: "ObjectType::HBlock",
}

# Supported Triggers
TRIGGER_MAP = {
    901:  "ObjectType::MoveTrigger",
    1049: "ObjectType::ToggleTrigger",
    1268: "ObjectType::SpawnTrigger",
    1346: "ObjectType::RotateTrigger",
    1347: "ObjectType::FollowTrigger",
    1595: "ObjectType::TouchTrigger",
    1616: "ObjectType::StopTrigger",
    1814: "ObjectType::FollowPlayerYTrigger",
    1815: "ObjectType::CollisionTrigger",
    1917: "ObjectType::ReverseTrigger",
    1935: "ObjectType::TimeWarpTrigger",
    2066: "ObjectType::GravityTrigger",
    2067: "ObjectType::ScaleTrigger",
    3609: "ObjectType::InstantCollisionTrigger",
}

def compute_spec(oid):
    w, h = base_size(oid)

    # Explicit triggers first
    if oid in TRIGGER_MAP:
        return (True, TRIGGER_MAP[oid], 30.0, 30.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    # Explicit special blocks (D/J/S/H/CollisionBlock)
    if oid in SPECIAL_BLOCKS:
        return (True, SPECIAL_BLOCKS[oid], 30.0, 30.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    # Explicit Teleport Portals & Teleport Orb (747 classic blue, 749 classic orange exit, 2902 2.2 portal, 3027 2.2 orb)
    if oid in (747, 2902):
        return (True, "ObjectType::TeleportPortal", 25.0, 90.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if oid == 749:
        return (True, "ObjectType::TeleportExit", 25.0, 90.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if oid == 3027:
        return (True, "ObjectType::TeleportOrb", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    # Explicit Custom / Toggle Orb (1594)
    if oid == 1594:
        return (True, "ObjectType::CustomRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    # Explicit speed portals
    if oid in SPEED_PORTALS:
        return (True, "ObjectType::SpeedPortal", w, h, 0.0, 0.0, SPEED_PORTALS[oid], False, False, 0.0)

    # Explicit Green / Drop orbs (EnhancedGameObject)
    if oid == 1022:
        return (True, "ObjectType::GreenRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if oid == 1330:
        return (True, "ObjectType::DropRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    # Explicit EnhancedGameObject circular hazards (sawblades / fireballs)
    if oid in ENHANCED_HAZARDS:
        spec_r = ENHANCED_HAZARDS[oid]
        rad = (w * spec_r[1]) if isinstance(spec_r, tuple) else spec_r
        return (True, "ObjectType::Hazard", w, h, 0.0, 0.0, "Speed::Normal", False, False, rad)

    # Explicit EnhancedGameObject decorations
    if oid in ENHANCED_DECO:
        return None

    # IDs 1..4 are standard 30x30 Solid blocks
    if 1 <= oid <= 4:
        return (True, "ObjectType::Solid", 30.0, 30.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    if oid < 5 or oid >= 5 + len(custom_setup_table):
        return None

    c = custom_setup_table[oid - 5]

    # Exact case dispatch from GameObject::customSetup (0x14028e020)
    if c in (0x01, 0x22, 0x8e):  # Standard / mini / invisible spikes: 0.2 x 0.4
        return (True, "ObjectType::Hazard", w * 0.2, h * 0.4, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    if c in (0x02, 0x34, 0x41):  # Floor pit / bush / angled spikes: 0.3 x 0.4 (or 0.2 with ±5 offset)
        ws = 0.2 if (oid in OFFSET_NEG5_SPIKES or oid in OFFSET_POS5_SPIKES) else 0.3
        bx = -5.0 if oid in OFFSET_NEG5_SPIKES else (5.0 if oid in OFFSET_POS5_SPIKES else 0.0)
        return (True, "ObjectType::Hazard", w * ws, h * 0.4, bx, 0.0, "Speed::Normal", False, False, 0.0)

    if c == 0x03: return (True, "ObjectType::NormalGravityPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x04: return (True, "ObjectType::InverseGravityPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x05: return (True, "ObjectType::CubePortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x06: return (True, "ObjectType::ShipPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x0a: return (True, "ObjectType::YellowJumpPad", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x0b: return (True, "ObjectType::YellowJumpRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x11: return (True, "ObjectType::BallPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x14: return (True, "ObjectType::GravityPad", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x16: return (True, "ObjectType::GravityRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x1a: return (True, "ObjectType::RegularSizePortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x1b: return (True, "ObjectType::MiniSizePortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x1c: return (True, "ObjectType::UfoPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x1f: return (True, "ObjectType::PinkJumpPad", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x20: return (True, "ObjectType::PinkJumpRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x21: return (True, "ObjectType::Breakable", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x2c: return (True, "ObjectType::DualPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x2d: return (True, "ObjectType::SoloPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x3f: return (True, "ObjectType::WavePortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x48: return (True, "ObjectType::RobotPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x5f: return (True, "ObjectType::SpiderPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x60: return (True, "ObjectType::RedJumpPad", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x61: return (True, "ObjectType::RedJumpRing", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x71: return (True, "ObjectType::Hazard", 12.0, 12.0, 0.0, 0.0, "Speed::Normal", False, False, 6.0)
    if c == 0x72:
        t = "ObjectType::DashRing" if oid == 1704 else "ObjectType::GravityDashRing"
        return (True, t, 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x7b: return (True, "ObjectType::SwingPortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x84: return (True, "ObjectType::GravityTogglePortal", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x89: return (True, "ObjectType::SpiderOrb", 36.0, 36.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
    if c == 0x8a: return (True, "ObjectType::SpiderPad", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    if c in (0x4e, 0x4f):  # AnimatedHazard / Hazard (e.g. dragon/monster hazards)
        return (True, "ObjectType::Hazard", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    if c == 0x96:  # 2.2 hazard (3610 box, 3611 radius 15.0)
        rad = 15.0 if oid == 0xe1b else 0.0
        return (True, "ObjectType::Hazard", w, h, 0.0, 0.0, "Speed::Normal", False, False, rad)

    if c in SLOPE_CASES:
        sw = 60.0 if oid == 0x20a else w
        return (True, "ObjectType::Slope", sw, h, 0.0, 0.0, "Speed::Normal", True, False, 0.0)

    if c in HAZARD_SLOPE_CASES:
        sw = 60.0 if c == 0x33 else 30.0
        return (True, "ObjectType::Slope", sw, 30.0, 0.0, 0.0, "Speed::Normal", True, True, 0.0)

    if c in SOLID_CASES:
        if c in (0x58, 0x5c):
            return (True, "ObjectType::Solid", 15.0, 15.0, 0.0, 0.0, "Speed::Normal", False, False, 0.0)
        return (True, "ObjectType::Solid", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    if c == 153:  # Default case in GameObject::customSetup -> Solid unless excluded as non-solid/trigger
        if oid in EXTRA_DECO_IDS:
            return None
        for lo, hi in NON_SOLID_RANGES:
            if lo <= oid <= hi:
                return None
        return (True, "ObjectType::Solid", w, h, 0.0, 0.0, "Speed::Normal", False, False, 0.0)

    return None

# Generate compact C++ lookup function using a dense static constexpr array
specs = [None] * (MAX_ID + 1)
counts = {}
for oid in range(1, MAX_ID + 1):
    sp = compute_spec(oid)
    specs[oid] = sp
    if sp is not None:
        t = sp[1]
        counts[t] = counts.get(t, 0) + 1

lines = []
lines.append("// AUTO-GENERATED by tools/generate_object_table.py from GeometryDash.exe (2.2091)")
lines.append("// Sources: GameObject::customSetup (0x14028e020), EnhancedGameObject::customSetup (0x1402a1f80),")
lines.append("//          GameObject::setupSpriteSize (0x1402a0640).")
lines.append('#include "gd/object_table.hpp"')
lines.append("")
lines.append("#include <array>")
lines.append("")
lines.append("namespace gd {")
lines.append("")
lines.append("namespace {")
lines.append(f"constexpr int kMaxObjectId = {MAX_ID};")
lines.append("")
lines.append("constexpr std::array<ObjectSpec, kMaxObjectId + 1> buildObjectTable() {")
lines.append("    std::array<ObjectSpec, kMaxObjectId + 1> t{};")

for oid in range(1, MAX_ID + 1):
    sp = specs[oid]
    if sp is None:
        continue
    _, otype, w, h, bx, by, spd, is_slope, slope_hz, rad = sp
    lines.append(
        f"    t[{oid}] = {{true, {otype}, {w:.2f}f, {h:.2f}f, {bx:.2f}f, {by:.2f}f, "
        f"{spd}, {'true' if is_slope else 'false'}, {'true' if slope_hz else 'false'}, {rad:.2f}f}};"
    )

lines.append("    return t;")
lines.append("}")
lines.append("")
lines.append("constexpr auto kObjectTable = buildObjectTable();")
lines.append("")
lines.append("} // namespace")
lines.append("")
lines.append("ObjectSpec lookupObjectSpec(int gdId) {")
lines.append("    if (gdId <= 0 || gdId > kMaxObjectId) {")
lines.append("        return {};")
lines.append("    }")
lines.append("    return kObjectTable[static_cast<size_t>(gdId)];")
lines.append("}")
lines.append("")
lines.append("} // namespace gd")
lines.append("")

OUT_CPP.write_text("\n".join(lines))
print(f"Generated {OUT_CPP} with {sum(counts.values())} physics Object IDs (out of {MAX_ID}):")
for k, v in sorted(counts.items()):
    print(f"  {k:32s}: {v}")

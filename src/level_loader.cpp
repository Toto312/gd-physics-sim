#include "gd/level_loader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

#include <zlib.h>

namespace gd {

namespace {

std::vector<uint8_t> base64UrlDecode(std::string_view input) {
    static constexpr std::array<int8_t, 256> kTable = []() {
        std::array<int8_t, 256> t{};
        t.fill(-1);
        for (int i = 0; i < 26; ++i) {
            t[static_cast<size_t>('A' + i)] = static_cast<int8_t>(i);
            t[static_cast<size_t>('a' + i)] = static_cast<int8_t>(i + 26);
        }
        for (int i = 0; i < 10; ++i) {
            t[static_cast<size_t>('0' + i)] = static_cast<int8_t>(i + 52);
        }
        t[static_cast<size_t>('+')] = 62;
        t[static_cast<size_t>('-')] = 62;
        t[static_cast<size_t>('/')] = 63;
        t[static_cast<size_t>('_')] = 63;
        return t;
    }();

    std::vector<uint8_t> out;
    out.reserve((input.size() * 3) / 4);

    uint32_t buf = 0;
    int bits = 0;
    for (unsigned char c : input) {
        if (c == '=' || c == '\r' || c == '\n' || c == ' ' || c == '\t') {
            continue;
        }
        int8_t val = kTable[c];
        if (val < 0) {
            continue;
        }
        buf = (buf << 6) | static_cast<uint32_t>(val);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>((buf >> bits) & 0xFF));
        }
    }
    return out;
}

std::string gzipDecompress(const std::vector<uint8_t>& compressed) {
    if (compressed.empty()) {
        return {};
    }

    z_stream zs{};
    // 16 + MAX_WBITS enables automatic gzip header detection; 32 + MAX_WBITS supports both zlib & gzip
    if (inflateInit2(&zs, 32 + MAX_WBITS) != Z_OK) {
        throw std::runtime_error("zlib inflateInit2 failed");
    }

    zs.next_in = const_cast<Bytef*>(compressed.data());
    zs.avail_in = static_cast<uInt>(compressed.size());

    std::string out;
    std::array<char, 32768> chunk{};

    int ret = Z_OK;
    while (ret == Z_OK) {
        zs.next_out = reinterpret_cast<Bytef*>(chunk.data());
        zs.avail_out = static_cast<uInt>(chunk.size());
        ret = inflate(&zs, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&zs);
            throw std::runtime_error("zlib inflate failed with code " + std::to_string(ret));
        }
        size_t have = chunk.size() - zs.avail_out;
        out.append(chunk.data(), have);
    }

    inflateEnd(&zs);
    return out;
}

std::string readFileBytes(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw std::runtime_error("Failed to open file: " + path);
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return ss.str();
}

std::string extractXmlKeyString(std::string_view xml, std::string_view key, size_t startPos = 0, size_t* endPos = nullptr) {
    std::string needle = "<k>" + std::string(key) + "</k>";
    size_t kPos = xml.find(needle, startPos);
    if (kPos == std::string_view::npos) {
        return {};
    }
    size_t sOpen = xml.find("<s>", kPos + needle.size());
    if (sOpen == std::string_view::npos) {
        return {};
    }
    size_t sClose = xml.find("</s>", sOpen + 3);
    if (sClose == std::string_view::npos) {
        return {};
    }
    if (endPos) {
        *endPos = sClose + 4;
    }
    return std::string(xml.substr(sOpen + 3, sClose - (sOpen + 3)));
}

int parseInt(std::string_view sv, int fallback = 0) {
    if (sv.empty()) return fallback;
    try {
        return std::stoi(std::string(sv));
    } catch (...) {
        return fallback;
    }
}

float parseFloat(std::string_view sv, float fallback = 0.0f) {
    if (sv.empty()) return fallback;
    try {
        return std::stof(std::string(sv));
    } catch (...) {
        return fallback;
    }
}

struct ObjectSpec {
    bool recognized = false;
    ObjectType type = ObjectType::Solid;
    float width = 30.0f;
    float height = 30.0f;
    float yOffset = 0.0f; // Extra vertical offset inside the 30x30 cell (e.g. slabs)
    Speed portalSpeed = Speed::Normal;
    bool isSlope = false;
    bool slopeHazard = false;
    float objectRadius = 0.0f; // > 0 for circular hazards (sawblades, spikeballs, fireballs)
};

// Maps real Geometry Dash Object IDs (key "1") to physics specs derived from GameObject::customSetup (0x14028e020)
ObjectSpec lookupObjectSpec(int gdId) {
    // 1. Standard solid blocks (30x30)
    switch (gdId) {
        case 1: case 2: case 3: case 4: case 5: case 6: case 7:
        case 62: case 63: case 64: case 65: case 66: case 68: case 69:
        case 70: case 71: case 72: case 73: case 74: case 75: case 76:
        case 77: case 78: case 79: case 80: case 81: case 82: case 83:
        case 95: case 146: case 147: case 211: case 467: case 468:
        case 469: case 470: case 471: case 503: case 504: case 505:
        case 693: case 694: case 695: case 696: case 719: case 720:
        case 721: case 722: case 723: case 724: case 1191: case 1192:
        case 1193: case 1194: case 1195: case 1196: case 1197: case 1198:
            return {true, ObjectType::Solid, 30.0f, 30.0f};

        // Breakable brick block (GameObjectType::Breakable, 0x14028e020 case 0x21)
        case 143:
            return {true, ObjectType::Breakable, 30.0f, 30.0f};

        // Slabs (30x15 top half of grid tile)
        case 40: case 195: case 369: case 466: case 667: case 742: case 1185:
            return {true, ObjectType::Solid, 30.0f, 15.0f, 7.5f};

        // Standard spikes (0.2 x 0.4 of 30x30 = 6 x 12)
        case 8: case 144: case 145: case 177: case 178: case 179:
        case 205: case 216: case 217: case 218: case 458: case 1715:
            return {true, ObjectType::Hazard, 6.0f, 12.0f};

        // Short / half spikes (6 x 6)
        case 39: case 2170:
            return {true, ObjectType::Hazard, 6.0f, 6.0f};

        // Mini spikes (4 x 8)
        case 103:
            return {true, ObjectType::Hazard, 4.0f, 8.0f};

        // Floor pit / bush spikes (0.3 x 0.4 of 30x12 = 9 x 5)
        case 9: case 61: case 135: case 243: case 244: case 1716: case 1717: case 1718:
            return {true, ObjectType::Hazard, 9.0f, 5.0f};

        // Sawblades & circular hazards (uses exact playerCircleCollision, 0x140318cd0)
        case 88: case 183: case 678: case 740: case 1705: case 1734:
            return {true, ObjectType::Hazard, 56.0f, 56.0f, 0.0f, Speed::Normal, false, false, 28.0f};
        case 89: case 184: case 679: case 741: case 1706: case 1735:
            return {true, ObjectType::Hazard, 38.0f, 38.0f, 0.0f, Speed::Normal, false, false, 19.0f};
        case 98: case 185: case 680: case 1707: case 1736:
            return {true, ObjectType::Hazard, 24.0f, 24.0f, 0.0f, Speed::Normal, false, false, 12.0f};
        case 186: case 1708:
            return {true, ObjectType::Hazard, 40.0f, 40.0f, 0.0f, Speed::Normal, false, false, 20.0f};
        case 187: case 1709:
            return {true, ObjectType::Hazard, 30.0f, 30.0f, 0.0f, Speed::Normal, false, false, 15.0f};
        case 188: case 1710:
            return {true, ObjectType::Hazard, 20.0f, 20.0f, 0.0f, Speed::Normal, false, false, 10.0f};
        case 1711: case 1712: case 1713: case 1714:
            return {true, ObjectType::Hazard, 12.0f, 12.0f, 0.0f, Speed::Normal, false, false, 6.0f};

        // Jump & Gravity Pads
        case 35:   return {true, ObjectType::YellowJumpPad, 28.0f, 6.0f, -12.0f};
        case 140:  return {true, ObjectType::PinkJumpPad,   28.0f, 6.0f, -12.0f};
        case 1332: return {true, ObjectType::RedJumpPad,    28.0f, 6.0f, -12.0f};
        case 67:   return {true, ObjectType::GravityPad,    28.0f, 6.0f, -12.0f};
        case 3005: return {true, ObjectType::SpiderPad,     28.0f, 6.0f, -12.0f};

        // Orbs (Rings: 30x30 * 1.2 = 36x36)
        case 36:   return {true, ObjectType::YellowJumpRing,  36.0f, 36.0f};
        case 141:  return {true, ObjectType::PinkJumpRing,    36.0f, 36.0f};
        case 1333: return {true, ObjectType::RedJumpRing,     36.0f, 36.0f};
        case 84:   return {true, ObjectType::GravityRing,     36.0f, 36.0f};
        case 1022: return {true, ObjectType::GreenRing,       36.0f, 36.0f};
        case 1330: return {true, ObjectType::DropRing,        36.0f, 36.0f};
        case 1704: return {true, ObjectType::DashRing,        36.0f, 36.0f};
        case 1751: return {true, ObjectType::GravityDashRing, 36.0f, 36.0f};
        case 3004: return {true, ObjectType::SpiderOrb,       36.0f, 36.0f};

        // Gravity Portals
        case 10:   return {true, ObjectType::NormalGravityPortal,  30.0f, 75.0f};
        case 11:   return {true, ObjectType::InverseGravityPortal, 30.0f, 75.0f};
        case 2926: return {true, ObjectType::GravityTogglePortal,  30.0f, 75.0f};

        // Size & Dual Portals
        case 99:   return {true, ObjectType::RegularSizePortal, 30.0f, 75.0f};
        case 101:  return {true, ObjectType::MiniSizePortal,    30.0f, 75.0f};
        case 286:  return {true, ObjectType::DualPortal,        30.0f, 75.0f};
        case 287:  return {true, ObjectType::SoloPortal,        30.0f, 75.0f};

        // Gamemode Portals
        case 12:   return {true, ObjectType::CubePortal,   36.0f, 84.0f};
        case 13:   return {true, ObjectType::ShipPortal,   36.0f, 84.0f};
        case 47:   return {true, ObjectType::BallPortal,   36.0f, 84.0f};
        case 111:  return {true, ObjectType::UfoPortal,    36.0f, 84.0f};
        case 660:  return {true, ObjectType::WavePortal,   36.0f, 84.0f};
        case 745:  return {true, ObjectType::RobotPortal,  36.0f, 84.0f};
        case 1331: return {true, ObjectType::SpiderPortal, 36.0f, 84.0f};
        case 1933: return {true, ObjectType::SwingPortal,  36.0f, 84.0f};

        // Speed Portals
        case 200:  return {true, ObjectType::SpeedPortal, 36.0f, 75.0f, 0.0f, Speed::Slow};
        case 201:  return {true, ObjectType::SpeedPortal, 36.0f, 75.0f, 0.0f, Speed::Normal};
        case 202:  return {true, ObjectType::SpeedPortal, 36.0f, 75.0f, 0.0f, Speed::Fast};
        case 203:  return {true, ObjectType::SpeedPortal, 36.0f, 75.0f, 0.0f, Speed::VeryFast};
        case 1334: return {true, ObjectType::SpeedPortal, 36.0f, 75.0f, 0.0f, Speed::Hyper};

        // 45-degree Slopes (30x30)
        case 289: case 291: case 299: case 301: case 309: case 311:
        case 315: case 317: case 321: case 323: case 327: case 329:
        case 331: case 333: case 337: case 339: case 343: case 345:
        case 349: case 351: case 355: case 357: case 363: case 365:
        case 641: case 643: case 647: case 649: case 1338: case 1340:
        case 1743: case 1745:
            return {true, ObjectType::Slope, 30.0f, 30.0f, 0.0f, Speed::Normal, true, false};

        // 26.5-degree Wide Slopes (60x30)
        case 290: case 292: case 300: case 302: case 310: case 312:
        case 316: case 318: case 322: case 324: case 328: case 330:
        case 332: case 334: case 338: case 340: case 344: case 346:
        case 350: case 352: case 356: case 358: case 364: case 366:
        case 642: case 644: case 648: case 650: case 1339: case 1341:
        case 1744: case 1746:
            return {true, ObjectType::Slope, 60.0f, 30.0f, 0.0f, Speed::Normal, true, false};

        // Hazard 45-degree Slopes
        case 421: case 422: case 713: case 714:
            return {true, ObjectType::Slope, 30.0f, 30.0f, 0.0f, Speed::Normal, true, true};

        // Special gameplay modifier blocks (0x14031ce00)
        case 1755: return {true, ObjectType::DBlock, 30.0f, 30.0f};
        case 1813: return {true, ObjectType::JBlock, 30.0f, 30.0f};
        case 1829: return {true, ObjectType::SBlock, 30.0f, 30.0f};
        case 1859: return {true, ObjectType::HBlock, 30.0f, 30.0f};

        // Triggers
        case 901: return {true, ObjectType::MoveTrigger, 30.0f, 30.0f};

        default:
            return {};
    }
}

SlopeDirection computeSlopeDirection(float rotationDeg, bool flipX, bool flipY) {
    // Base GD slope (rot=0, flipX=false, flipY=false) is FloorUphill ('/', solid bottom-right).
    int rotSteps = ((static_cast<int>(std::round(rotationDeg / 90.0f)) % 4) + 4) % 4;
    // Clockwise 90-deg rotations in GD:
    // 0: FloorUphill (0) -> 90: FloorDownhill (2) -> 180: CeilingUphill (3) -> 270: CeilingDownhill (1)
    static constexpr SlopeDirection kRotCycle[4] = {
        SlopeDirection::FloorUphill,
        SlopeDirection::FloorDownhill,
        SlopeDirection::CeilingUphill,
        SlopeDirection::CeilingDownhill,
    };
    SlopeDirection d = kRotCycle[rotSteps];

    if (flipX) {
        switch (d) {
            case SlopeDirection::FloorUphill:     d = SlopeDirection::FloorDownhill; break;
            case SlopeDirection::FloorDownhill:   d = SlopeDirection::FloorUphill; break;
            case SlopeDirection::CeilingUphill:   d = SlopeDirection::CeilingDownhill; break;
            case SlopeDirection::CeilingDownhill: d = SlopeDirection::CeilingUphill; break;
        }
    }
    if (flipY) {
        switch (d) {
            case SlopeDirection::FloorUphill:     d = SlopeDirection::CeilingDownhill; break;
            case SlopeDirection::CeilingDownhill: d = SlopeDirection::FloorUphill; break;
            case SlopeDirection::FloorDownhill:   d = SlopeDirection::CeilingUphill; break;
            case SlopeDirection::CeilingUphill:   d = SlopeDirection::FloorDownhill; break;
        }
    }
    return d;
}

GameMode parseStartMode(int kA2) {
    switch (kA2) {
        case 0: return GameMode::Cube;
        case 1: return GameMode::Ship;
        case 2: return GameMode::Ball;
        case 3: return GameMode::Ufo;
        case 4: return GameMode::Wave;
        case 5: return GameMode::Robot;
        case 6: return GameMode::Spider;
        case 7: return GameMode::Swing;
        default: return GameMode::Cube;
    }
}

Speed parseStartSpeed(int kA4) {
    switch (kA4) {
        case 1: return Speed::Slow;
        case 0: return Speed::Normal;
        case 2: return Speed::Fast;
        case 3: return Speed::VeryFast;
        case 4: return Speed::Hyper;
        default: return Speed::Normal;
    }
}

} // namespace

std::string decodeLevelData(const std::string& encoded) {
    // Trim leading/trailing whitespace
    size_t start = encoded.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return {};
    }
    size_t end = encoded.find_last_not_of(" \t\r\n");
    std::string_view trimmed(encoded.data() + start, end - start + 1);

    // Already plain text level string?
    if (trimmed.rfind("kS", 0) == 0 || trimmed.rfind("kA", 0) == 0 || trimmed.find(';') != std::string_view::npos) {
        return std::string(trimmed);
    }

    auto bytes = base64UrlDecode(trimmed);
    if (bytes.size() >= 2 && bytes[0] == 0x1F && bytes[1] == 0x8B) {
        return gzipDecompress(bytes);
    }
    return std::string(bytes.begin(), bytes.end());
}

LoadedLevel loadLevelFromString(const std::string& data, const std::string& name) {
    std::string plain = decodeLevelData(data);
    LoadedLevel result;
    result.name = name;

    size_t pos = 0;
    bool isHeader = true;
    int nextId = 1;

    while (pos <= plain.size()) {
        size_t semi = plain.find(';', pos);
        std::string_view token = (semi == std::string::npos)
            ? std::string_view(plain).substr(pos)
            : std::string_view(plain).substr(pos, semi - pos);

        if (!token.empty()) {
            // Split key,value,key,value,...
            std::unordered_map<std::string_view, std::string_view> kv;
            size_t tpos = 0;
            while (tpos < token.size()) {
                size_t c1 = token.find(',', tpos);
                if (c1 == std::string_view::npos) break;
                std::string_view k = token.substr(tpos, c1 - tpos);
                size_t c2 = token.find(',', c1 + 1);
                std::string_view v = (c2 == std::string_view::npos)
                    ? token.substr(c1 + 1)
                    : token.substr(c1 + 1, c2 - (c1 + 1));
                kv[k] = v;
                if (c2 == std::string_view::npos) break;
                tpos = c2 + 1;
            }

            if (isHeader && (kv.count("kA2") || kv.count("kA4") || kv.count("kS29") || kv.count("kS38"))) {
                if (auto it = kv.find("kA2"); it != kv.end()) {
                    result.level.startMode = parseStartMode(parseInt(it->second, 0));
                }
                if (auto it = kv.find("kA3"); it != kv.end()) {
                    result.level.startMini = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA4"); it != kv.end()) {
                    result.level.startSpeed = parseStartSpeed(parseInt(it->second, 0));
                }
                if (auto it = kv.find("kA8"); it != kv.end()) {
                    result.level.startDual = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA10"); it != kv.end()) {
                    result.level.twoPlayerMode = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA11"); it != kv.end()) {
                    result.level.startUpsideDown = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA22"); it != kv.end()) {
                    result.level.isPlatformer = (parseInt(it->second, 0) != 0);
                }
                isHeader = false;
            } else {
                isHeader = false;
                auto idIt = kv.find("1");
                if (idIt != kv.end()) {
                    int gdId = parseInt(idIt->second, 0);
                    ++result.totalParsedObjects;

                    ObjectSpec spec = lookupObjectSpec(gdId);
                    if (!spec.recognized) {
                        ++result.skippedDecorationObjects;
                    } else {
                        float x = kv.count("2") ? parseFloat(kv["2"], 0.0f) : 0.0f;
                        float y = kv.count("3") ? parseFloat(kv["3"], 0.0f) : 0.0f;
                        bool flipX = kv.count("4") && parseInt(kv["4"], 0) != 0;
                        bool flipY = kv.count("5") && parseInt(kv["5"], 0) != 0;
                        float rot = kv.count("6") ? parseFloat(kv["6"], 0.0f) : 0.0f;
                        float scale = kv.count("32") ? parseFloat(kv["32"], 1.0f) : 1.0f;
                        float scaleX = kv.count("128") ? parseFloat(kv["128"], scale) : scale;
                        float scaleY = kv.count("129") ? parseFloat(kv["129"], scale) : scale;
                        bool multi = kv.count("99") && parseInt(kv["99"], 0) != 0;
                        bool noTouch = kv.count("135") && parseInt(kv["135"], 0) != 0;

                        // GD level object Y coordinates are relative to ground top (y = 90 in world space)
                        float worldY = y + kGroundTopY + spec.yOffset * (flipY ? -1.0f : 1.0f);

                        float w = spec.width * std::abs(scaleX);
                        float h = spec.height * std::abs(scaleY);

                        float rem90 = std::fmod(std::abs(rot), 90.0f);
                        bool isNonOrthogonalRot = (rem90 > 0.01f && rem90 < 89.99f);
                        bool useOBB = (!spec.isSlope && spec.objectRadius <= 0.0f && isNonOrthogonalRot);

                        // Swap width/height only on exact 90°/270° rotated non-slope, non-OBB objects
                        int rotSteps = ((static_cast<int>(std::round(rot / 90.0f)) % 4) + 4) % 4;
                        if (!spec.isSlope && !useOBB && (rotSteps == 1 || rotSteps == 3)) {
                            std::swap(w, h);
                        }

                        GameObject obj;
                        obj.id = nextId++;
                        obj.gdObjectId = gdId;
                        obj.type = spec.type;
                        obj.position = {x, worldY};
                        obj.lastPosition = obj.position;
                        obj.width = w;
                        obj.height = h;
                        obj.rotationDeg = rot;
                        obj.flipX = flipX;
                        obj.flipY = flipY;
                        obj.isPassable = noTouch;
                        obj.multiActivate = multi;
                        obj.objectRadius = spec.objectRadius * std::max(std::abs(scaleX), std::abs(scaleY));
                        obj.useOrientedBox = useOBB;
                        obj.portalSpeed = spec.portalSpeed;
                        obj.facingDown = flipY || (rotSteps == 2);
                        obj.freeModePortal = kv.count("111") && parseInt(kv["111"], 0) != 0;

                        // Parse dot-separated group IDs (GD key "57")
                        if (auto gIt = kv.find("57"); gIt != kv.end() && !gIt->second.empty()) {
                            std::string_view gs = gIt->second;
                            size_t gpos = 0;
                            while (gpos < gs.size()) {
                                size_t dot = gs.find('.', gpos);
                                std::string_view part = (dot == std::string_view::npos)
                                    ? gs.substr(gpos)
                                    : gs.substr(gpos, dot - gpos);
                                int gid = parseInt(part, 0);
                                if (gid > 0) {
                                    obj.groups.push_back(gid);
                                }
                                if (dot == std::string_view::npos) break;
                                gpos = dot + 1;
                            }
                        }

                        if (spec.type == ObjectType::MoveTrigger) {
                            auto& mt = obj.moveTrigger;
                            mt.targetGroupId  = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            mt.offsetX        = kv.count("28") ? parseFloat(kv["28"], 0.0f) : 0.0f;
                            mt.offsetY        = kv.count("29") ? parseFloat(kv["29"], 0.0f) : 0.0f;
                            mt.duration       = kv.count("10") ? parseFloat(kv["10"], 0.5f) : 0.5f;
                            mt.easing         = static_cast<EasingType>(kv.count("30") ? parseInt(kv["30"], 0) : 0);
                            mt.easingRate     = kv.count("85") ? parseFloat(kv["85"], 2.0f) : 2.0f;
                            mt.lockToPlayerX  = kv.count("58") && parseInt(kv["58"], 0) != 0;
                            mt.lockToPlayerY  = kv.count("59") && parseInt(kv["59"], 0) != 0;
                            mt.moveModX       = kv.count("143") ? parseFloat(kv["143"], 1.0f) : 1.0f;
                            mt.moveModY       = kv.count("144") ? parseFloat(kv["144"], 1.0f) : 1.0f;
                            mt.touchTriggered = kv.count("11") && parseInt(kv["11"], 0) != 0;
                            mt.useTarget      = kv.count("100") && parseInt(kv["100"], 0) != 0;
                            mt.centerGroupId  = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            mt.targetMode     = kv.count("101") ? parseInt(kv["101"], 0) : 0;
                            if (kv.count("87") && parseInt(kv["87"], 0) != 0) {
                                obj.multiActivate = true;
                            }
                        }

                        if (spec.isSlope) {
                            obj.slopeDir = computeSlopeDirection(rot, flipX, flipY);
                            obj.slopeIsHazard = spec.slopeHazard;
                        }

                        result.level.objects.push_back(obj);
                    }
                }
            }
        }

        if (semi == std::string::npos) {
            break;
        }
        pos = semi + 1;
    }

    // Sort objects by X for clean deterministic iteration
    std::stable_sort(result.level.objects.begin(), result.level.objects.end(),
                     [](const GameObject& a, const GameObject& b) {
                         return a.position.x < b.position.x;
                     });

    return result;
}

LoadedLevel loadLevelFromFile(const std::string& filePath) {
    std::string raw = readFileBytes(filePath);

    // Check if it's a .gmd XML plist file (<d>...<k>k4</k><s>...</s>...</d>)
    if (raw.find("<k>k4</k>") != std::string::npos) {
        std::string name = extractXmlKeyString(raw, "k2");
        std::string k4 = extractXmlKeyString(raw, "k4");
        if (k4.empty()) {
            throw std::runtime_error("Found <k>k4</k> tag but empty level string in: " + filePath);
        }
        return loadLevelFromString(k4, name);
    }

    return loadLevelFromString(raw, filePath);
}

std::vector<LocalLevelEntry> listLocalLevelsDat(const std::string& datPath) {
    std::string raw = readFileBytes(datPath);

    // GD saves are XOR'd with 0x0B (11), then URL-safe Base64, then Gzip XML
    std::string xml;
    if (raw.find("<?xml") != std::string::npos || raw.find("<plist") != std::string::npos) {
        xml = raw;
    } else {
        std::string xored = raw;
        for (char& c : xored) {
            c = static_cast<char>(static_cast<unsigned char>(c) ^ 0x0B);
        }
        auto bytes = base64UrlDecode(xored);
        xml = gzipDecompress(bytes);
    }

    std::vector<LocalLevelEntry> entries;
    size_t searchPos = 0;
    int idx = 0;

    while (true) {
        std::string keyTag = "<k>k_" + std::to_string(idx) + "</k>";
        size_t entryPos = xml.find(keyTag, searchPos);
        if (entryPos == std::string::npos) {
            break;
        }
        // Bound search to before the next <k>k_(idx+1)</k>
        std::string nextTag = "<k>k_" + std::to_string(idx + 1) + "</k>";
        size_t nextPos = xml.find(nextTag, entryPos + keyTag.size());
        std::string_view slice = (nextPos == std::string::npos)
            ? std::string_view(xml).substr(entryPos)
            : std::string_view(xml).substr(entryPos, nextPos - entryPos);

        std::string name = extractXmlKeyString(slice, "k2");
        std::string k4 = extractXmlKeyString(slice, "k4");
        if (!name.empty() || !k4.empty()) {
            entries.push_back(LocalLevelEntry{idx, name, k4});
        }

        if (nextPos == std::string::npos) {
            break;
        }
        searchPos = nextPos;
        ++idx;
    }

    return entries;
}

LoadedLevel loadLocalLevelByName(const std::string& datPath, const std::string& levelName) {
    auto entries = listLocalLevelsDat(datPath);
    for (const auto& e : entries) {
        if (e.name == levelName) {
            return loadLevelFromString(e.rawData, e.name);
        }
    }
    throw std::runtime_error("Level not found in CCLocalLevels.dat: " + levelName);
}

LoadedLevel loadLocalLevelByIndex(const std::string& datPath, int index) {
    auto entries = listLocalLevelsDat(datPath);
    if (index < 0 || static_cast<size_t>(index) >= entries.size()) {
        throw std::out_of_range("Local level index out of range");
    }
    return loadLevelFromString(entries[static_cast<size_t>(index)].rawData, entries[static_cast<size_t>(index)].name);
}

} // namespace gd

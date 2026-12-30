#include "gd/level_loader.hpp"
#include "gd/object_table.hpp"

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

SlopeDirection computeSlopeDirection(float rotationDeg, bool flipX, bool flipY) {
    // In Cocos2d-x / Geometry Dash, local scale flips (flipX, flipY) are applied BEFORE rotation.
    // Base GD slope (rot=0, flipX=0, flipY=0) has its right-angle corner at (+1, -1) = FloorUphill ('/').
    int cx = flipX ? -1 : 1;
    int cy = flipY ? 1 : -1;

    // Clockwise 90-deg rotation in GD: (x, y) -> (y, -x)
    int rotSteps = ((static_cast<int>(std::round(rotationDeg / 90.0f)) % 4) + 4) % 4;
    for (int i = 0; i < rotSteps; ++i) {
        int nx = cy;
        int ny = -cx;
        cx = nx;
        cy = ny;
    }

    if (cx > 0 && cy < 0) return SlopeDirection::FloorUphill;     // bottom-right solid '/'
    if (cx < 0 && cy < 0) return SlopeDirection::FloorDownhill;   // bottom-left solid '\'
    if (cx > 0 && cy > 0) return SlopeDirection::CeilingDownhill; // top-right solid '\'
    return SlopeDirection::CeilingUphill;                         // top-left solid '/'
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
                if (auto it = kv.find("kA20"); it != kv.end()) {
                    result.level.reverseGameplay = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA22"); it != kv.end()) {
                    result.level.isPlatformer = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA27"); it != kv.end()) {
                    result.level.allowMultiRotation = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA31"); it != kv.end()) {
                    result.level.enablePlayerSqueeze = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA32"); it != kv.end()) {
                    result.level.fixGravityBug = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA33"); it != kv.end()) {
                    result.level.fixNegativeScale = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA34"); it != kv.end()) {
                    result.level.fixRobotJump = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA37"); it != kv.end()) {
                    result.level.dynamicLevelHeight = (parseInt(it->second, 0) != 0);
                }
                // In LevelSettingsObject ctor, m_fixRadiusCollision defaults to false for pre-2.2 levels
                result.level.fixRadiusCollision =
                    kv.count("kA39") && (parseInt(kv["kA39"], 0) != 0);
                if (auto it = kv.find("kA41"); it != kv.end()) {
                    result.level.allowStaticRotate = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA45"); it != kv.end()) {
                    result.level.decreaseBoostSlide = (parseInt(it->second, 0) != 0);
                }
                if (auto it = kv.find("kA49"); it != kv.end()) {
                    result.level.startFreeMode = (parseInt(it->second, 0) != 0);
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
                        if (result.level.fixNegativeScale) {
                            if (scaleX < 0.0f) flipX = !flipX;
                            if (scaleY < 0.0f) flipY = !flipY;
                        }
                        bool multi = kv.count("99") && parseInt(kv["99"], 0) != 0;
                        bool passable = kv.count("134") && parseInt(kv["134"], 0) != 0;
                        bool noTouch = kv.count("121") && parseInt(kv["121"], 0) != 0;
                        if (noTouch && !isTriggerType(spec.type)) {
                            ++result.skippedDecorationObjects;
                        } else {

                        // GD key 3 is already the real sprite center relative to ground top (y = 90)
                        // Apply m_customBoxOffset (flip first, then rotate) if present
                        float bx = spec.boxOffsetX * (flipX ? -1.0f : 1.0f) * std::abs(scaleX);
                        float by = spec.boxOffsetY * (flipY ? -1.0f : 1.0f) * std::abs(scaleY);
                        float worldX = x;
                        float worldY = y + kGroundTopY;
                        if (bx != 0.0f || by != 0.0f) {
                            constexpr float kDegToRad = 0.017453292519943295f;
                            float rad = -rot * kDegToRad;
                            worldX += bx * std::cos(rad) - by * std::sin(rad);
                            worldY += bx * std::sin(rad) + by * std::cos(rad);
                        }

                        float w = spec.width * std::abs(scaleX);
                        float h = spec.height * std::abs(scaleY);

                        float rem90 = std::fmod(std::abs(rot), 90.0f);
                        bool isNonOrthogonalRot = (rem90 > 0.01f && rem90 < 89.99f);
                        bool useOBB = (!spec.isSlope && spec.objectRadius <= 0.0f && isNonOrthogonalRot);

                        // Swap width/height on exact 90°/270° orthogonal rotations (including rotated slopes like 60x30 -> 30x60)
                        int rotSteps = ((static_cast<int>(std::round(rot / 90.0f)) % 4) + 4) % 4;
                        if (!useOBB && (rotSteps == 1 || rotSteps == 3)) {
                            std::swap(w, h);
                        }

                        GameObject obj;
                        obj.id = nextId++;
                        obj.gdObjectId = gdId;
                        obj.type = spec.type;
                        obj.position = {worldX, worldY};
                        obj.lastPosition = obj.position;
                        obj.width = w;
                        obj.height = h;
                        obj.rotationDeg = rot;
                        obj.flipX = flipX;
                        obj.flipY = flipY;
                        obj.isPassable = passable;
                        obj.multiActivate = multi;
                        obj.touchTriggered = kv.count("11") && parseInt(kv["11"], 0) != 0;
                        obj.spawnTriggered = kv.count("62") && parseInt(kv["62"], 0) != 0;
                        obj.objectRadius = spec.objectRadius * std::max(std::abs(scaleX), std::abs(scaleY));
                        obj.useOrientedBox = useOBB;
                        obj.portalSpeed = spec.portalSpeed;
                        // Exact GameObject::isFacingDown: (|normRot| > 90°) XOR flipY (at ±90°, rot does not flip)
                        {
                            float normRot = std::fmod(rot, 360.0f);
                            if (normRot > 180.0f) normRot -= 360.0f;
                            if (normRot <= -180.0f) normRot += 360.0f;
                            obj.facingDown = (std::abs(normRot) > 90.0f) != flipY;
                        }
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

                        if (isTriggerType(spec.type) && kv.count("87") && parseInt(kv["87"], 0) != 0) {
                            obj.multiActivate = true;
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
                            mt.useTarget      = kv.count("100") && parseInt(kv["100"], 0) != 0;
                            mt.centerGroupId  = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            mt.targetMode     = kv.count("101") ? parseInt(kv["101"], 0) : 0;
                        } else if (spec.type == ObjectType::ToggleTrigger || spec.type == ObjectType::CustomRing) {
                            obj.toggleTrigger.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            obj.toggleTrigger.activateGroup = kv.count("56") && parseInt(kv["56"], 0) != 0;
                        } else if (spec.type == ObjectType::SpawnTrigger) {
                            obj.spawnTrigger.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            obj.spawnTrigger.delay         = kv.count("63") ? parseFloat(kv["63"], 0.0f) : 0.0f;
                        } else if (spec.type == ObjectType::RotateTrigger) {
                            auto& rt = obj.rotateTrigger;
                            rt.targetGroupId      = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            rt.centerGroupId      = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            rt.degrees            = kv.count("68") ? parseFloat(kv["68"], 0.0f) : 0.0f;
                            rt.times360           = kv.count("69") ? parseInt(kv["69"], 0) : 0;
                            rt.duration           = kv.count("10") ? parseFloat(kv["10"], 0.5f) : 0.5f;
                            rt.easing             = static_cast<EasingType>(kv.count("30") ? parseInt(kv["30"], 0) : 0);
                            rt.easingRate         = kv.count("85") ? parseFloat(kv["85"], 2.0f) : 2.0f;
                            rt.lockObjectRotation = kv.count("70") && parseInt(kv["70"], 0) != 0;
                        } else if (spec.type == ObjectType::StopTrigger) {
                            obj.stopTrigger.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                        } else if (spec.type == ObjectType::FollowPlayerYTrigger) {
                            auto& fy = obj.followPlayerYTrigger;
                            fy.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            fy.duration      = kv.count("10") ? parseFloat(kv["10"], 0.5f) : 0.5f;
                            fy.speed         = kv.count("90") ? parseFloat(kv["90"], 1.0f) : 1.0f;
                            fy.delay         = kv.count("91") ? parseFloat(kv["91"], 0.0f) : 0.0f;
                            fy.offset        = kv.count("92") ? parseInt(kv["92"], 0) : 0;
                            fy.maxSpeed      = kv.count("105") ? parseFloat(kv["105"], 0.0f) : 0.0f;
                        } else if (spec.type == ObjectType::TimeWarpTrigger) {
                            obj.timeWarpTrigger.timeMod = kv.count("120") ? parseFloat(kv["120"], 1.0f) : 1.0f;
                        } else if (spec.type == ObjectType::TeleportPortal || spec.type == ObjectType::TeleportOrb) {
                            auto& tp = obj.teleport;
                            tp.targetGroupId        = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            tp.yOffset              = kv.count("54") ? parseFloat(kv["54"], 0.0f) : 0.0f;
                            tp.teleportEase         = kv.count("55") && parseInt(kv["55"], 0) != 0;
                            tp.staticForceEnabled   = kv.count("345") && parseInt(kv["345"], 0) != 0;
                            tp.staticForce          = kv.count("346") ? parseFloat(kv["346"], 0.0f) : 0.0f;
                            tp.staticForceAdditive  = kv.count("443") && parseInt(kv["443"], 0) != 0;
                            tp.redirectForceEnabled = kv.count("347") && parseInt(kv["347"], 0) != 0;
                            tp.redirectForceMin     = kv.count("348") ? parseFloat(kv["348"], 0.0f) : 0.0f;
                            tp.redirectForceMax     = kv.count("349") ? parseFloat(kv["349"], 0.0f) : 0.0f;
                            tp.redirectForceMod     = kv.count("350") ? parseFloat(kv["350"], 1.0f) : 1.0f;
                            if (tp.redirectForceMod == 0.0f) tp.redirectForceMod = 1.0f;
                            tp.saveOffset           = kv.count("351") && parseInt(kv["351"], 0) != 0;
                            tp.ignoreX              = kv.count("352") && parseInt(kv["352"], 0) != 0;
                            tp.ignoreY              = kv.count("353") && parseInt(kv["353"], 0) != 0;
                            tp.gravityMode          = kv.count("354") ? parseInt(kv["354"], 0) : 0;
                            tp.redirectDash         = kv.count("591") && parseInt(kv["591"], 0) != 0;
                        } else if (spec.type == ObjectType::FollowTrigger) {
                            auto& ft = obj.followTrigger;
                            ft.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            ft.centerGroupId = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            ft.duration      = kv.count("10") ? parseFloat(kv["10"], 0.5f) : 0.5f;
                            ft.xMod          = kv.count("72") ? parseFloat(kv["72"], 0.0f) : 0.0f;
                            ft.yMod          = kv.count("73") ? parseFloat(kv["73"], 0.0f) : 0.0f;
                        } else if (spec.type == ObjectType::TouchTrigger) {
                            auto& tt = obj.touchTrigger;
                            tt.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            tt.holdMode      = kv.count("81") && parseInt(kv["81"], 0) != 0;
                            tt.toggleMode    = kv.count("82") ? parseInt(kv["82"], 0) : 0;
                            tt.dualMode      = kv.count("89") && parseInt(kv["89"], 0) != 0;
                            tt.playerMode    = kv.count("198") ? parseInt(kv["198"], 0) : 0;
                        } else if (spec.type == ObjectType::CollisionBlock) {
                            obj.collision.blockAId       = kv.count("80") ? parseInt(kv["80"], 0) : 0;
                            obj.collision.isDynamicBlock = kv.count("94") && parseInt(kv["94"], 0) != 0;
                        } else if (spec.type == ObjectType::CollisionTrigger || spec.type == ObjectType::InstantCollisionTrigger) {
                            auto& cd = obj.collision;
                            cd.targetGroupId = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            cd.falseGroupId  = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            cd.activateGroup = kv.count("56") && parseInt(kv["56"], 0) != 0;
                            cd.blockAId      = kv.count("80") ? parseInt(kv["80"], 0) : 0;
                            cd.blockBId      = kv.count("95") ? parseInt(kv["95"], 0) : 0;
                            cd.triggerOnExit = kv.count("93") && parseInt(kv["93"], 0) != 0;
                            cd.targetPlayer1 = kv.count("138") && parseInt(kv["138"], 0) != 0;
                            cd.targetPlayer2 = kv.count("200") && parseInt(kv["200"], 0) != 0;
                        } else if (spec.type == ObjectType::GravityTrigger) {
                            auto& gt = obj.gravityTrigger;
                            float gv = kv.count("148") ? parseFloat(kv["148"], 1.0f) : 1.0f;
                            if (gv >= 0.0f) {
                                gv = std::clamp(gv, 0.1f, 2.0f);
                            } else {
                                gv = std::clamp(gv, -2.0f, -0.1f);
                            }
                            gt.gravityValue  = gv;
                            gt.targetPlayer1 = kv.count("138") && parseInt(kv["138"], 0) != 0;
                            gt.targetPlayer2 = kv.count("200") && parseInt(kv["200"], 0) != 0;
                        } else if (spec.type == ObjectType::ScaleTrigger) {
                            auto& sc = obj.scaleTrigger;
                            sc.targetGroupId    = kv.count("51") ? parseInt(kv["51"], 0) : 0;
                            sc.centerGroupId    = kv.count("71") ? parseInt(kv["71"], 0) : 0;
                            sc.duration         = kv.count("10") ? parseFloat(kv["10"], 0.5f) : 0.5f;
                            sc.easing           = static_cast<EasingType>(kv.count("30") ? parseInt(kv["30"], 0) : 0);
                            sc.easingRate       = kv.count("85") ? parseFloat(kv["85"], 2.0f) : 2.0f;
                            sc.scaleX           = kv.count("150") ? parseFloat(kv["150"], 1.0f) : 1.0f;
                            sc.scaleY           = kv.count("151") ? parseFloat(kv["151"], 1.0f) : 1.0f;
                            if (sc.scaleX == 0.0f) sc.scaleX = 1.0f;
                            if (sc.scaleY == 0.0f) sc.scaleY = 1.0f;
                            sc.divideX          = kv.count("153") && parseInt(kv["153"], 0) != 0;
                            sc.divideY          = kv.count("154") && parseInt(kv["154"], 0) != 0;
                            sc.onlyMove         = kv.count("133") && parseInt(kv["133"], 0) != 0;
                            sc.relativeRotation = kv.count("452") && parseInt(kv["452"], 0) != 0;
                            sc.relativeScale    = kv.count("577") && parseInt(kv["577"], 0) != 0;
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
        }

        if (semi == std::string::npos) {
            break;
        }
        pos = semi + 1;
    }

    // Sort objects by X for clean deterministic iteration
    // Preserve exact GD level-string object order (matches m_calcNonEffectObjects & reverse solid collision order)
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

#include "gd/replay.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <variant>

namespace gd {

namespace {

// ============================================================================
// Binary helpers for GDR2 (exact maxnut/GDReplayFormat binarystream.hpp spec)
// ============================================================================

struct Gdr2Reader {
    const uint8_t* ptr = nullptr;
    size_t remaining = 0;

    Gdr2Reader(const uint8_t* p, size_t sz) : ptr(p), remaining(sz) {}

    bool empty() const { return remaining == 0; }

    void skip(size_t n) {
        if (n > remaining) {
            throw std::runtime_error("GDR2 unexpected EOF while skipping bytes");
        }
        ptr += n;
        remaining -= n;
    }

    void readRaw(void* dst, size_t n) {
        if (n > remaining) {
            throw std::runtime_error("GDR2 unexpected EOF while reading bytes");
        }
        std::memcpy(dst, ptr, n);
        ptr += n;
        remaining -= n;
    }

    uint64_t readVarint() {
        uint64_t result = 0;
        for (int i = 0; i < 10; ++i) {
            if (remaining == 0) {
                throw std::runtime_error("GDR2 unexpected EOF in varint");
            }
            uint8_t b = *ptr++;
            --remaining;
            result |= static_cast<uint64_t>(b & 0x7Fu) << (i * 7);
            if ((b & 0x80u) == 0) {
                return result;
            }
        }
        throw std::runtime_error("GDR2 varint overflow");
    }

    bool readBool() { return readVarint() != 0; }
    int readInt() { return static_cast<int>(readVarint()); }
    uint32_t readU32() { return static_cast<uint32_t>(readVarint()); }
    size_t readSize() { return static_cast<size_t>(readVarint()); }

    float readFloatBE() {
        std::array<uint8_t, 4> b{};
        readRaw(b.data(), 4);
        if constexpr (std::endian::native == std::endian::little) {
            std::reverse(b.begin(), b.end());
        }
        float val = 0.0f;
        std::memcpy(&val, b.data(), 4);
        return val;
    }

    double readDoubleBE() {
        std::array<uint8_t, 8> b{};
        readRaw(b.data(), 8);
        if constexpr (std::endian::native == std::endian::little) {
            std::reverse(b.begin(), b.end());
        }
        double val = 0.0;
        std::memcpy(&val, b.data(), 8);
        return val;
    }

    std::string readString() {
        size_t len = readSize();
        if (len > remaining || len > 0xFFFF) {
            throw std::runtime_error("GDR2 invalid string length");
        }
        std::string s(reinterpret_cast<const char*>(ptr), len);
        ptr += len;
        remaining -= len;
        return s;
    }
};

struct Gdr2Writer {
    std::vector<uint8_t> buf;

    void writeRaw(const void* src, size_t n) {
        const auto* p = static_cast<const uint8_t*>(src);
        buf.insert(buf.end(), p, p + n);
    }

    void writeVarint(uint64_t value) {
        while (value > 0x7Fu) {
            buf.push_back(static_cast<uint8_t>((value & 0x7Fu) | 0x80u));
            value >>= 7;
        }
        buf.push_back(static_cast<uint8_t>(value));
    }

    void writeBool(bool v) { writeVarint(v ? 1u : 0u); }
    void writeInt(int v) { writeVarint(static_cast<uint64_t>(static_cast<int64_t>(v))); }
    void writeU32(uint32_t v) { writeVarint(v); }
    void writeSize(size_t v) { writeVarint(static_cast<uint64_t>(v)); }

    void writeFloatBE(float val) {
        std::array<uint8_t, 4> b{};
        std::memcpy(b.data(), &val, 4);
        if constexpr (std::endian::native == std::endian::little) {
            std::reverse(b.begin(), b.end());
        }
        writeRaw(b.data(), 4);
    }

    void writeDoubleBE(double val) {
        std::array<uint8_t, 8> b{};
        std::memcpy(b.data(), &val, 8);
        if constexpr (std::endian::native == std::endian::little) {
            std::reverse(b.begin(), b.end());
        }
        writeRaw(b.data(), 8);
    }

    void writeString(const std::string& s) {
        writeSize(s.size());
        writeRaw(s.data(), s.size());
    }
};

PlayerButton intToButton(int btn) {
    switch (btn) {
        case 2: return PlayerButton::Left;
        case 3: return PlayerButton::Right;
        case 1:
        default: return PlayerButton::Jump;
    }
}

int scaleFrameTo240(uint64_t frame, double framerate) {
    if (framerate <= 0.0 || std::abs(framerate - 240.0) < 1e-6) {
        return static_cast<int>(frame);
    }
    return static_cast<int>(std::llround(static_cast<double>(frame) * 240.0 / framerate));
}

Replay parseGdr2(const std::vector<uint8_t>& bytes) {
    Gdr2Reader r(bytes.data(), bytes.size());
    char magic[3]{};
    r.readRaw(magic, 3);
    if (magic[0] != 'G' || magic[1] != 'D' || magic[2] != 'R') {
        throw std::runtime_error("Invalid GDR2 magic header");
    }

    Replay rep;
    rep.formatVersion = r.readInt();
    std::string inputTag = r.readString();
    rep.author = r.readString();
    rep.description = r.readString();
    rep.duration = r.readFloatBE();
    rep.gameVersion = r.readInt();
    rep.framerate = r.readDoubleBE();
    if (rep.framerate <= 0.0) {
        rep.framerate = 240.0;
    }
    rep.seed = r.readInt();
    rep.coins = r.readInt();
    rep.ldm = r.readBool();
    rep.platformer = r.readBool();
    rep.botName = r.readString();
    rep.botVersion = std::to_string(r.readInt());
    rep.levelId = r.readU32();
    rep.levelName = r.readString();

    size_t extSize = r.readSize();
    r.skip(extSize);

    size_t deathsCount = r.readSize();
    rep.deaths.reserve(deathsCount);
    uint64_t prev = 0;
    for (size_t i = 0; i < deathsCount; ++i) {
        uint64_t delta = r.readVarint();
        prev += delta;
        rep.deaths.push_back(prev);
    }

    size_t totalInputs = r.readSize();
    size_t p1Remaining = r.readSize();
    rep.inputs.reserve(totalInputs);

    bool hasInputExt = !inputTag.empty();
    prev = 0;
    while (!r.empty()) {
        uint64_t packed = r.readVarint();
        uint64_t frame = 0;
        int btn = 1;
        bool down = false;
        bool isP2 = (p1Remaining == 0);

        if (rep.platformer) {
            frame = (packed >> 3) + prev;
            btn = static_cast<int>((packed >> 1) & 3u);
            down = (packed & 1u) != 0;
        } else {
            frame = (packed >> 1) + prev;
            btn = 1;
            down = (packed & 1u) != 0;
        }

        if (hasInputExt) {
            size_t inputExtSize = r.readSize();
            r.skip(inputExtSize);
        }

        rep.inputs.push_back(InputEvent{
            scaleFrameTo240(frame, rep.framerate),
            down,
            intToButton(btn),
            isP2,
        });
        prev = frame;

        if (p1Remaining > 0) {
            --p1Remaining;
            if (p1Remaining == 0) {
                prev = 0;
            }
        }
    }

    std::stable_sort(rep.inputs.begin(), rep.inputs.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });
    return rep;
}

// ============================================================================
// Minimal Value DOM for GDR1 (JSON + MessagePack) with zero external deps
// ============================================================================

struct Value {
    using Array = std::vector<Value>;
    using Object = std::map<std::string, Value>;

    std::variant<std::nullptr_t, bool, int64_t, double, std::string, Array, Object> data = nullptr;

    bool isObject() const { return std::holds_alternative<Object>(data); }
    bool isArray() const { return std::holds_alternative<Array>(data); }

    const Value* get(const std::string& key) const {
        if (!isObject()) return nullptr;
        const auto& obj = std::get<Object>(data);
        auto it = obj.find(key);
        return (it == obj.end()) ? nullptr : &it->second;
    }

    bool asBool(bool def = false) const {
        if (auto* b = std::get_if<bool>(&data)) return *b;
        if (auto* i = std::get_if<int64_t>(&data)) return *i != 0;
        if (auto* d = std::get_if<double>(&data)) return *d != 0.0;
        return def;
    }

    int64_t asInt(int64_t def = 0) const {
        if (auto* i = std::get_if<int64_t>(&data)) return *i;
        if (auto* d = std::get_if<double>(&data)) return static_cast<int64_t>(*d);
        if (auto* b = std::get_if<bool>(&data)) return *b ? 1 : 0;
        return def;
    }

    double asDouble(double def = 0.0) const {
        if (auto* d = std::get_if<double>(&data)) return *d;
        if (auto* i = std::get_if<int64_t>(&data)) return static_cast<double>(*i);
        if (auto* b = std::get_if<bool>(&data)) return *b ? 1.0 : 0.0;
        return def;
    }

    std::string asString(const std::string& def = {}) const {
        if (auto* s = std::get_if<std::string>(&data)) return *s;
        if (auto* i = std::get_if<int64_t>(&data)) return std::to_string(*i);
        if (auto* d = std::get_if<double>(&data)) {
            std::ostringstream ss;
            ss << *d;
            return ss.str();
        }
        return def;
    }
};

struct JsonParser {
    const char* s = nullptr;
    size_t len = 0;
    size_t pos = 0;

    void skipWs() {
        while (pos < len && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
    }

    char peek() {
        skipWs();
        if (pos >= len) throw std::runtime_error("JSON unexpected EOF");
        return s[pos];
    }

    std::string parseString() {
        skipWs();
        if (pos >= len || s[pos] != '"') throw std::runtime_error("JSON expected '\"'");
        ++pos;
        std::string out;
        while (pos < len) {
            char c = s[pos++];
            if (c == '"') return out;
            if (c == '\\') {
                if (pos >= len) throw std::runtime_error("JSON incomplete escape");
                char e = s[pos++];
                switch (e) {
                    case '"': case '\\': case '/': out.push_back(e); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u':
                        if (pos + 4 > len) throw std::runtime_error("JSON invalid \\u escape");
                        pos += 4;
                        out.push_back('?');
                        break;
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("JSON unterminated string");
    }

    Value parseValue() {
        char c = peek();
        if (c == '{') {
            ++pos;
            Value::Object obj;
            if (peek() == '}') {
                ++pos;
                return Value{std::move(obj)};
            }
            while (true) {
                std::string key = parseString();
                if (peek() != ':') throw std::runtime_error("JSON expected ':'");
                ++pos;
                obj[std::move(key)] = parseValue();
                char sep = peek();
                if (sep == ',') {
                    ++pos;
                    continue;
                }
                if (sep == '}') {
                    ++pos;
                    break;
                }
                throw std::runtime_error("JSON expected ',' or '}'");
            }
            return Value{std::move(obj)};
        }
        if (c == '[') {
            ++pos;
            Value::Array arr;
            if (peek() == ']') {
                ++pos;
                return Value{std::move(arr)};
            }
            while (true) {
                arr.push_back(parseValue());
                char sep = peek();
                if (sep == ',') {
                    ++pos;
                    continue;
                }
                if (sep == ']') {
                    ++pos;
                    break;
                }
                throw std::runtime_error("JSON expected ',' or ']'");
            }
            return Value{std::move(arr)};
        }
        if (c == '"') {
            return Value{parseString()};
        }
        if (c == 't' && pos + 4 <= len && std::strncmp(s + pos, "true", 4) == 0) {
            pos += 4;
            return Value{true};
        }
        if (c == 'f' && pos + 5 <= len && std::strncmp(s + pos, "false", 5) == 0) {
            pos += 5;
            return Value{false};
        }
        if (c == 'n' && pos + 4 <= len && std::strncmp(s + pos, "null", 4) == 0) {
            pos += 4;
            return Value{nullptr};
        }
        // Number
        size_t start = pos;
        bool isFloat = false;
        if (s[pos] == '-') ++pos;
        while (pos < len && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        if (pos < len && s[pos] == '.') {
            isFloat = true;
            ++pos;
            while (pos < len && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        if (pos < len && (s[pos] == 'e' || s[pos] == 'E')) {
            isFloat = true;
            ++pos;
            if (pos < len && (s[pos] == '+' || s[pos] == '-')) ++pos;
            while (pos < len && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
        }
        if (pos == start) {
            throw std::runtime_error("JSON invalid token");
        }
        std::string numStr(s + start, pos - start);
        if (isFloat) {
            return Value{std::stod(numStr)};
        }
        return Value{static_cast<int64_t>(std::stoll(numStr))};
    }
};

struct MsgPackParser {
    const uint8_t* p = nullptr;
    size_t rem = 0;

    uint8_t u8() {
        if (rem < 1) throw std::runtime_error("MsgPack unexpected EOF");
        --rem;
        return *p++;
    }
    uint16_t u16() {
        uint16_t a = u8(), b = u8();
        return static_cast<uint16_t>((a << 8) | b);
    }
    uint32_t u32() {
        uint32_t a = u8(), b = u8(), c = u8(), d = u8();
        return (a << 24) | (b << 16) | (c << 8) | d;
    }
    uint64_t u64() {
        uint64_t hi = u32();
        uint64_t lo = u32();
        return (hi << 32) | lo;
    }

    std::string readStr(size_t n) {
        if (n > rem) throw std::runtime_error("MsgPack string EOF");
        std::string s(reinterpret_cast<const char*>(p), n);
        p += n;
        rem -= n;
        return s;
    }

    Value parseArray(size_t n) {
        Value::Array arr;
        arr.reserve(n);
        for (size_t i = 0; i < n; ++i) arr.push_back(parseValue());
        return Value{std::move(arr)};
    }

    Value parseMap(size_t n) {
        Value::Object obj;
        for (size_t i = 0; i < n; ++i) {
            Value k = parseValue();
            Value v = parseValue();
            obj[k.asString()] = std::move(v);
        }
        return Value{std::move(obj)};
    }

    Value parseValue() {
        uint8_t b = u8();
        if (b <= 0x7Fu) return Value{static_cast<int64_t>(b)};
        if (b >= 0xE0u) return Value{static_cast<int64_t>(static_cast<int8_t>(b))};
        if ((b & 0xF0u) == 0x80u) return parseMap(b & 0x0Fu);
        if ((b & 0xF0u) == 0x90u) return parseArray(b & 0x0Fu);
        if ((b & 0xE0u) == 0xA0u) return Value{readStr(b & 0x1Fu)};

        switch (b) {
            case 0xC0: return Value{nullptr};
            case 0xC2: return Value{false};
            case 0xC3: return Value{true};
            case 0xC4: return Value{readStr(u8())};
            case 0xC5: return Value{readStr(u16())};
            case 0xC6: return Value{readStr(u32())};
            case 0xCA: {
                uint32_t bits = u32();
                float f = 0.0f;
                std::memcpy(&f, &bits, 4);
                return Value{static_cast<double>(f)};
            }
            case 0xCB: {
                uint64_t bits = u64();
                double d = 0.0;
                std::memcpy(&d, &bits, 8);
                return Value{d};
            }
            case 0xCC: return Value{static_cast<int64_t>(u8())};
            case 0xCD: return Value{static_cast<int64_t>(u16())};
            case 0xCE: return Value{static_cast<int64_t>(u32())};
            case 0xCF: return Value{static_cast<int64_t>(u64())};
            case 0xD0: return Value{static_cast<int64_t>(static_cast<int8_t>(u8()))};
            case 0xD1: return Value{static_cast<int64_t>(static_cast<int16_t>(u16()))};
            case 0xD2: return Value{static_cast<int64_t>(static_cast<int32_t>(u32()))};
            case 0xD3: return Value{static_cast<int64_t>(u64())};
            case 0xD9: return Value{readStr(u8())};
            case 0xDA: return Value{readStr(u16())};
            case 0xDB: return Value{readStr(u32())};
            case 0xDC: return parseArray(u16());
            case 0xDD: return parseArray(u32());
            case 0xDE: return parseMap(u16());
            case 0xDF: return parseMap(u32());
            default:
                throw std::runtime_error("MsgPack unsupported tag byte");
        }
    }
};

Replay replayFromGdr1Dom(const Value& root) {
    if (!root.isObject()) {
        throw std::runtime_error("GDR1 root must be a JSON/MsgPack object");
    }

    Replay rep;
    rep.formatVersion = 1;
    if (auto* v = root.get("author")) rep.author = v->asString();
    if (auto* v = root.get("description")) rep.description = v->asString();
    if (auto* v = root.get("duration")) rep.duration = static_cast<float>(v->asDouble());
    if (auto* v = root.get("gameVersion")) rep.gameVersion = static_cast<int>(v->asDouble());
    if (auto* v = root.get("framerate")) rep.framerate = v->asDouble(240.0);
    if (rep.framerate <= 0.0) rep.framerate = 240.0;
    if (auto* v = root.get("seed")) rep.seed = static_cast<int>(v->asInt());
    if (auto* v = root.get("coins")) rep.coins = static_cast<int>(v->asInt());
    if (auto* v = root.get("ldm")) rep.ldm = v->asBool();

    if (auto* bot = root.get("bot")) {
        if (auto* n = bot->get("name")) rep.botName = n->asString();
        if (auto* ver = bot->get("version")) rep.botVersion = ver->asString();
    }
    if (auto* lvl = root.get("level")) {
        if (auto* id = lvl->get("id")) rep.levelId = static_cast<uint32_t>(id->asInt());
        if (auto* name = lvl->get("name")) rep.levelName = name->asString();
    }

    if (auto* inputsVal = root.get("inputs"); inputsVal && inputsVal->isArray()) {
        const auto& arr = std::get<Value::Array>(inputsVal->data);
        rep.inputs.reserve(arr.size());
        for (const Value& item : arr) {
            if (!item.isObject()) continue;
            uint64_t frame = static_cast<uint64_t>(std::max<int64_t>(0, item.get("frame") ? item.get("frame")->asInt() : 0));
            int btn = static_cast<int>(item.get("btn") ? item.get("btn")->asInt(1) : 1);
            bool p2 = item.get("2p") ? item.get("2p")->asBool(false) : false;
            bool down = item.get("down") ? item.get("down")->asBool(false) : false;
            if (btn == 2 || btn == 3) {
                rep.platformer = true;
            }
            rep.inputs.push_back(InputEvent{
                scaleFrameTo240(frame, rep.framerate),
                down,
                intToButton(btn),
                p2,
            });
        }
    }

    std::stable_sort(rep.inputs.begin(), rep.inputs.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });
    return rep;
}

Replay parsePlainTextMacro(const std::string& text) {
    Replay rep;
    rep.formatVersion = 0;
    rep.framerate = 240.0;

    std::istringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        // Strip comments
        size_t hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);

        // Trim whitespace
        size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        line = line.substr(first);

        // Optional header directive: fps=240 or framerate=240
        if (line.rfind("fps=", 0) == 0 || line.rfind("framerate=", 0) == 0) {
            size_t eq = line.find('=');
            rep.framerate = std::stod(line.substr(eq + 1));
            continue;
        }
        // Skip CSV header row like "tick,down,button,player2"
        if (!std::isdigit(static_cast<unsigned char>(line[0])) && line[0] != '-') {
            continue;
        }

        // Replace commas/semicolons with spaces
        for (char& c : line) {
            if (c == ',' || c == ';') c = ' ';
        }
        std::istringstream ls(line);
        int64_t frame = 0;
        int down = 1;
        int btn = 1;
        int p2 = 0;
        if (!(ls >> frame >> down)) {
            continue;
        }
        ls >> btn;
        ls >> p2;
        if (btn == 2 || btn == 3) {
            rep.platformer = true;
        }
        rep.inputs.push_back(InputEvent{
            scaleFrameTo240(static_cast<uint64_t>(std::max<int64_t>(0, frame)), rep.framerate),
            down != 0,
            intToButton(btn),
            p2 != 0,
        });
    }

    std::stable_sort(rep.inputs.begin(), rep.inputs.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });
    return rep;
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out.push_back(c); break;
        }
    }
    out.push_back('"');
    return out;
}

} // namespace

std::vector<InputEvent> Replay::shiftedInputs(int tickOffset) const {
    std::vector<InputEvent> out = inputs;
    for (auto& ev : out) {
        ev.tick = std::max(0, ev.tick + tickOffset);
    }
    return out;
}

Replay loadReplayFromBytes(const std::vector<uint8_t>& bytes) {
    if (bytes.empty()) {
        throw std::runtime_error("Empty replay data");
    }

    // 1) GDR2 binary magic "GDR"
    if (bytes.size() >= 3 && bytes[0] == 'G' && bytes[1] == 'D' && bytes[2] == 'R') {
        return parseGdr2(bytes);
    }

    // Skip UTF-8 BOM / whitespace to check for GDR1 JSON
    size_t pos = 0;
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        pos = 3;
    }
    while (pos < bytes.size() && std::isspace(bytes[pos])) {
        ++pos;
    }

    // 2) GDR1 JSON
    if (pos < bytes.size() && bytes[pos] == '{') {
        JsonParser jp{reinterpret_cast<const char*>(bytes.data() + pos), bytes.size() - pos, 0};
        return replayFromGdr1Dom(jp.parseValue());
    }

    // 3) GDR1 MessagePack (map header byte: 0x80..0x8f, 0xde, 0xdf)
    uint8_t first = bytes[0];
    if ((first >= 0x80u && first <= 0x8Fu) || first == 0xDEu || first == 0xDFu) {
        MsgPackParser mp{bytes.data(), bytes.size()};
        return replayFromGdr1Dom(mp.parseValue());
    }

    // 4) Plain text / CSV macro fallback
    std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return parsePlainTextMacro(text);
}

Replay loadReplayFromFile(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw std::runtime_error("Failed to open replay file: " + path);
    }
    ifs.seekg(0, std::ios::end);
    std::streamoff sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);

    std::vector<uint8_t> bytes(static_cast<size_t>(std::max<std::streamoff>(0, sz)));
    if (!bytes.empty()) {
        ifs.read(reinterpret_cast<char*>(bytes.data()), sz);
    }
    return loadReplayFromBytes(bytes);
}

std::vector<uint8_t> serializeGdr2(const Replay& replay) {
    Gdr2Writer w;
    w.buf.reserve(256 + replay.inputs.size() * 4);

    w.writeRaw("GDR", 3);
    w.writeInt(2);
    w.writeString(""); // inputTag (empty = no per-input extension)
    w.writeString(replay.author);
    w.writeString(replay.description);
    w.writeFloatBE(replay.duration);
    w.writeInt(replay.gameVersion);
    w.writeDoubleBE(replay.framerate > 0.0 ? replay.framerate : 240.0);
    w.writeInt(replay.seed);
    w.writeInt(replay.coins);
    w.writeBool(replay.ldm);
    w.writeBool(replay.platformer);
    w.writeString(replay.botName);
    int botVerInt = 1;
    try {
        botVerInt = std::stoi(replay.botVersion);
    } catch (...) {
        botVerInt = 1;
    }
    w.writeInt(botVerInt);
    w.writeU32(replay.levelId);
    w.writeString(replay.levelName);

    // Replay extension (empty)
    w.writeSize(0);

    // Deaths (delta-encoded)
    auto deaths = replay.deaths;
    std::sort(deaths.begin(), deaths.end());
    w.writeSize(deaths.size());
    uint64_t prev = 0;
    for (uint64_t d : deaths) {
        w.writeVarint(d - prev);
        prev = d;
    }

    // Inputs sorted by tick; P1 first, then P2 (each delta-encoded from 0)
    auto sorted = replay.inputs;
    std::stable_sort(sorted.begin(), sorted.end(), [](const InputEvent& a, const InputEvent& b) {
        return a.tick < b.tick;
    });
    size_t p1Count = static_cast<size_t>(std::count_if(sorted.begin(), sorted.end(),
                                                       [](const InputEvent& e) { return !e.isPlayer2; }));
    w.writeSize(sorted.size());
    w.writeSize(p1Count);

    for (bool p2 : {false, true}) {
        prev = 0;
        for (const auto& ev : sorted) {
            if (ev.isPlayer2 != p2) continue;
            uint64_t frame = static_cast<uint64_t>(std::max(0, ev.tick));
            uint64_t delta = frame - prev;
            uint64_t downBit = ev.isPush ? 1u : 0u;
            if (replay.platformer) {
                uint64_t btnBits = static_cast<uint64_t>(static_cast<int>(ev.button) & 3);
                w.writeVarint((delta << 3) | (btnBits << 1) | downBit);
            } else {
                w.writeVarint((delta << 1) | downBit);
            }
            prev = frame;
        }
    }

    return std::move(w.buf);
}

void saveGdr2(const Replay& replay, const std::string& path) {
    auto bytes = serializeGdr2(replay);
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) {
        throw std::runtime_error("Failed to open GDR2 output file: " + path);
    }
    ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::string serializeGdr1Json(const Replay& replay) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(6);
    ss << "{\n"
       << "  \"version\": 1.0,\n"
       << "  \"author\": " << jsonEscape(replay.author) << ",\n"
       << "  \"description\": " << jsonEscape(replay.description) << ",\n"
       << "  \"duration\": " << replay.duration << ",\n"
       << "  \"gameVersion\": " << replay.gameVersion << ",\n"
       << "  \"framerate\": " << (replay.framerate > 0.0 ? replay.framerate : 240.0) << ",\n"
       << "  \"seed\": " << replay.seed << ",\n"
       << "  \"coins\": " << replay.coins << ",\n"
       << "  \"ldm\": " << (replay.ldm ? "true" : "false") << ",\n"
       << "  \"bot\": { \"name\": " << jsonEscape(replay.botName)
       << ", \"version\": " << jsonEscape(replay.botVersion) << " },\n"
       << "  \"level\": { \"id\": " << replay.levelId
       << ", \"name\": " << jsonEscape(replay.levelName) << " },\n"
       << "  \"inputs\": [\n";

    for (size_t i = 0; i < replay.inputs.size(); ++i) {
        const auto& ev = replay.inputs[i];
        ss << "    {\"frame\": " << ev.tick
           << ", \"btn\": " << static_cast<int>(ev.button)
           << ", \"2p\": " << (ev.isPlayer2 ? "true" : "false")
           << ", \"down\": " << (ev.isPush ? "true" : "false") << "}"
           << (i + 1 < replay.inputs.size() ? "," : "") << "\n";
    }
    ss << "  ]\n}\n";
    return ss.str();
}

void saveGdr1Json(const Replay& replay, const std::string& path) {
    std::ofstream ofs(path);
    if (!ofs) {
        throw std::runtime_error("Failed to open GDR1 JSON output file: " + path);
    }
    ofs << serializeGdr1Json(replay);
}

std::vector<TraceFrame> loadReferenceTraceCsv(const std::string& path) {
    std::ifstream ifs(path);
    if (!ifs) {
        throw std::runtime_error("Failed to open reference trace CSV: " + path);
    }

    std::vector<TraceFrame> frames;
    std::string line;
    while (std::getline(ifs, line)) {
        size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        line = line.substr(first);
        if (line[0] == '#' || (!std::isdigit(static_cast<unsigned char>(line[0])) && line[0] != '-')) {
            continue;
        }

        std::vector<std::string> cols;
        std::istringstream ls(line);
        std::string cell;
        while (std::getline(ls, cell, ',')) {
            cols.push_back(cell);
        }
        if (cols.size() < 4) continue;

        TraceFrame tf;
        tf.tick = std::stoi(cols[0]);
        tf.x = std::stof(cols[1]);
        tf.y = std::stof(cols[2]);
        tf.yVelocity = std::stod(cols[3]);
        if (cols.size() >= 5 && !cols[4].empty()) {
            tf.hasOnGround = true;
            tf.onGround = (std::stoi(cols[4]) != 0);
        }
        if (cols.size() >= 6 && !cols[5].empty()) {
            tf.hasUpsideDown = true;
            tf.upsideDown = (std::stoi(cols[5]) != 0);
        }
        if (cols.size() >= 7 && !cols[6].empty()) {
            tf.hasDead = true;
            tf.dead = (std::stoi(cols[6]) != 0);
        }
        if (cols.size() >= 10 && !cols[7].empty() && !cols[8].empty() && !cols[9].empty()) {
            tf.hasP2 = true;
            tf.p2X = std::stof(cols[7]);
            tf.p2Y = std::stof(cols[8]);
            tf.p2YVelocity = std::stod(cols[9]);
        }
        frames.push_back(tf);
    }
    return frames;
}

void saveTraceCsv(const std::vector<TickSnapshot>& trace, const std::string& path) {
    std::ofstream ofs(path);
    if (!ofs) {
        throw std::runtime_error("Failed to open trace CSV output: " + path);
    }
    ofs << "tick,x,y,yVelocity,onGround,upsideDown,dead,p2X,p2Y,p2YVelocity\n";
    ofs << std::fixed << std::setprecision(6);
    for (const auto& s : trace) {
        ofs << s.tick << ','
            << s.x << ','
            << s.y << ','
            << s.yVelocity << ','
            << (s.onGround ? 1 : 0) << ','
            << (s.upsideDown ? 1 : 0) << ','
            << (s.dead ? 1 : 0) << ','
            << s.p2X << ','
            << s.p2Y << ','
            << s.p2YVelocity << '\n';
    }
}

ValidationReport compareWithReferenceTrace(
    const std::vector<TickSnapshot>& simTrace,
    const std::vector<TraceFrame>& refTrace,
    float tolerance,
    int refTickOffset
) {
    ValidationReport rep;
    rep.tolerance = tolerance;

    // Index simTrace by tick for O(1) alignment
    std::unordered_map<int, size_t> simByTick;
    simByTick.reserve(simTrace.size());
    for (size_t i = 0; i < simTrace.size(); ++i) {
        simByTick[simTrace[i].tick] = i;
    }

    std::vector<DivergenceSample> allSamples;
    allSamples.reserve(refTrace.size());
    int firstDivIdx = -1;

    for (const auto& rf : refTrace) {
        int targetTick = rf.tick + refTickOffset;
        auto it = simByTick.find(targetTick);
        if (it == simByTick.end()) {
            continue;
        }
        const auto& sf = simTrace[it->second];

        float ex = std::abs(sf.x - rf.x);
        float ey = std::abs(sf.y - rf.y);
        double evy = std::abs(sf.yVelocity - rf.yVelocity);

        ++rep.comparedTicks;

        if (ex > rep.maxErrX) {
            rep.maxErrX = ex;
            rep.maxErrXTick = sf.tick;
        }
        if (ey > rep.maxErrY) {
            rep.maxErrY = ey;
            rep.maxErrYTick = sf.tick;
        }
        if (evy > rep.maxErrVy) {
            rep.maxErrVy = evy;
            rep.maxErrVyTick = sf.tick;
        }

        bool withinTol = (ex <= tolerance) && (ey <= tolerance) && (evy <= static_cast<double>(tolerance));
        if (withinTol) {
            ++rep.matchedTicks;
        } else if (rep.firstDivergenceTick < 0) {
            rep.firstDivergenceTick = sf.tick;
            firstDivIdx = static_cast<int>(allSamples.size());
        }

        allSamples.push_back(DivergenceSample{
            sf.tick,
            sf.x, rf.x,
            sf.y, rf.y,
            sf.yVelocity, rf.yVelocity,
            ex, ey, evy,
        });
    }

    if (firstDivIdx >= 0) {
        int lo = std::max(0, firstDivIdx - 5);
        int hi = std::min(static_cast<int>(allSamples.size()) - 1, firstDivIdx + 5);
        for (int i = lo; i <= hi; ++i) {
            rep.divergenceContext.push_back(allSamples[static_cast<size_t>(i)]);
        }
    }

    return rep;
}

int findBestTickOffset(
    const Level& level,
    const Replay& replay,
    const std::vector<TraceFrame>& refTrace,
    int minOffset,
    int maxOffset,
    float tolerance
) {
    if (refTrace.empty()) {
        return 0;
    }

    int maxRefTick = 0;
    for (const auto& f : refTrace) {
        if (f.tick > maxRefTick) maxRefTick = f.tick;
    }
    int simTicks = maxRefTick + std::abs(maxOffset) + 16;

    int bestOffset = 0;
    double bestScore = std::numeric_limits<double>::infinity();

    for (int off = minOffset; off <= maxOffset; ++off) {
        Simulation sim(level);
        sim.setInputs(replay.shiftedInputs(off));
        std::vector<TickSnapshot> trace;
        trace.reserve(static_cast<size_t>(simTicks));
        sim.runTicks(simTicks, &trace);

        auto report = compareWithReferenceTrace(trace, refTrace, tolerance, 0);
        if (report.comparedTicks == 0) continue;

        double score = static_cast<double>(report.maxErrX) + static_cast<double>(report.maxErrY);
        if (score < bestScore) {
            bestScore = score;
            bestOffset = off;
        }
    }
    return bestOffset;
}

} // namespace gd

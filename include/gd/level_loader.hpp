#pragma once

#include "gd/simulation.hpp"

#include <string>
#include <vector>

namespace gd {

struct LoadedLevel {
    std::string name;
    Level level;
    int totalParsedObjects = 0;
    int skippedDecorationObjects = 0;
};

struct LocalLevelEntry {
    int index = 0;
    std::string name;
    std::string rawData; // k4 string (usually Base64+Gzip)
};

// Decodes URL-safe Base64 and gunzips GD data (automatically returns input if already plain text).
std::string decodeLevelData(const std::string& encoded);

// Parses a Geometry Dash level string (either plain text "kS...;1,8,2,525,3,15;..." or Base64+Gzip "H4sI...").
LoadedLevel loadLevelFromString(const std::string& data, const std::string& name = "");

// Loads a level from a file:
// - Official GD Resources/levels/*.txt (Base64+Gzip)
// - .gmd XML export (<k>k2</k><s>Name</s> ... <k>k4</k><s>H4sI...</s>)
// - Plain text object string file
LoadedLevel loadLevelFromFile(const std::string& filePath);

// Decodes a Geometry Dash CCLocalLevels.dat save file (XOR 0x0B + Base64 + Gzip plist XML)
// and lists all saved editor levels.
std::vector<LocalLevelEntry> listLocalLevelsDat(const std::string& datPath);

// Loads a specific level from CCLocalLevels.dat by exact name.
LoadedLevel loadLocalLevelByName(const std::string& datPath, const std::string& levelName);

// Loads a specific level from CCLocalLevels.dat by 0-based index.
LoadedLevel loadLocalLevelByIndex(const std::string& datPath, int index);

} // namespace gd

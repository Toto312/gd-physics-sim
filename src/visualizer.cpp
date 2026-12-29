#include "gd/level_loader.hpp"
#include "gd/replay.hpp"
#include "gd/simulation.hpp"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

// Minimal 5x7 uppercase/symbol bitmap font for crisp zero-dependency HUD rendering
const uint8_t* glyph5x7(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    static const std::array<uint8_t, 7> kBlank = {0, 0, 0, 0, 0, 0, 0};
    switch (ch) {
        case 'A': { static const uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'B': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g; }
        case 'C': { static const uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g; }
        case 'D': { static const uint8_t g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g; }
        case 'E': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g; }
        case 'F': { static const uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g; }
        case 'G': { static const uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}; return g; }
        case 'H': { static const uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'I': { static const uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case 'J': { static const uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g; }
        case 'K': { static const uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g; }
        case 'L': { static const uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g; }
        case 'M': { static const uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g; }
        case 'N': { static const uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g; }
        case 'O': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'P': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g; }
        case 'Q': { static const uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g; }
        case 'R': { static const uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g; }
        case 'S': { static const uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g; }
        case 'T': { static const uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case 'U': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'V': { static const uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g; }
        case 'W': { static const uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g; }
        case 'X': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g; }
        case 'Y': { static const uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g; }
        case 'Z': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g; }
        case '0': { static const uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g; }
        case '1': { static const uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case '2': { static const uint8_t g[7]={0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; return g; }
        case '3': { static const uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g; }
        case '4': { static const uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g; }
        case '5': { static const uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g; }
        case '6': { static const uint8_t g[7]={0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E}; return g; }
        case '7': { static const uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g; }
        case '8': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g; }
        case '9': { static const uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g; }
        case '.': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g; }
        case ',': { static const uint8_t g[7]={0x00,0x00,0x00,0x00,0x04,0x04,0x08}; return g; }
        case ':': { static const uint8_t g[7]={0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}; return g; }
        case '-': { static const uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g; }
        case '+': { static const uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g; }
        case '=': { static const uint8_t g[7]={0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g; }
        case '/': { static const uint8_t g[7]={0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g; }
        case '(': { static const uint8_t g[7]={0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g; }
        case ')': { static const uint8_t g[7]={0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g; }
        case '[': { static const uint8_t g[7]={0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g; }
        case ']': { static const uint8_t g[7]={0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g; }
        case '|': { static const uint8_t g[7]={0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        default: return kBlank.data();
    }
}

void drawText(SDL_Renderer* r, int x, int y, const std::string& text, int scale, SDL_Color col) {
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    int cx = x;
    for (char c : text) {
        const uint8_t* g = glyph5x7(c);
        for (int row = 0; row < 7; ++row) {
            for (int bit = 0; bit < 5; ++bit) {
                if (g[row] & (1 << (4 - bit))) {
                    SDL_Rect px{cx + bit * scale, y + row * scale, scale, scale};
                    SDL_RenderFillRect(r, &px);
                }
            }
        }
        cx += 6 * scale;
    }
}

const char* modeName(gd::GameMode m) {
    switch (m) {
        case gd::GameMode::Cube:   return "CUBE";
        case gd::GameMode::Ship:   return "SHIP";
        case gd::GameMode::Ball:   return "BALL";
        case gd::GameMode::Ufo:    return "UFO";
        case gd::GameMode::Wave:   return "WAVE";
        case gd::GameMode::Robot:  return "ROBOT";
        case gd::GameMode::Spider: return "SPIDER";
        case gd::GameMode::Swing:  return "SWING";
    }
    return "CUBE";
}

// Built-in showcase level demonstrating blocks, spikes, slopes, pads, orbs, moving platforms & dual
gd::Level buildPlaygroundLevel() {
    gd::Level lvl;
    lvl.startSpeed = gd::Speed::Normal;
    int id = 1;

    // Jump over spike, then smash through a Breakable brick block!
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Hazard, .position = {240, 105}, .width = 6, .height = 12});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Breakable, .position = {345, 105}, .width = 30, .height = 30});

    // Yellow pad -> elevated platform
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::YellowJumpPad, .position = {420, 93}, .width = 28, .height = 6});
    for (int i = 0; i < 4; ++i) {
        lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Solid, .position = {540.0f + i * 30.0f, 165}, .width = 30, .height = 30});
    }

    // Yellow orb mid-air
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::YellowJumpRing, .position = {760, 180}, .width = 36, .height = 36});

    // Uphill 45-deg slope ramp x2
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Slope, .position = {960, 105}, .width = 30, .height = 30, .slopeDir = gd::SlopeDirection::FloorUphill});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Slope, .position = {990, 135}, .width = 30, .height = 30, .slopeDir = gd::SlopeDirection::FloorUphill});

    // Moving platform (Group 1) lifted smoothly by a Move trigger at x=1020!
    gd::GameObject moveTrig;
    moveTrig.id = id++;
    moveTrig.type = gd::ObjectType::MoveTrigger;
    moveTrig.position = {1020, 150};
    moveTrig.moveTrigger = {
        .targetGroupId = 1,
        .offsetX = 0.0f,
        .offsetY = 90.0f,
        .duration = 0.7f,
        .easing = gd::EasingType::EaseInOut,
        .easingRate = 2.0f,
    };
    lvl.objects.push_back(moveTrig);

    for (int i = 0; i < 4; ++i) {
        gd::GameObject plat;
        plat.id = id++;
        plat.type = gd::ObjectType::Solid;
        plat.position = {1170.0f + i * 30.0f, 105.0f};
        plat.width = 30;
        plat.height = 30;
        plat.groups = {1};
        lvl.objects.push_back(plat);
    }

    // Ship portal + corridor obstacles (circular sawblade + 45-deg rotated OBB bar) + Dual portal + Solo portal
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::ShipPortal, .position = {1450, 180}, .width = 36, .height = 84});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Hazard, .position = {1630, 290}, .width = 56, .height = 56, .objectRadius = 28.0f});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Solid, .position = {1750, 135}, .width = 30, .height = 90});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Hazard, .position = {1875, 225}, .width = 56, .height = 10, .rotationDeg = 45.0f, .useOrientedBox = true});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::Solid, .position = {2000, 315}, .width = 30, .height = 90});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::CubePortal, .position = {2200, 180}, .width = 36, .height = 84});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::DualPortal, .position = {2350, 180}, .width = 30, .height = 75});
    lvl.objects.push_back({.id = id++, .type = gd::ObjectType::SoloPortal, .position = {2950, 180}, .width = 30, .height = 75});

    return lvl;
}

void drawFilledTriangle(SDL_Renderer* r, SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_Color col) {
    SDL_Vertex verts[3] = {
        {a, col, {0, 0}},
        {b, col, {0, 0}},
        {c, col, {0, 0}},
    };
    SDL_RenderGeometry(r, nullptr, verts, 3, nullptr, 0);
}

void drawFilledQuad(SDL_Renderer* r, const SDL_FPoint pts[4], SDL_Color fillCol, SDL_Color outlineCol) {
    drawFilledTriangle(r, pts[0], pts[1], pts[2], fillCol);
    drawFilledTriangle(r, pts[0], pts[2], pts[3], fillCol);
    SDL_SetRenderDrawColor(r, outlineCol.r, outlineCol.g, outlineCol.b, outlineCol.a);
    for (int i = 0; i < 4; ++i) {
        int j = (i + 1) % 4;
        SDL_RenderDrawLineF(r, pts[i].x, pts[i].y, pts[j].x, pts[j].y);
    }
}

void drawCircleFilled(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color col) {
    constexpr int kSegs = 24;
    SDL_FPoint center{cx, cy};
    SDL_FPoint prev{cx + radius, cy};
    for (int i = 1; i <= kSegs; ++i) {
        float ang = (static_cast<float>(i) / kSegs) * 6.2831853f;
        SDL_FPoint cur{cx + std::cos(ang) * radius, cy + std::sin(ang) * radius};
        drawFilledTriangle(r, center, prev, cur, col);
        prev = cur;
    }
}

void drawCircleOutline(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color col) {
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    constexpr int kSegs = 24;
    float prevX = cx + radius;
    float prevY = cy;
    for (int i = 1; i <= kSegs; ++i) {
        float ang = (static_cast<float>(i) / kSegs) * 6.2831853f;
        float nx = cx + std::cos(ang) * radius;
        float ny = cy + std::sin(ang) * radius;
        SDL_RenderDrawLineF(r, prevX, prevY, nx, ny);
        prevX = nx;
        prevY = ny;
    }
}

} // namespace

int main(int argc, char** argv) {
    gd::Level level;
    std::string title = "GD Physics Playground";
    std::string replayPath;
    int replayOffset = 0;

    try {
        std::vector<std::string> posArgs;
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--replay" && i + 1 < argc) {
                replayPath = argv[++i];
            } else if (a == "--offset" && i + 1 < argc) {
                replayOffset = std::stoi(argv[++i]);
            } else {
                posArgs.push_back(a);
            }
        }

        if (posArgs.size() >= 3 && posArgs[0] == "--local") {
            std::string datPath = posArgs[1];
            std::string selector = posArgs[2];
            bool isNum = !selector.empty() && std::all_of(selector.begin(), selector.end(), ::isdigit);
            auto loaded = isNum
                ? gd::loadLocalLevelByIndex(datPath, std::stoi(selector))
                : gd::loadLocalLevelByName(datPath, selector);
            level = std::move(loaded.level);
            title = loaded.name.empty() ? "Local Level" : loaded.name;
        } else if (!posArgs.empty() && posArgs[0] != "--demo") {
            auto loaded = gd::loadLevelFromFile(posArgs[0]);
            level = std::move(loaded.level);
            title = loaded.name;
        } else {
            level = buildPlaygroundLevel();
        }
    } catch (const std::exception& e) {
        std::cerr << "Error loading level: " << e.what() << "\n";
        return 1;
    }

    gd::Replay loadedReplay;
    bool hasReplay = false;
    if (!replayPath.empty()) {
        try {
            loadedReplay = gd::loadReplayFromFile(replayPath);
            hasReplay = true;
            title += " [REPLAY]";
        } catch (const std::exception& e) {
            std::cerr << "Error loading replay: " << e.what() << "\n";
            return 1;
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    constexpr int kWinW = 1280;
    constexpr int kWinH = 720;
    SDL_Window* win = SDL_CreateWindow(
        ("GD 2.2091 Physics Visualizer - " + title).c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        kWinW, kWinH, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!win || !ren) {
        std::cerr << "SDL create window/renderer failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    gd::Simulation sim(level);
    if (hasReplay) {
        sim.setInputs(loadedReplay.shiftedInputs(replayOffset));
    }
    std::deque<gd::Vec2> trail1, trail2;

    bool running = true;
    bool paused = false;
    bool showHitboxes = true;
    float simSpeed = 1.0f; // 1.0x, 0.25x, 0.1x
    float zoom = 2.0f;     // pixels per GD unit (30u block = 60px)

    float camX = 0.0f;
    float camY = 180.0f;

    bool p1JumpDown = false;
    bool p2JumpDown = false;
    bool leftDown = false;
    bool rightDown = false;

    uint64_t lastPerf = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

    auto doReset = [&]() {
        sim.reset();
        if (hasReplay) {
            sim.setInputs(loadedReplay.shiftedInputs(replayOffset));
        }
        trail1.clear();
        trail2.clear();
        p1JumpDown = p2JumpDown = leftDown = rightDown = false;
        camX = sim.player1().position.x;
        camY = sim.player1().position.y + 40.0f;
    };

    auto recordTrails = [&]() {
        trail1.push_back(sim.player1().position);
        if (trail1.size() > 360) trail1.pop_front();
        if (sim.isDualMode()) {
            trail2.push_back(sim.player2().position);
            if (trail2.size() > 360) trail2.pop_front();
        }
    };

    auto applyButton = [&](bool down, gd::PlayerButton btn, bool p2 = false) {
        if (!level.twoPlayerMode || !p2) {
            if (down) sim.player1().pushButton(btn);
            else      sim.player1().releaseButton(btn);
        }
        if (sim.isDualMode() && (!level.twoPlayerMode || p2)) {
            if (down) sim.player2().pushButton(btn);
            else      sim.player2().releaseButton(btn);
        }
    };

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                switch (ev.key.keysym.sym) {
                    case SDLK_ESCAPE: running = false; break;
                    case SDLK_r: doReset(); break;
                    case SDLK_p: paused = !paused; break;
                    case SDLK_h: showHitboxes = !showHitboxes; break;
                    case SDLK_1: simSpeed = 1.0f; break;
                    case SDLK_2: simSpeed = 0.25f; break;
                    case SDLK_3: simSpeed = 0.1f; break;
                    case SDLK_EQUALS: case SDLK_PLUS: zoom = std::min(4.0f, zoom + 0.25f); break;
                    case SDLK_MINUS: zoom = std::max(0.75f, zoom - 0.25f); break;
                    case SDLK_PERIOD:
                    case SDLK_n:
                        if (paused && !sim.isDead()) {
                            sim.stepTick();
                            recordTrails();
                        }
                        break;
                    case SDLK_COMMA:
                        if (paused && !sim.isDead()) {
                            for (int i = 0; i < 4 && !sim.isDead(); ++i) {
                                sim.stepTick();
                                recordTrails();
                            }
                        }
                        break;
                    case SDLK_SPACE:
                    case SDLK_UP:
                    case SDLK_w:
                        if (!p1JumpDown) {
                            p1JumpDown = true;
                            applyButton(true, gd::PlayerButton::Jump, false);
                        }
                        break;
                    case SDLK_RSHIFT:
                        if (!p2JumpDown) {
                            p2JumpDown = true;
                            applyButton(true, gd::PlayerButton::Jump, true);
                        }
                        break;
                    case SDLK_a:
                    case SDLK_LEFT:
                        if (!leftDown) {
                            leftDown = true;
                            applyButton(true, gd::PlayerButton::Left, false);
                        }
                        break;
                    case SDLK_d:
                    case SDLK_RIGHT:
                        if (!rightDown) {
                            rightDown = true;
                            applyButton(true, gd::PlayerButton::Right, false);
                        }
                        break;
                    default: break;
                }
            } else if (ev.type == SDL_KEYUP) {
                switch (ev.key.keysym.sym) {
                    case SDLK_SPACE:
                    case SDLK_UP:
                    case SDLK_w:
                        if (p1JumpDown) {
                            p1JumpDown = false;
                            applyButton(false, gd::PlayerButton::Jump, false);
                        }
                        break;
                    case SDLK_RSHIFT:
                        if (p2JumpDown) {
                            p2JumpDown = false;
                            applyButton(false, gd::PlayerButton::Jump, true);
                        }
                        break;
                    case SDLK_a:
                    case SDLK_LEFT:
                        if (leftDown) {
                            leftDown = false;
                            applyButton(false, gd::PlayerButton::Left, false);
                        }
                        break;
                    case SDLK_d:
                    case SDLK_RIGHT:
                        if (rightDown) {
                            rightDown = false;
                            applyButton(false, gd::PlayerButton::Right, false);
                        }
                        break;
                    default: break;
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                if (ev.button.button == SDL_BUTTON_LEFT && !p1JumpDown) {
                    p1JumpDown = true;
                    applyButton(true, gd::PlayerButton::Jump, false);
                } else if (ev.button.button == SDL_BUTTON_RIGHT && !p2JumpDown) {
                    p2JumpDown = true;
                    applyButton(true, gd::PlayerButton::Jump, true);
                }
            } else if (ev.type == SDL_MOUSEBUTTONUP) {
                if (ev.button.button == SDL_BUTTON_LEFT && p1JumpDown) {
                    p1JumpDown = false;
                    applyButton(false, gd::PlayerButton::Jump, false);
                } else if (ev.button.button == SDL_BUTTON_RIGHT && p2JumpDown) {
                    p2JumpDown = false;
                    applyButton(false, gd::PlayerButton::Jump, true);
                }
            }
        }

        uint64_t now = SDL_GetPerformanceCounter();
        double frameDt = std::min(0.05, static_cast<double>(now - lastPerf) / perfFreq);
        lastPerf = now;

        if (!paused && !sim.isDead()) {
            int ticks = sim.update(static_cast<float>(frameDt * simSpeed));
            if (ticks > 0) {
                recordTrails();
            }
        }

        int winW = kWinW, winH = kWinH;
        SDL_GetWindowSize(win, &winW, &winH);

        // Smooth camera tracking
        float targetCamX = sim.player1().position.x + 120.0f;
        float targetCamY = sim.hasPortalBounds()
            ? (sim.minPortalY() + sim.maxPortalY()) * 0.5f
            : std::max(180.0f, sim.player1().position.y + 30.0f);
        camX += (targetCamX - camX) * 0.25f;
        camY += (targetCamY - camY) * 0.12f;

        auto toScreenX = [&](float wx) { return (wx - camX) * zoom + winW * 0.5f; };
        auto toScreenY = [&](float wy) { return winH * 0.5f - (wy - camY) * zoom; };

        // Background
        SDL_SetRenderDrawColor(ren, 16, 20, 32, 255);
        SDL_RenderClear(ren);

        // Background 30-unit GD grid
        SDL_SetRenderDrawColor(ren, 28, 34, 52, 255);
        float minVisX = camX - (winW * 0.5f) / zoom;
        float maxVisX = camX + (winW * 0.5f) / zoom;
        float minVisY = camY - (winH * 0.5f) / zoom;
        float maxVisY = camY + (winH * 0.5f) / zoom;

        for (float gx = std::floor(minVisX / 30.0f) * 30.0f; gx <= maxVisX; gx += 30.0f) {
            float sx = toScreenX(gx);
            SDL_RenderDrawLineF(ren, sx, 0.0f, sx, static_cast<float>(winH));
        }
        for (float gy = std::floor(minVisY / 30.0f) * 30.0f; gy <= maxVisY; gy += 30.0f) {
            float sy = toScreenY(gy);
            SDL_RenderDrawLineF(ren, 0.0f, sy, static_cast<float>(winW), sy);
        }

        // Ground (y <= 90)
        float groundSy = toScreenY(gd::kGroundTopY);
        if (groundSy < winH) {
            SDL_FRect gr{0.0f, groundSy, static_cast<float>(winW), static_cast<float>(winH) - groundSy};
            SDL_SetRenderDrawColor(ren, 24, 48, 86, 255);
            SDL_RenderFillRectF(ren, &gr);
            SDL_SetRenderDrawColor(ren, 90, 170, 255, 255);
            SDL_RenderDrawLineF(ren, 0.0f, groundSy, static_cast<float>(winW), groundSy);
        }

        // Portal corridor lines (minPortalY / maxPortalY)
        if (sim.hasPortalBounds()) {
            float topSy = toScreenY(sim.maxPortalY());
            float botSy = toScreenY(sim.minPortalY());
            SDL_SetRenderDrawColor(ren, 255, 190, 60, 220);
            SDL_RenderDrawLineF(ren, 0.0f, topSy, static_cast<float>(winW), topSy);
            SDL_RenderDrawLineF(ren, 0.0f, botSy, static_cast<float>(winW), botSy);
        }

        // Render visible objects
        for (const auto& obj : sim.objects()) {
            if (obj.isDisabled()) {
                continue;
            }
            gd::Rect br = obj.broadphaseRect();
            if (br.maxX() < minVisX - 60.0f || br.minX() > maxVisX + 60.0f) {
                continue;
            }
            if (br.maxY() < minVisY - 60.0f || br.minY() > maxVisY + 60.0f) {
                continue;
            }

            gd::Rect r = obj.rect();
            float sx = toScreenX(r.minX());
            float sy = toScreenY(r.maxY());
            float sw = r.width * zoom;
            float sh = r.height * zoom;
            SDL_FRect sr{sx, sy, sw, sh};

            auto drawBoxOrOBB = [&](SDL_Color fillCol, SDL_Color outCol) {
                if (obj.useOrientedBox) {
                    gd::OBB2D obb = obj.orientedBox();
                    SDL_FPoint pts[4];
                    for (int i = 0; i < 4; ++i) {
                        pts[i] = {toScreenX(obb.corners[i].x), toScreenY(obb.corners[i].y)};
                    }
                    drawFilledQuad(ren, pts, fillCol, outCol);
                } else {
                    SDL_SetRenderDrawColor(ren, fillCol.r, fillCol.g, fillCol.b, fillCol.a);
                    SDL_RenderFillRectF(ren, &sr);
                    SDL_SetRenderDrawColor(ren, outCol.r, outCol.g, outCol.b, outCol.a);
                    SDL_RenderDrawRectF(ren, &sr);
                }
            };

            switch (obj.type) {
                case gd::ObjectType::Solid: {
                    bool moved = !obj.groups.empty();
                    drawBoxOrOBB(
                        SDL_Color{moved ? static_cast<Uint8>(60) : static_cast<Uint8>(40),
                                  moved ? static_cast<Uint8>(130) : static_cast<Uint8>(95),
                                  moved ? static_cast<Uint8>(210) : static_cast<Uint8>(170), 200},
                        SDL_Color{150, 210, 255, 255}
                    );
                    break;
                }
                case gd::ObjectType::Breakable: {
                    drawBoxOrOBB(SDL_Color{195, 110, 50, 210}, SDL_Color{255, 190, 115, 255});
                    if (!obj.useOrientedBox) {
                        SDL_SetRenderDrawColor(ren, 255, 190, 115, 160);
                        SDL_RenderDrawLineF(ren, sx + 3, sy + 3, sx + sw - 3, sy + sh - 3);
                        SDL_RenderDrawLineF(ren, sx + sw - 3, sy + 3, sx + 3, sy + sh - 3);
                    }
                    break;
                }
                case gd::ObjectType::Hazard: {
                    if (obj.objectRadius > 0.0f) {
                        float cx = toScreenX(obj.position.x);
                        float cy = toScreenY(obj.position.y);
                        float rad = obj.objectRadius * zoom;
                        drawCircleFilled(ren, cx, cy, rad, SDL_Color{235, 55, 70, 165});
                        drawCircleOutline(ren, cx, cy, rad, SDL_Color{255, 160, 160, 255});
                    } else {
                        drawBoxOrOBB(SDL_Color{235, 55, 70, 210}, SDL_Color{255, 150, 150, 255});
                    }
                    break;
                }
                case gd::ObjectType::Slope: {
                    SDL_Color sc = obj.slopeIsHazard ? SDL_Color{230, 50, 65, 210} : SDL_Color{75, 175, 230, 200};
                    SDL_FPoint tl{sx, sy}, tr{sx + sw, sy}, bl{sx, sy + sh}, br{sx + sw, sy + sh};
                    if (obj.slopeDir == gd::SlopeDirection::FloorUphill)         drawFilledTriangle(ren, bl, br, tr, sc);
                    else if (obj.slopeDir == gd::SlopeDirection::FloorDownhill)  drawFilledTriangle(ren, bl, br, tl, sc);
                    else if (obj.slopeDir == gd::SlopeDirection::CeilingDownhill)drawFilledTriangle(ren, tl, tr, br, sc);
                    else                                                         drawFilledTriangle(ren, tl, tr, bl, sc);
                    break;
                }
                case gd::ObjectType::YellowJumpPad:
                case gd::ObjectType::PinkJumpPad:
                case gd::ObjectType::RedJumpPad:
                case gd::ObjectType::GravityPad:
                case gd::ObjectType::SpiderPad: {
                    SDL_Color pc = {255, 220, 40, 255};
                    if (obj.type == gd::ObjectType::PinkJumpPad) pc = {255, 100, 220, 255};
                    else if (obj.type == gd::ObjectType::RedJumpPad) pc = {255, 65, 50, 255};
                    else if (obj.type == gd::ObjectType::GravityPad) pc = {70, 210, 255, 255};
                    else if (obj.type == gd::ObjectType::SpiderPad)  pc = {190, 90, 255, 255};
                    SDL_SetRenderDrawColor(ren, pc.r, pc.g, pc.b, pc.a);
                    SDL_RenderFillRectF(ren, &sr);
                    break;
                }
                case gd::ObjectType::YellowJumpRing:
                case gd::ObjectType::PinkJumpRing:
                case gd::ObjectType::RedJumpRing:
                case gd::ObjectType::GravityRing:
                case gd::ObjectType::GreenRing:
                case gd::ObjectType::DropRing:
                case gd::ObjectType::DashRing:
                case gd::ObjectType::GravityDashRing:
                case gd::ObjectType::SpiderOrb: {
                    SDL_Color oc = {255, 230, 50, 255};
                    if (obj.type == gd::ObjectType::PinkJumpRing)         oc = {255, 100, 220, 255};
                    else if (obj.type == gd::ObjectType::RedJumpRing)     oc = {255, 65, 50, 255};
                    else if (obj.type == gd::ObjectType::GravityRing)     oc = {70, 210, 255, 255};
                    else if (obj.type == gd::ObjectType::GreenRing)       oc = {70, 240, 110, 255};
                    else if (obj.type == gd::ObjectType::DropRing)        oc = {210, 210, 220, 255};
                    else if (obj.type == gd::ObjectType::DashRing)        oc = {80, 255, 140, 255};
                    else if (obj.type == gd::ObjectType::GravityDashRing) oc = {255, 90, 240, 255};
                    else if (obj.type == gd::ObjectType::SpiderOrb)       oc = {190, 90, 255, 255};
                    drawCircleOutline(ren, sx + sw * 0.5f, sy + sh * 0.5f, sw * 0.45f, oc);
                    drawCircleOutline(ren, sx + sw * 0.5f, sy + sh * 0.5f, sw * 0.30f, oc);
                    break;
                }
                case gd::ObjectType::MoveTrigger:
                case gd::ObjectType::ToggleTrigger:
                case gd::ObjectType::SpawnTrigger:
                case gd::ObjectType::RotateTrigger:
                case gd::ObjectType::ReverseTrigger:
                case gd::ObjectType::TimeWarpTrigger: {
                    if (showHitboxes) {
                        float tx = toScreenX(obj.position.x);
                        SDL_Color tc = {255, 160, 40, 200};
                        if (obj.type == gd::ObjectType::ToggleTrigger)        tc = {255, 90, 90, 200};
                        else if (obj.type == gd::ObjectType::SpawnTrigger)    tc = {180, 120, 255, 200};
                        else if (obj.type == gd::ObjectType::RotateTrigger)   tc = {80, 230, 255, 200};
                        else if (obj.type == gd::ObjectType::TimeWarpTrigger) tc = {100, 255, 150, 200};
                        else if (obj.type == gd::ObjectType::ReverseTrigger)  tc = {255, 110, 210, 200};
                        if (!obj.touchTriggered && !obj.spawnTriggered) {
                            SDL_SetRenderDrawColor(ren, tc.r, tc.g, tc.b, 80);
                            SDL_RenderDrawLineF(ren, tx, 0.0f, tx, static_cast<float>(winH));
                        }
                        SDL_SetRenderDrawColor(ren, tc.r, tc.g, tc.b, tc.a);
                        SDL_RenderDrawRectF(ren, &sr);
                    }
                    break;
                }
                case gd::ObjectType::DBlock:
                case gd::ObjectType::JBlock:
                case gd::ObjectType::SBlock:
                case gd::ObjectType::HBlock: {
                    if (showHitboxes) {
                        SDL_SetRenderDrawColor(ren, 200, 200, 255, 120);
                        SDL_RenderDrawRectF(ren, &sr);
                    }
                    break;
                }
                default: {
                    // Portals
                    SDL_Color pc = {180, 120, 255, 140};
                    if (obj.type == gd::ObjectType::DualPortal || obj.type == gd::ObjectType::SoloPortal) pc = {255, 160, 40, 170};
                    else if (obj.type == gd::ObjectType::SpeedPortal) pc = {60, 255, 200, 150};
                    else if (obj.type == gd::ObjectType::InverseGravityPortal) pc = {255, 220, 50, 160};
                    else if (obj.type == gd::ObjectType::NormalGravityPortal)  pc = {60, 180, 255, 160};
                    SDL_SetRenderDrawColor(ren, pc.r, pc.g, pc.b, pc.a);
                    SDL_RenderFillRectF(ren, &sr);
                    SDL_SetRenderDrawColor(ren, 255, 255, 255, 220);
                    SDL_RenderDrawRectF(ren, &sr);
                    break;
                }
            }
        }

        // Draw trails
        auto drawTrail = [&](const std::deque<gd::Vec2>& tr, SDL_Color col) {
            if (tr.size() < 2) return;
            SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
            for (size_t i = 1; i < tr.size(); ++i) {
                SDL_RenderDrawLineF(ren, toScreenX(tr[i - 1].x), toScreenY(tr[i - 1].y),
                                         toScreenX(tr[i].x),     toScreenY(tr[i].y));
            }
        };
        drawTrail(trail1, {80, 255, 120, 180});
        if (sim.isDualMode()) {
            drawTrail(trail2, {80, 220, 255, 180});
        }

        // Draw players (outer hitbox + lethal inner 0.3x hitbox)
        auto drawPlayer = [&](const gd::Player& p, SDL_Color fillCol) {
            gd::Rect outR = p.outerRect();
            SDL_FRect sr{toScreenX(outR.minX()), toScreenY(outR.maxY()), outR.width * zoom, outR.height * zoom};
            SDL_SetRenderDrawColor(ren, fillCol.r, fillCol.g, fillCol.b, 220);
            SDL_RenderFillRectF(ren, &sr);
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            SDL_RenderDrawRectF(ren, &sr);

            if (showHitboxes) {
                gd::Rect inR = p.innerRect();
                SDL_FRect isr{toScreenX(inR.minX()), toScreenY(inR.maxY()), inR.width * zoom, inR.height * zoom};
                SDL_SetRenderDrawColor(ren, 255, 40, 60, 230);
                SDL_RenderDrawRectF(ren, &isr);
            }
        };

        drawPlayer(sim.player1(), sim.isDead() ? SDL_Color{255, 60, 60, 255} : SDL_Color{70, 235, 100, 255});
        if (sim.isDualMode()) {
            drawPlayer(sim.player2(), sim.isDead() ? SDL_Color{255, 60, 60, 255} : SDL_Color{60, 200, 255, 255});
        }

        // HUD bar
        SDL_Rect hudBg{10, 10, 690, 56};
        SDL_SetRenderDrawColor(ren, 10, 12, 20, 210);
        SDL_RenderFillRect(ren, &hudBg);
        SDL_SetRenderDrawColor(ren, 70, 90, 130, 255);
        SDL_RenderDrawRect(ren, &hudBg);

        std::ostringstream line1;
        line1 << "TICK:" << sim.tickIndex()
              << "  X:" << std::fixed << std::setprecision(1) << sim.player1().position.x
              << "  Y:" << sim.player1().position.y
              << "  VY:" << std::setprecision(2) << sim.player1().yVelocity
              << "  " << modeName(sim.player1().mode)
              << (sim.isDualMode() ? " [DUAL]" : "")
              << (sim.isDead() ? " [DEAD]" : (paused ? " [PAUSED]" : ""));
        drawText(ren, 18, 18, line1.str(), 2, sim.isDead() ? SDL_Color{255, 90, 90, 255} : SDL_Color{230, 240, 255, 255});

        drawText(ren, 18, 42,
                 "SPACE/CLICK:JUMP  P:PAUSE  .:STEP1  ,:STEP4  1/2/3:SPEED  H:HITBOX  R:RESET",
                 1, SDL_Color{150, 175, 210, 255});

        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

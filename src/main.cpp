#include "gd/level_loader.hpp"
#include "gd/simulation.hpp"

#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--local") {
        auto entries = gd::listLocalLevelsDat(argv[2]);
        std::cout << "Found " << entries.size() << " local levels in " << argv[2] << ":\n";
        for (size_t i = 0; i < std::min<size_t>(entries.size(), 25); ++i) {
            std::cout << "  [" << entries[i].index << "] " << entries[i].name << "\n";
        }
        return 0;
    }

    if (argc >= 2) {
        auto loaded = gd::loadLevelFromFile(argv[1]);
        std::cout << "Loaded level: " << loaded.name << "\n"
                  << "  Total objects in file: " << loaded.totalParsedObjects << "\n"
                  << "  Physics objects loaded: " << loaded.level.objects.size() << "\n"
                  << "  Decoration skipped: " << loaded.skippedDecorationObjects << "\n"
                  << "  Platformer: " << (loaded.level.isPlatformer ? "yes" : "no") << "\n";

        gd::Simulation sim(loaded.level);
        std::vector<gd::TickSnapshot> trace;
        sim.runTicks(2400, &trace); // up to 10 seconds at 240 Hz

        std::cout << std::fixed << std::setprecision(2);
        std::cout << "Simulated " << trace.size() << " ticks (" << sim.totalTime() << "s): "
                  << "final=(" << sim.player().position.x << ", " << sim.player().position.y << ") "
                  << (sim.player().isDead ? "[DEAD]" : "[ALIVE]") << "\n";
        return 0;
    }

    // Default quick demo
    gd::Level level;
    level.startSpeed = gd::Speed::Normal;
    level.objects.push_back(gd::GameObject{
        .id = 1,
        .type = gd::ObjectType::Solid,
        .position = {180.0f, 105.0f},
        .width = 30.0f,
        .height = 30.0f,
    });

    gd::Simulation sim(level);
    sim.setInputs({
        {.tick = 20, .isPush = true,  .button = gd::PlayerButton::Jump},
        {.tick = 40, .isPush = false, .button = gd::PlayerButton::Jump},
    });

    std::vector<gd::TickSnapshot> trace;
    sim.runTicks(200, &trace);

    float maxY = 0.0f;
    for (const auto& s : trace) {
        if (s.y > maxY) maxY = s.y;
    }

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "Simulated " << trace.size() << " ticks at 240 Hz\n";
    std::cout << "Peak Y: " << maxY << " (delta above ground: " << (maxY - 105.0f) << " units)\n";
    std::cout << "Usage:\n"
              << "  gd_sim_demo <level.txt | level.gmd>\n"
              << "  gd_sim_demo --local <CCLocalLevels.dat>\n";
    return 0;
}

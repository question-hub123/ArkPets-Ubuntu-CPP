#include "PetApp.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

static void printUsage(const char *prog) {
    std::cout << "Usage: " << prog << " [options]\n"
              << "  --skin <N>           Initial skin index, 1-based (default: 1)\n"
              << "  --scale <float>      Scale factor 0.4~2.5 (default: 1.0)\n"
              << "  --fps <int>          Target FPS (default: 60)\n"
              << "  --margin-bottom <px> Bottom margin above dock/panel (default: 0)\n"
              << "  --no-walk            Disable automatic walking\n"
              << "  --models <dir>       Path to models directory (default: models)\n"
              << "  -h, --help           Show this help\n";
}

int main(int argc, char **argv) {
    PetConfig cfg;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--skin") && i + 1 < argc) {
            cfg.skinIndex = std::atoi(argv[++i]) - 1;
        } else if ((arg == "--scale") && i + 1 < argc) {
            cfg.scale = std::atof(argv[++i]);
        } else if ((arg == "--fps") && i + 1 < argc) {
            cfg.fps = std::atoi(argv[++i]);
        } else if ((arg == "--margin-bottom") && i + 1 < argc) {
            cfg.marginBottom = std::atoi(argv[++i]);
        } else if (arg == "--no-walk") {
            cfg.allowWalk = false;
        } else if ((arg == "--models") && i + 1 < argc) {
            cfg.modelsDir = argv[++i];
        } else if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        }
    }

    PetApp app(cfg);
    if (!app.init()) {
        return 1;
    }
    app.run();
    return 0;
}

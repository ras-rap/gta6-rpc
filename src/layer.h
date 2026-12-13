#pragma once

#include <string>

// Which layer (VIctory, larp, VODKA, darner, ...) runs the game, its own version, and the game build.
struct LayerInfo {
    std::string name;       // "larp", "VIctory", "darner"; empty when ViceHook did not say
    std::string detail;     // ViceHook's own line, for the log
    std::string version;    // file version of the layer's exe, "0.5.5"; empty when unknown
    std::string gameBuild;  // "1.0.2.1" for the Xbox Series build this plugin targets
};

LayerInfo DetectLayer();

#pragma once

#include <string>

// Which layer (VIctory, larp, VODKA, darner, foxhound) runs the game, its own version, and the game build.
struct LayerInfo {
    std::string name;       // the layer's own words, before the parenthesis of ViceHook's line
    std::string detail;     // ViceHook's whole line, for the log
    std::string label;      // the layer's project name for the presence button; empty when it has no page to link
    std::string url;        // where the button goes; empty when there is no button
    std::string version;    // file version of the layer's exe, "0.7.0"; empty when unknown
    std::string gameBuild;  // "1.0.2.1" for the Xbox Series build this plugin targets
};

LayerInfo DetectLayer();

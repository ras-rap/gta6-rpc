#pragma once

#include <windows.h>
#include <cstdint>

// ViceHook exports looked up at runtime so the plugin also loads under builds that predate them: an import
// that the loaded ViceHook.dll does not have would stop the whole DLL from loading.
namespace vhapi {

using GetLayerNameFn = int (*)(char* out, int cap);
using FlowRunFn = int (*)(const char* line, char* out, int cap);
using GetGameVersionFn = uint32_t (*)();

// ViceHook's own struct (main.h): the flow controller's state.
struct FlowState {
    BOOL running;
    BOOL ticking;  // FALSE while the game holds the runner, which it does for as long as a mission is in progress
    BOOL busy;
    int activeNodes;
};

using GetFlowStateFn = BOOL (*)(FlowState* out);
using GetFlowActiveNodesFn = int (*)(uint32_t* out, int cap);
using MoneyGetFn = int64_t (*)(int which);

void Load();

extern GetLayerNameFn getLayerName;              // since 0.7.0
extern FlowRunFn flowRun;                        // since 0.6.0
extern GetGameVersionFn getGameVersion;
extern GetFlowStateFn getFlowState;              // since 0.10.0
extern GetFlowActiveNodesFn getFlowActiveNodes;  // since 0.10.0
extern MoneyGetFn moneyGet;                      // since 0.18.0

}  // namespace vhapi

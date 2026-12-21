#include "vhapi.h"

#include "main.h"

namespace vhapi {

GetLayerNameFn getLayerName = nullptr;
FlowRunFn flowRun = nullptr;
GetGameVersionFn getGameVersion = nullptr;
GetFlowStateFn getFlowState = nullptr;
GetFlowActiveNodesFn getFlowActiveNodes = nullptr;
MoneyGetFn moneyGet = nullptr;

void Load() {
    HMODULE hook = GetModuleHandleW(L"ViceHook.dll");
    if (!hook) return;
    getLayerName = reinterpret_cast<GetLayerNameFn>(GetProcAddress(hook, "getLayerName"));
    flowRun = reinterpret_cast<FlowRunFn>(GetProcAddress(hook, "flowRun"));
    getGameVersion = reinterpret_cast<GetGameVersionFn>(GetProcAddress(hook, "getGameVersion"));
    getFlowState = reinterpret_cast<GetFlowStateFn>(GetProcAddress(hook, "getFlowState"));
    getFlowActiveNodes = reinterpret_cast<GetFlowActiveNodesFn>(GetProcAddress(hook, "getFlowActiveNodes"));
    moneyGet = reinterpret_cast<MoneyGetFn>(GetProcAddress(hook, "moneyGet"));
}

}  // namespace vhapi

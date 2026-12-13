#include <windows.h>

// A stand-in for a layer's exe: the smoke test builds this as larp.exe and loads it, so the plugin's file-version
// lookup has something named like a layer to find. Never shipped.
extern "C" __declspec(dllexport) int LarpStub() { return 0; }

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }

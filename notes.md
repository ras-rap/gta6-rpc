**1.3.0** names the mission you are playing and replaces the clock with chapter and cash.

```
Playing Grand Theft Auto VI
Jason · VODKA 0.8.1
Tourist Trap · Chapter 1 · $6,234 · 3/148 missions
[ VODKA 0.8.1 ]
```

- **Missions by name.** A mission is shown only while ViceHook's `getFlowState` says the game holds the story flow
  (`ticking` FALSE, which it does for as long as a mission runs), and then the name is picked from the active story
  nodes: the one whose `flow guid` reports its content listening for a result, else the earliest Story-kind node. Every
  pick is logged (`GTA6RPC: mission <title> (node 0x…, listening N, kind)`) so a wrong one can be diagnosed from
  `ViceHook.log`. Needs ViceHook 0.10.0 or newer for `getFlowState`; older hosts fall back to no mission line.
- **Clock removed.** It read like a session timer; Discord draws the session's own elapsed time from the start
  timestamp anyway.
- **Chapter and cash.** `Chapter N` is the highest chapter with a finished mission; `$6,234` is ViceHook's `moneyGet`
  (wallet plus the two bank accounts, stash left out).
- **Layer name.** ViceHook 0.11+ now reports `VISE (vodka.exe)`, which resolves to the VODKA family; the card says
  `VODKA 0.8.1`.
- Still no time played: the game keeps none that a script can read, so the card shows none.

Install is unchanged: `GTA6RPC.asi` into `plugins` (VISE) or the layer's `mods` folder (ViceHook). The Discord
application id is compiled in, so players set nothing up.

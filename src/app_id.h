#pragma once

// The Discord application this build ships with, so players do not need a developer app of their own:
//
//     build.bat 123456789012345678
//
// writes that id in at build time (it lands here as GTA6RPC_APP_ID). Empty means a player has to put their own id in
// GTA6RPC.ini before anything is shown. An id is public: it travels in the handshake on every player's PC anyway.
#ifndef GTA6RPC_APP_ID
#define GTA6RPC_APP_ID ""
#endif

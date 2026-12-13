#pragma once

// The local Discord client's IPC pipes. The smoke test builds its own copy of the plugin with GTA6RPC_TEST_PIPES so it
// talks to its stand-in server instead of a real Discord running in the same session.
#ifdef GTA6RPC_TEST_PIPES
#define GTA6RPC_PIPE_PATH L"\\\\.\\pipe\\gta6rpc-test-%d"
#else
#define GTA6RPC_PIPE_PATH L"\\\\.\\pipe\\discord-ipc-%d"
#endif

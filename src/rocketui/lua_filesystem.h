#ifndef KISAKSTRIKE_ROCKET_LUA_FILESYSTEM_H
#define KISAKSTRIKE_ROCKET_LUA_FILESYSTEM_H

struct lua_State;

namespace RocketLua
{
// Points package.path at the mod-relative "luascripts" and "rocketui"
// directories and installs a searcher that resolves Lua modules through
// g_pFullFileSystem (so scripts are looked up in the mod folder and its
// search paths instead of the OS CWD).
void ConfigurePackage(lua_State *L);

// Reads a whole file through g_pFullFileSystem.
// On success the caller owns *data and must free() it.
bool ReadFile(const char *filepath, const char *pathID, char **data, int *size);

enum class RunFileResult
{
	Success,
	NotFound,
	CompileError,
	RuntimeError,
};

// Loads and executes a file through g_pFullFileSystem. While the chunk runs,
// its directory is added to package.path so require() can find sibling files.
// On CompileError or RuntimeError the error message is pushed onto the stack.
RunFileResult RunFile(lua_State *L, const char *filepath, const char *pathID);
} // namespace RocketLua

#endif // KISAKSTRIKE_ROCKET_LUA_FILESYSTEM_H

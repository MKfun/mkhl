#include "luamanager.h"
#include "lua_filesystem.h"

#include <lua.hpp>

#include <tier2/tier2.h>

lua_State *gLuaState = nullptr;

extern cl_enginefunc_t gEngfuncs;

namespace
{
int Lua_ClientGetEngineAPI(lua_State *L)
{
	lua_pushlightuserdata(L, &gEngfuncs);
	return 1;
}
} // namespace

void CLuaManager::initLua(lua_State *&state)
{
	if (!state)
	{
		state = luaL_newstate();

		if (!state)
		{
			ConPrintf(ConColor::Red, "LuaJIT error.\n");
			return;
		}
		luaL_openlibs(state);
	}

	// The state can be owned by rocketui (GameUI initialises it first).
	// Always configure the package path/searcher, even if it already exists.
	RocketLua::ConfigurePackage(state);

	// Fallback if rocketui was not loaded (e.g. standalone client Lua).
	lua_getglobal(state, "rocketui_get_engine_api");
	bool hasEngineGetter = lua_isfunction(state, -1) != 0;
	lua_pop(state, 1);
	if (!hasEngineGetter)
		lua_register(state, "rocketui_get_engine_api", Lua_ClientGetEngineAPI);
}

void CLuaManager::shutdownLua(lua_State *&state)
{
	// rocketui owns the state; it is closed when the module shuts down.
	// Do not close it here, otherwise RmlUI outlives its Lua state.
	state = nullptr;
}

void CLuaManager::loadFile(lua_State *&state, const char *relativePath, const char *pathID = "GAME")
{
	switch (RocketLua::RunFile(state, relativePath, pathID))
	{
	case RocketLua::RunFileResult::Success:
		break;
	case RocketLua::RunFileResult::NotFound:
		ConPrintf("Lua error: could not open %s\n", relativePath ? relativePath : "(null)");
		break;
	case RocketLua::RunFileResult::CompileError:
	{
		const char *err = lua_tostring(state, -1);
		ConPrintf("Lua error %s\n", err ? err : "unknown");
		lua_pop(state, 1);
		break;
	}
	case RocketLua::RunFileResult::RuntimeError:
	{
		const char *err = lua_tostring(state, -1);
		ConPrintf("Lua runtime error: %s\n", err ? err : "unknown");
		lua_pop(state, 1);
		break;
	}
	}
}

CON_COMMAND(lua_dostring, "Evaluate lua line")
{
	if (!gLuaState)
	{
		ConPrintf(ConColor::Yellow, "Lua wasnt initialized (properly or not)!\n");
		return;
	}

	int argc = gEngfuncs.Cmd_Argc();
	if (argc < 2)
	{
		ConPrintf("Usage: lua_dostring <lua code>");
		return;
	}

	char luaCode[4096];
	luaCode[0] = '\0';
	for (int i = 1; i < argc; ++i)
	{
		const char *arg = gEngfuncs.Cmd_Argv(i);
		if (!arg)
			continue;
		if (i > 1)
			strncat(luaCode, " ", sizeof(luaCode) - strlen(luaCode) - 1);
		strncat(luaCode, arg, sizeof(luaCode) - strlen(luaCode) - 1);
	}

	if (luaL_dostring(gLuaState, luaCode) != 0)
	{
		const char *err = lua_tostring(gLuaState, -1);
		ConPrintf(ConColor::Red, "Lua error: %s\n", err ? err : "unknown");
		lua_pop(gLuaState, 1);
	}
}

CON_COMMAND(lua_dofile, "Run .lua file")
{
	if (!gLuaState)
	{
		ConPrintf(ConColor::Yellow, "Lua wasnt initialized (properly or not)!\n");
		return;
	}

	int argc = gEngfuncs.Cmd_Argc();
	if (argc < 2)
	{
		ConPrintf("Usage: lua_dofile <lua file in gamedir>\n");
		return;
	}

	CLuaManager::loadFile(gLuaState, gEngfuncs.Cmd_Argv(1));
}

DLL_EXPORT cl_enginefunc_t *GetEngineAPI()
{
	return &gEngfuncs;
}

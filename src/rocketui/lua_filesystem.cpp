#include "lua_filesystem.h"

#include "FileSystem.h"
#include "tier2/tier2.h"

#include <lua.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
const char *const kLuaSearchPath = "luascripts/?.lua;luascripts/?/init.lua;rocketui/?.lua;rocketui/?/init.lua";
const char *const kSearcherRegistryKey = "rocket_lua_filesystem_searcher";
const char *const kSearchersStyleRegistryKey = "rocket_lua_filesystem_uses_searchers";

bool UsesSearchersStyle(lua_State *L)
{
	lua_getfield(L, LUA_REGISTRYINDEX, kSearchersStyleRegistryKey);
	bool result = lua_toboolean(L, -1) != 0;
	lua_pop(L, 1);
	return result;
}

void PushSearchError(lua_State *L, const char *errors, bool searchersStyle)
{
	if (searchersStyle)
		lua_pushnil(L);
	lua_pushstring(L, errors);
}

bool ReadWholeFile(const char *filepath, const char *pathID, char **outData, int *outSize)
{
	*outData = nullptr;
	*outSize = 0;

	if (!g_pFullFileSystem || !filepath || !filepath[0])
		return false;

	FileHandle_t file = g_pFullFileSystem->Open(filepath, "rb", pathID ? pathID : "GAME");
	if (file == FILESYSTEM_INVALID_HANDLE)
		return false;

	int fileSize = g_pFullFileSystem->Size(file);
	if (fileSize < 0)
	{
		g_pFullFileSystem->Close(file);
		return false;
	}

	char *data = static_cast<char *>(malloc(fileSize > 0 ? fileSize : 1));
	if (!data)
	{
		g_pFullFileSystem->Close(file);
		return false;
	}

	int bytesRead = 0;
	if (fileSize > 0)
		bytesRead = g_pFullFileSystem->Read(data, fileSize, file);
	g_pFullFileSystem->Close(file);

	if (bytesRead != fileSize)
	{
		free(data);
		return false;
	}

	*outData = data;
	*outSize = fileSize;
	return true;
}

void GetPackagePath(lua_State *L, char *buffer, size_t bufferSize)
{
	buffer[0] = '\0';

	lua_getglobal(L, "package");
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		return;
	}

	lua_getfield(L, -1, "path");
	const char *path = lua_tostring(L, -1);
	if (path)
		snprintf(buffer, bufferSize, "%s", path);

	lua_pop(L, 2);
}

void SetPackagePath(lua_State *L, const char *path)
{
	lua_getglobal(L, "package");
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		return;
	}

	lua_pushstring(L, path ? path : "");
	lua_setfield(L, -2, "path");
	lua_pop(L, 1);
}

// Resolves a module name ("a.b.c") against every entry in package.path and
// loads the matching file through g_pFullFileSystem.
int LuaFileSystemSearcher(lua_State *L)
{
	const char *name = luaL_checkstring(L, 1);
	bool searchersStyle = UsesSearchersStyle(L);

	char modulePath[1024];
	size_t moduleLength = strlen(name);
	if (moduleLength >= sizeof(modulePath))
	{
		PushSearchError(L, "\n\tmodule name is too long", searchersStyle);
		return searchersStyle ? 2 : 1;
	}

	for (size_t i = 0; i < moduleLength; ++i)
		modulePath[i] = (name[i] == '.') ? '/' : name[i];
	modulePath[moduleLength] = '\0';

	char searchPath[2048];
	GetPackagePath(L, searchPath, sizeof(searchPath));

	char errors[2048];
	errors[0] = '\0';
	size_t errorsLength = 0;

	char *cursor = searchPath;
	while (cursor && cursor[0] != '\0')
	{
		char *next = strchr(cursor, ';');
		if (next)
			*next = '\0';

		if (cursor[0] != '\0')
		{
			char filePath[2048];
			size_t fileLength = 0;
			bool hasModuleMark = false;

			for (const char *p = cursor; p[0] != '\0' && fileLength + 1 < sizeof(filePath); ++p)
			{
				if (p[0] == '?')
				{
					hasModuleMark = true;
					for (const char *m = modulePath; m[0] != '\0' && fileLength + 1 < sizeof(filePath); ++m)
						filePath[fileLength++] = m[0];
				}
				else
				{
					filePath[fileLength++] = p[0];
				}
			}
			filePath[fileLength] = '\0';

			if (hasModuleMark)
			{
				char *data = nullptr;
				int size = 0;
				if (ReadWholeFile(filePath, "GAME", &data, &size))
				{
					char chunkName[sizeof(filePath) + 1];
					snprintf(chunkName, sizeof(chunkName), "@%s", filePath);

					int status = luaL_loadbuffer(L, data, size, chunkName);
					free(data);

					if (status != 0)
						return lua_error(L);

					// Lua 5.1 (LuaJIT) loaders accept a single return value.
					// Calling convention: loader function only.
					return 1;
				}

				if (errorsLength + 1 < sizeof(errors))
				{
					int written = snprintf(errors + errorsLength, sizeof(errors) - errorsLength,
					    "\n\tno file '%s'", filePath);
					if (written > 0)
					{
						size_t add = static_cast<size_t>(written);
						if (add >= sizeof(errors) - errorsLength)
							errorsLength = sizeof(errors) - 1;
						else
							errorsLength += add;
					}
				}
			}
		}

		cursor = next ? next + 1 : nullptr;
	}

	PushSearchError(L, errors, searchersStyle);
	return searchersStyle ? 2 : 1;
}

void InstallSearcher(lua_State *L)
{
	lua_getfield(L, LUA_REGISTRYINDEX, kSearcherRegistryKey);
	bool installed = lua_toboolean(L, -1) != 0;
	lua_pop(L, 1);

	if (installed)
		return;

	lua_getglobal(L, "package");
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		return;
	}

	// LuaJIT uses the Lua 5.1 name, but keep working with 5.2+ too.
	bool searchersStyle = false;
	lua_getfield(L, -1, "loaders");
	if (!lua_istable(L, -1))
	{
		lua_pop(L, 1);
		lua_getfield(L, -1, "searchers");
		searchersStyle = true;
	}

	if (lua_istable(L, -1))
	{
		int loadersIndex = lua_gettop(L);
		int count = static_cast<int>(lua_objlen(L, loadersIndex));

		// Keep the preload searcher first and let the filesystem resolve
		// mod scripts before the default OS path searchers.
		for (int i = count; i >= 2; --i)
		{
			lua_rawgeti(L, loadersIndex, i);
			lua_rawseti(L, loadersIndex, i + 1);
		}

		lua_pushcfunction(L, LuaFileSystemSearcher);
		lua_rawseti(L, loadersIndex, 2);

		lua_pushboolean(L, searchersStyle);
		lua_setfield(L, LUA_REGISTRYINDEX, kSearchersStyleRegistryKey);

		lua_pushboolean(L, 1);
		lua_setfield(L, LUA_REGISTRYINDEX, kSearcherRegistryKey);
	}

	lua_pop(L, 2); // searchers/loaders + package
}

void GetScriptDirectory(const char *filepath, char *buffer, size_t bufferSize)
{
	buffer[0] = '\0';
	if (!filepath)
		return;

	const char *slash = strrchr(filepath, '/');
	const char *backslash = strrchr(filepath, '\\');
	const char *separator = slash;
	if (backslash && (!separator || backslash > separator))
		separator = backslash;
	if (!separator || separator == filepath)
		return;

	size_t length = static_cast<size_t>(separator - filepath);
	if (length >= bufferSize)
		length = bufferSize - 1;

	memcpy(buffer, filepath, length);
	buffer[length] = '\0';
}
} // namespace

namespace RocketLua
{
void ConfigurePackage(lua_State *L)
{
	if (!L)
		return;

	SetPackagePath(L, kLuaSearchPath);
	InstallSearcher(L);
}

bool ReadFile(const char *filepath, const char *pathID, char **data, int *size)
{
	if (!data || !size)
		return false;

	return ReadWholeFile(filepath, pathID, data, size);
}

RunFileResult RunFile(lua_State *L, const char *filepath, const char *pathID)
{
	if (!L || !filepath)
		return RunFileResult::NotFound;

	char *data = nullptr;
	int size = 0;
	if (!ReadWholeFile(filepath, pathID, &data, &size))
		return RunFileResult::NotFound;

	char chunkName[512];
	snprintf(chunkName, sizeof(chunkName), "@%s", filepath);

	char oldPath[2048];
	GetPackagePath(L, oldPath, sizeof(oldPath));

	char scriptDir[1024];
	GetScriptDirectory(filepath, scriptDir, sizeof(scriptDir));

	if (scriptDir[0] != '\0')
	{
		char newPath[4096];
		snprintf(newPath, sizeof(newPath), "%s/?.lua;%s/?/init.lua;%s",
		    scriptDir, scriptDir, oldPath);
		SetPackagePath(L, newPath);
	}

	int loadStatus = luaL_loadbuffer(L, data, size, chunkName);
	free(data);

	if (loadStatus != 0)
	{
		SetPackagePath(L, oldPath);
		return RunFileResult::CompileError;
	}

	int callStatus = lua_pcall(L, 0, LUA_MULTRET, 0);

	SetPackagePath(L, oldPath);

	if (callStatus != 0)
		return RunFileResult::RuntimeError;

	return RunFileResult::Success;
}
} // namespace RocketLua

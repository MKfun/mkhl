#include "rocketuiimpl.h"

#include "FileSystem.h"
#include "IGameUIFuncs.h"
#include "KeyValues.h"
#include "RmlUi/Lua/Lua.h"
#include "rocket_sdl.h"
#include "utlbuffer.h"

#include "lua_filesystem.h"
#include "rocket_engfuncs.h"
#include "rocket_steam.h"
#include "rocketsystem.h"
#include "rocketrenderer.h"
#include "rocketfilesystem.h"

#include "tier0/dbg.h"
#include "tier0/platform.h"
#include "tier1/tier1.h"
#include "tier1/strtools.h"
#include "tier2/tier2.h"
#include "vgui/ILocalize.h"
#include "vgui_controls/Controls.h"

#ifdef Debugger
#undef Debugger
#endif

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>
#include "elementmodelview.h"
#pragma pop_macro("Assert")

#include <lua.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <string>

#include "keydefs.h"
#include "rocketkeys.h"

void SaveGLState();
void RestoreGLState();

RocketUIImpl RocketUIImpl::m_Instance;

// vgui_controls references this; each module that links VGUI2 must provide it.
namespace vgui2
{
HScheme VGui_GetDefaultScheme()
{
	return 0;
}
} // namespace vgui2

EXPOSE_SINGLE_INTERFACE_GLOBALVAR(
    RocketUIImpl, IRocketUI, ROCKETUI_INTERFACE_VERSION, RocketUIImpl::m_Instance);

static bool s_bHasSDLEventWatch = false;

static int SDLCALL RocketUI_SDLEventWatcher(void *userdata, SDL_Event *event)
{
	if (event && event->type == SDL_TEXTINPUT && RocketUIImpl::m_Instance.IsConsumingInput())
	{
		if (event->text.text[0] != '\0' && event->text.text[0] != '\r' && event->text.text[0] != '\n')
		{
			Rml::Context *ctx = RocketUIImpl::m_Instance.GetActiveInputContext();
			if (ctx)
				ctx->ProcessTextInput(Rml::String(event->text.text));
		}
	}
	return 1;
}

RocketUIImpl::RocketUIImpl() = default;

void RocketUIImpl::GetInterfaceVersion(int &major, int &minor)
{
	major = 2;
	minor = 0;
}

Rml::Context *RocketUIImpl::GetActiveInputContext()
{
	if (m_ctxInput)
		return m_ctxInput;
	if (m_ctxCurrent)
		return m_ctxCurrent;
	return m_ctxHud;
}

typedef struct
{
	const char *path;
	const char *name;
} FontInfo;

static void GetFontsFromConfig(const char *filename, CUtlVector<FontInfo> *finf)
{
	Msg("[RocketUI] Loading config: %s\n", filename);
	KeyValues *kv = new KeyValues("Fonts");
	if (!kv->LoadFromFile(g_pFullFileSystem, "rocketui/fonts.vdf", "GAME"))
	{
		printf("[RocketUI] no fonts.vdf found!\n");
		kv->deleteThis();
		return;
	}

	for (KeyValues *it = kv->GetFirstSubKey(); it != NULL; it = it->GetNextKey())
	{
		FontInfo fi;
		fi.name = V_strdup(it->GetName());
		fi.path = V_strdup(it->GetString());
		finf->AddToTail(fi);
	}
	kv->deleteThis();
}

static bool ReadFile(const char *filepath, const char *pPath, CUtlBuffer &buf){
	bool bSuccess = false;
	bool bBinary = !(buf.IsText() && !buf.ContainsCRLF());

	FileHandle_t file = g_pFullFileSystem->Open(filepath, (bBinary) ? "rb" : "rt", pPath);
	if (file == FILESYSTEM_INVALID_HANDLE)
		return bSuccess;

	int nFileSize = g_pFullFileSystem->Size(file);
	buf.EnsureCapacity(nFileSize);
	int nBytesRead = g_pFullFileSystem->Read(buf.Base(), nFileSize, file);
	buf.SeekPut(CUtlBuffer::SEEK_HEAD, nBytesRead);
	g_pFullFileSystem->Close(file);
	bSuccess = true;
	return bSuccess;
}

static Rml::ElementDocument *LoadDocumentFromFile(Rml::Context *ctx, const char *filepath, const char *pPath)
{
	static char documentBuffer[4 * 1024 * 1024]; // 4 MiB
	CUtlBuffer buffer;

	if (!ReadFile(filepath, pPath, buffer))
	{
		fprintf(stderr, "[RocketUI] Failed to read file (%s)\n", filepath);
		return nullptr;
	}

	buffer.GetString(documentBuffer);
	Rml::ElementDocument *document = ctx->LoadDocumentFromMemory(documentBuffer);
	if (!document)
	{
		fprintf(stderr, "[RocketUI] Failed to load document from memory (%s)\n", filepath);
		return nullptr;
	}

	fprintf(stderr, "[RocketUI] Document size (%d)\n", buffer.Size() - 1);
	return document;
}

bool RocketUIImpl::LoadFont(const char *filepath, const char *fontName, const char *path)
{
	unsigned char *fontBuffer = nullptr;
	CUtlBuffer font;

	if (!ReadFile(filepath, path, font))
	{
		fprintf(stderr, "[RocketUI] Failed to read %s font.\n", filepath);
		return false;
	}

	int fontLen = font.TellPut();
	if (fontLen <= 0 || fontLen >= (8 * 1024 * 1024))
	{
		fprintf(stderr, "[RocketUI] Font (%s) has invalid size (%d). Not loading.\n", filepath, fontLen);
		return false;
	}

	fontBuffer = new unsigned char[fontLen];
	// Freetype keeps this memory until Rml::Shutdown().
	m_fontAllocs.AddToTail(fontBuffer);

	memcpy(fontBuffer, font.Base(), fontLen);
	Rml::Span<const Rml::byte> fontSpan(fontBuffer, fontLen);

	Rml::Style::FontStyle fontStyle = (V_stristr(filepath, "italic") != nullptr)
	                                      ? Rml::Style::FontStyle::Italic
	                                      : Rml::Style::FontStyle::Normal;

	if (!Rml::LoadFontFace(fontSpan, fontName, fontStyle, Rml::Style::FontWeight::Auto, false))
	{
		fprintf(stderr, "[RocketUI] Failed to initialize %s font\n", fontName);
		return false;
	}

	return true;
}

bool RocketUIImpl::LoadFonts()
{
	bool fontsOK = true;
	CUtlVector<FontInfo> fontsVec;
	GetFontsFromConfig("rocketui/fonts.vdf", &fontsVec);

	if (fontsVec.Count() == 0)
	{
		fontsOK &= LoadFont("rocketui/fonts/Lato-Black.ttf", "Lato", "GAME");
	}
	else
	{
		for (int i = 0; i < fontsVec.Count(); i++)
			fontsOK &= LoadFont(fontsVec[i].path, fontsVec[i].name, "GAME");
	}

	return fontsOK;
}

bool RocketUIImpl::InitSteam()
{
	return RocketUI_InitSteam();
}

namespace
{
int Lua_RocketUICommand(lua_State *L);
int Lua_Localize(lua_State *L);
int Lua_GetEngineAPI(lua_State *L);
int Lua_GetVideoInfo(lua_State *L);
int Lua_ReadFile(lua_State *L);
int Lua_FindFiles(lua_State *L);
int Lua_FileExists(lua_State *L);
}

bool RocketUIImpl::Init(const RocketUIInit_t *init)
{
	if (!init || init->structSize < (int)sizeof(RocketUIInit_t))
	{
		Warning("[RocketUI] Init: invalid RocketUIInit_t (size %d)\n", init ? init->structSize : 0);
		return false;
	}

	if (init->engineFuncs)
		RocketUI_SetEngineFuncs(init->engineFuncs);

	if (!m_pGameUIFuncs && init->factories && init->factoryCount > 0)
	{
		for (int i = 0; i < init->factoryCount; ++i)
		{
			if (!init->factories[i])
				continue;
			if (void *iface = init->factories[i](IGAMEUIFUNCS_NAME, nullptr))
			{
				m_pGameUIFuncs = static_cast<IGameUIFuncs *>(iface);
				break;
			}
		}
	}

	int width = init->screenWidth;
	int height = init->screenHeight;
	if ((width <= 0 || height <= 0) && gEngfuncs.pfnGetScreenInfo)
	{
		SCREENINFO scrinfo;
		scrinfo.iSize = sizeof(scrinfo);
		gEngfuncs.pfnGetScreenInfo(&scrinfo);
		width = scrinfo.iWidth;
		height = scrinfo.iHeight;
	}
	if (width <= 0 || height <= 0)
	{
		width = 640;
		height = 480;
	}
	SetScreenSize(width, height);

	if (m_bInitialised)
	{
		m_iRefCount++;
		return true;
	}

	// The module is a separate shared object, so it needs its own tier1/tier2
	// globals (file system, localisation, VGUI).
	ConnectTier1Libraries(init->factories, init->factoryCount);
	ConnectTier2Libraries(init->factories, init->factoryCount);

	if (!vgui2::VGui_InitInterfacesList("ROCKETUI", init->factories, init->factoryCount))
		Warning("[RocketUI] Failed to initialize VGUI2 interfaces\n");

	CSDLRuntime *sdl = GetSDL();
	if (sdl)
		sdl->Init();

	// Documents may query texture dimensions (and thus create GL textures)
	// during layout, before the first rendered frame. Try to load the GL
	// entry points as early as possible; every texture upload retries this.
	RocketRender::m_Instance.EnsureGL();

	InitSteam();

	m_luaState = luaL_newstate();
	if (!m_luaState)
	{
		Warning("[RocketUI] Failed to create Lua state\n");
		return false;
	}
	luaL_openlibs(m_luaState);
	RocketLua::ConfigurePackage(m_luaState);

	Rml::SetFileInterface(&RocketFileSystem::m_Instance);
	Rml::SetRenderInterface(&RocketRender::m_Instance);
	Rml::SetSystemInterface(&RocketSystem::m_Instance);

	if (!Rml::Initialise())
	{
		Warning("[RocketUI] Rml::Initialise() failed!\n");
		lua_close(m_luaState);
		m_luaState = nullptr;
		return false;
	}

	// Custom RML elements used by the UI documents.
	Rml::RegisterModelViewElement();

	// The Lua plugin is a process-wide singleton per RmlUi instance. Every
	// consumer uses the state owned by this module.
	Rml::Lua::Initialise(m_luaState);

	// Documents can forward UI actions to their host module with
	// rocketui_command('name').
	lua_register(m_luaState, "rocketui_command", Lua_RocketUICommand);

	// Documents can resolve VGUI localisation tokens with Localize('#Token').
	lua_register(m_luaState, "Localize", Lua_Localize);

	// Expose gEngfuncs directly to LuaJIT FFI (hltypes.APIProxy) so scripts
	// do not depend on RTLD_GLOBAL symbol visibility across modules.
	lua_register(m_luaState, "rocketui_get_engine_api", Lua_GetEngineAPI);
	lua_register(m_luaState, "rocketui_get_video_info", Lua_GetVideoInfo);
	lua_register(m_luaState, "rocketui_read_file", Lua_ReadFile);
	lua_register(m_luaState, "rocketui_find_files", Lua_FindFiles);
	lua_register(m_luaState, "rocketui_file_exists", Lua_FileExists);

	if (!LoadFonts())
		Warning("[RocketUI] Failed to load fonts.\n");

	m_ctxMenu = CreateContext("menu", width, height);
	m_ctxHud = CreateContext("hud", width, height);

	if (!m_ctxMenu || !m_ctxHud)
	{
		Warning("[RocketUI] Failed to create Hud/Menu context\n");
		Rml::Shutdown();
		lua_close(m_luaState);
		m_luaState = nullptr;
		m_ctxMenu = nullptr;
		m_ctxHud = nullptr;
		return false;
	}

	if (!s_bHasSDLEventWatch && sdl && sdl->AddEventWatch)
	{
		sdl->AddEventWatch(RocketUI_SDLEventWatcher, nullptr);
		s_bHasSDLEventWatch = true;
	}

	m_iRefCount = 1;
	m_bInitialised = true;
	return true;
}

void RocketUIImpl::Shutdown()
{
	if (!m_bInitialised || m_iRefCount <= 0)
		return;

	if (--m_iRefCount > 0)
		return;

	if (s_bHasSDLEventWatch && GetSDL() && GetSDL()->DelEventWatch)
	{
		GetSDL()->DelEventWatch(RocketUI_SDLEventWatcher, nullptr);
		s_bHasSDLEventWatch = false;
	}

	// Destroys all contexts and invokes plugin shutdown.
	Rml::Shutdown();

	// With an externally supplied state the Lua plugin does not close it.
	if (m_luaState)
	{
		lua_close(m_luaState);
		m_luaState = nullptr;
	}

	// Freetype has released its faces by now.
	for (int i = 0; i < m_fontAllocs.Count(); i++)
		delete[] m_fontAllocs[i];

	m_fontAllocs.Purge();
	m_inputConsumers.Purge();
	m_documentReloadFuncs.Purge();

	m_ctxMenu = nullptr;
	m_ctxHud = nullptr;
	m_ctxCurrent = nullptr;
	m_ctxInput = nullptr;
	m_numInputConsumers = 0;
	m_togglePauseMenuFunc = nullptr;
	m_bInitialised = false;
}

bool RocketUIImpl::IsInitialized()
{
	return m_bInitialised;
}

void *RocketUIImpl::GetLuaState()
{
	return m_luaState;
}

void RocketUIImpl::RunFrame(float time)
{
	m_fTime = time;

	if (m_ctxHud)
		m_ctxHud->Update();
	if (m_ctxMenu)
		m_ctxMenu->Update();
}

Rml::ElementDocument *RocketUIImpl::LoadDocumentFile(Rml::Context *ctx, const char *tag, const char *pathId, const char *filepath)
{
	if (!ctx)
		ctx = m_ctxHud;
	if (!ctx)
		return nullptr;

	return LoadDocumentFromFile(ctx, filepath, pathId);
}

Rml::ElementDocument *RocketUIImpl::LoadDocumentFileIntoHud(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs)
{
	Rml::ElementDocument *document = LoadDocumentFile(m_ctxHud, tag, pathId, filepath);
	if (!document)
		return nullptr;

	if (reloadFuncs && reloadFuncs->LoadDocument && reloadFuncs->UnloadDocument)
		m_documentReloadFuncs.AddToTail(reloadFuncs);

	return document;
}

Rml::ElementDocument *RocketUIImpl::LoadDocumentFileIntoMenu(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs)
{
	Rml::ElementDocument *document = LoadDocumentFile(m_ctxMenu, tag, pathId, filepath);
	if (!document)
		return nullptr;

	if (reloadFuncs && reloadFuncs->LoadDocument && reloadFuncs->UnloadDocument)
		m_documentReloadFuncs.AddToTail(reloadFuncs);

	return document;
}

bool RocketUIImpl::ReloadDocuments()
{
	CUtlVector<documentReloadFuncs *> copyOfPairs;

	// Loading functions modify m_documentReloadFuncs, so iterate over a copy.
	for (int i = 0; i < m_documentReloadFuncs.Count(); i++)
		copyOfPairs.AddToTail(m_documentReloadFuncs[i]);

	m_documentReloadFuncs.Purge();

	for (int i = 0; i < copyOfPairs.Count(); i++)
	{
		copyOfPairs[i]->UnloadDocument();
	}

	// Flush unloaded documents before clearing caches and reloading.
	if (m_ctxHud)
		m_ctxHud->Update();
	if (m_ctxMenu)
		m_ctxMenu->Update();

	Rml::Factory::ClearStyleSheetCache();
	Rml::Factory::ClearTemplateCache();

	// Drop gameui.* modules from package.loaded so edited menu scripts reload,
	// while keeping hltypes.* engine bindings intact.
	if (m_luaState)
	{
		int top = lua_gettop(m_luaState);
		lua_getglobal(m_luaState, "package");
		if (lua_istable(m_luaState, -1))
		{
			lua_getfield(m_luaState, -1, "loaded");
			if (lua_istable(m_luaState, -1))
			{
				std::vector<std::string> toRemove;
				lua_pushnil(m_luaState);
				while (lua_next(m_luaState, -2) != 0)
				{
					if (lua_type(m_luaState, -2) == LUA_TSTRING)
					{
						const char *key = lua_tostring(m_luaState, -2);
						if (key && strncmp(key, "gameui.", 7) == 0)
							toRemove.emplace_back(key);
					}
					lua_pop(m_luaState, 1);
				}
				for (const std::string &key : toRemove)
				{
					lua_pushnil(m_luaState);
					lua_setfield(m_luaState, -2, key.c_str());
				}
			}
		}
		lua_settop(m_luaState, top);
	}

	for (int i = 0; i < copyOfPairs.Count(); i++)
	{
		copyOfPairs[i]->LoadDocument();
	}

	return true;
}

void RocketUIImpl::DenyInputToGame(bool value, const char *why)
{
	if (value)
	{
		m_numInputConsumers++;
		m_inputConsumers.AddToTail(CUtlString(why ? why : "Unknown"));
	}
	else
	{
		if (m_numInputConsumers > 0)
			m_numInputConsumers--;
		m_inputConsumers.FindAndRemove(CUtlString(why ? why : "Unknown"));
	}

	EnableCursor(m_numInputConsumers > 0);

	// Always ensure text input is started so SDL2 generates SDL_TEXTINPUT
	// events for both RocketUI and VGUI2.
	if (GetSDL() && GetSDL()->StartTextInput)
		GetSDL()->StartTextInput();

	Msg("[RocketUI] input consumers[%d]: ", m_numInputConsumers);
	for (int i = 0; i < m_inputConsumers.Count(); i++)
		Msg("(%s) ", m_inputConsumers[i].Get());
	Msg("\n");
}

bool RocketUIImpl::IsConsumingInput()
{
	return m_numInputConsumers > 0;
}

void RocketUIImpl::SetCursorCallback(RocketUICursorCallback fn, void *user)
{
	m_cursorCallback = fn;
	m_cursorUser = user;
}

void RocketUIImpl::EnableCursor(bool state)
{
	m_bCursorVisible = state;

	if (m_cursorCallback)
	{
		m_cursorCallback(state, m_cursorUser);
		return;
	}

	// Fallback for consumers that do not install a callback.
	if (gEngfuncs.pfnSetMouseEnable)
		gEngfuncs.pfnSetMouseEnable(!state);
	if (GetSDL() && GetSDL()->SetRelativeMouseMode)
		GetSDL()->SetRelativeMouseMode(state ? SDL_FALSE : SDL_TRUE);
}

static bool IsMouseCode(int code)
{
	return code == K_MOUSE1 || code == K_MOUSE2 || code == K_MOUSE3 || code == K_MOUSE4 ||
	       code == K_MOUSE5 || code == K_MWHEELUP || code == K_MWHEELDOWN;
}

bool RocketUIImpl::HandleInputEvent(bool keyDown, int keyNumber, const char *bindName)
{
	Rml::Context *ctx = GetActiveInputContext();
	if (!ctx)
		return false;

	static int s_fallbackKeyModifiers = 0;
	int keyModifierState = 0;

	if (GetSDL() && GetSDL()->GetModState)
	{
		SDL_Keymod mod = GetSDL()->GetModState();
		if (mod & KMOD_CTRL) keyModifierState |= Rml::Input::KM_CTRL;
		if (mod & KMOD_SHIFT) keyModifierState |= Rml::Input::KM_SHIFT;
		if (mod & KMOD_ALT) keyModifierState |= Rml::Input::KM_ALT;
		if (mod & KMOD_GUI) keyModifierState |= Rml::Input::KM_META;
		if (mod & KMOD_CAPS) keyModifierState |= Rml::Input::KM_CAPSLOCK;
		if (mod & KMOD_NUM) keyModifierState |= Rml::Input::KM_NUMLOCK;
	}
	else
	{
		keyModifierState = s_fallbackKeyModifiers;
	}

	if (keyDown)
	{
		if (keyNumber == K_SHIFT) { keyModifierState |= Rml::Input::KM_SHIFT; s_fallbackKeyModifiers |= Rml::Input::KM_SHIFT; }
		else if (keyNumber == K_CTRL) { keyModifierState |= Rml::Input::KM_CTRL; s_fallbackKeyModifiers |= Rml::Input::KM_CTRL; }
		else if (keyNumber == K_ALT) { keyModifierState |= Rml::Input::KM_ALT; s_fallbackKeyModifiers |= Rml::Input::KM_ALT; }
		else if (keyNumber == K_CAPSLOCK) { keyModifierState ^= Rml::Input::KM_CAPSLOCK; s_fallbackKeyModifiers ^= Rml::Input::KM_CAPSLOCK; }
	}
	else
	{
		if (keyNumber == K_SHIFT) { s_fallbackKeyModifiers &= ~Rml::Input::KM_SHIFT; keyModifierState &= ~Rml::Input::KM_SHIFT; }
		else if (keyNumber == K_CTRL) { s_fallbackKeyModifiers &= ~Rml::Input::KM_CTRL; keyModifierState &= ~Rml::Input::KM_CTRL; }
		else if (keyNumber == K_ALT) { s_fallbackKeyModifiers &= ~Rml::Input::KM_ALT; keyModifierState &= ~Rml::Input::KM_ALT; }
	}

	int mx = 0, my = 0;
	if (GetSDL() && GetSDL()->GetMouseState)
		GetSDL()->GetMouseState(&mx, &my);

	static int s_mouseX = 0;
	static int s_mouseY = 0;
	if (s_mouseX != mx || s_mouseY != my)
	{
		s_mouseX = mx;
		s_mouseY = my;
		ctx->ProcessMouseMove(mx, my, keyModifierState);
	}

	if (keyDown && keyNumber == K_F8)
	{
		ToggleDebugger();
		return true;
	}

	// Console keys belong to the engine, never to the UI.
	if (bindName && (!stricmp(bindName, "toggleconsole") || !stricmp(bindName, "cancelselect")))
		return false;
	if (keyNumber == '`' || keyNumber == '~')
		return false;

	if (!IsConsumingInput())
		return false;

	if (keyDown)
	{
		if (IsMouseCode(keyNumber))
		{
			switch (keyNumber)
			{
			case K_MOUSE1: ctx->ProcessMouseButtonDown(0, keyModifierState); break;
			case K_MOUSE2: ctx->ProcessMouseButtonDown(1, keyModifierState); break;
			case K_MOUSE3: ctx->ProcessMouseButtonDown(2, keyModifierState); break;
			case K_MOUSE4: ctx->ProcessMouseButtonDown(3, keyModifierState); break;
			case K_MOUSE5: ctx->ProcessMouseButtonDown(4, keyModifierState); break;
			case K_MWHEELUP: ctx->ProcessMouseWheel(-1, keyModifierState); break;
			case K_MWHEELDOWN: ctx->ProcessMouseWheel(1, keyModifierState); break;
			}
		}
		else
		{
			Rml::Input::KeyIdentifier key = ButtonToRocketKey(keyNumber);
			ctx->ProcessKeyDown(key, keyModifierState);

			if (!s_bHasSDLEventWatch && (keyModifierState & (Rml::Input::KM_CTRL | Rml::Input::KM_ALT | Rml::Input::KM_META)) == 0)
			{
				Rml::Character c = GetCharacterCode(key, keyModifierState);
				if (c != Rml::Character::Null && (char32_t)c >= 32 && (char32_t)c != 127 && (char32_t)c != '\n' && (char32_t)c != '\r')
				{
					ctx->ProcessTextInput(c);
				}
				else if (keyNumber >= 32 && keyNumber <= 126)
				{
					ctx->ProcessTextInput((char)keyNumber);
				}
				else if ((unsigned char)keyNumber >= 128 && keyNumber <= 255)
				{
					bool isSpecial = (keyNumber >= K_UPARROW && keyNumber <= K_WIN) ||
					                 (keyNumber >= K_JOY1 && keyNumber <= K_MOUSE5) ||
					                 (keyNumber == K_PAUSE);
					if (!isSpecial && g_pVGuiLocalize)
					{
						char ansi[2] = {(char)keyNumber, '\0'};
						wchar_t unicode[2] = {0, 0};
						g_pVGuiLocalize->ConvertANSIToUnicode(ansi, unicode, sizeof(unicode));
						if (unicode[0] != 0)
						{
							char utf8[8] = {0};
							Q_UnicodeToUTF8(unicode, utf8, sizeof(utf8));
							ctx->ProcessTextInput(Rml::String(utf8));
						}
					}
				}
			}
		}
	}
	else
	{
		if (IsMouseCode(keyNumber))
		{
			switch (keyNumber)
			{
			case K_MOUSE1: ctx->ProcessMouseButtonUp(0, keyModifierState); break;
			case K_MOUSE2: ctx->ProcessMouseButtonUp(1, keyModifierState); break;
			case K_MOUSE3: ctx->ProcessMouseButtonUp(2, keyModifierState); break;
			case K_MOUSE4: ctx->ProcessMouseButtonUp(3, keyModifierState); break;
			case K_MOUSE5: ctx->ProcessMouseButtonUp(4, keyModifierState); break;
			}
		}
		else
		{
			ctx->ProcessKeyUp(ButtonToRocketKey(keyNumber), keyModifierState);
		}
	}

	return IsConsumingInput();
}

void RocketUIImpl::RenderHUDFrame()
{
	if (!m_ctxHud)
		return;

	// SaveGLState() touches GLAD entry points, so the loader must be
	// initialised first. In a separate module (gameui.so) nothing else has
	// initialised this module's GLAD copy yet.
	if (!RocketRender::m_Instance.EnsureGL())
		return;

	m_ctxCurrent = m_ctxHud;

	SaveGLState();
	RocketRender::m_Instance.PrepareGLState();
	m_ctxHud->Render();
	RocketRender::m_Instance.EndFrame();
	RestoreGLState();
}

void RocketUIImpl::RenderMenuFrame()
{
	if (!m_ctxMenu)
		return;

	if (!RocketRender::m_Instance.EnsureGL())
		return;

	m_ctxCurrent = m_ctxMenu;

	SaveGLState();
	RocketRender::m_Instance.PrepareGLState();
	m_ctxMenu->Render();
	RocketRender::m_Instance.EndFrame();
	RestoreGLState();
}

Rml::Context *RocketUIImpl::AccessHudContext()
{
	return m_ctxHud;
}

Rml::Context *RocketUIImpl::AccessMenuContext()
{
	return m_ctxMenu;
}

void RocketUIImpl::SetScreenSize(int width, int height)
{
	if (width <= 0 || height <= 0)
		return;

	m_screenWidth = width;
	m_screenHeight = height;

	RocketRender::m_Instance.SetScreenSize(width, height);

	if (m_ctxMenu)
		m_ctxMenu->SetDimensions(Rml::Vector2i(width, height));
	if (m_ctxHud)
		m_ctxHud->SetDimensions(Rml::Vector2i(width, height));
}

Rml::Context *RocketUIImpl::CreateContext(const char *name, int width, int height)
{
	Rml::Context *ctx = Rml::GetContext(name);
	if (ctx)
		return ctx;

	if (width <= 0)
		width = m_screenWidth;
	if (height <= 0)
		height = m_screenHeight;

	ctx = Rml::CreateContext(name, Rml::Vector2i(width, height));
	if (ctx)
		ctx->SetDensityIndependentPixelRatio(1.0f);

	return ctx;
}

Rml::Context *RocketUIImpl::GetContext(const char *name)
{
	return Rml::GetContext(name);
}

void RocketUIImpl::DestroyContext(const char *name)
{
	Rml::RemoveContext(name);

	// Keep the well-known members consistent after their context is gone.
	bool removedMenu = m_ctxMenu && !Rml::GetContext("menu");
	bool removedHud = m_ctxHud && !Rml::GetContext("hud");

	if (removedMenu)
	{
		if (m_ctxCurrent == m_ctxMenu)
			m_ctxCurrent = nullptr;
		if (m_ctxInput == m_ctxMenu)
			m_ctxInput = nullptr;
		m_ctxMenu = nullptr;
	}
	if (removedHud)
	{
		if (m_ctxCurrent == m_ctxHud)
			m_ctxCurrent = nullptr;
		if (m_ctxInput == m_ctxHud)
			m_ctxInput = nullptr;
		m_ctxHud = nullptr;
	}
}

void RocketUIImpl::Update(Rml::Context *ctx)
{
	if (ctx)
		ctx->Update();
}

void RocketUIImpl::Render(Rml::Context *ctx)
{
	if (!ctx)
		return;

	if (!RocketRender::m_Instance.EnsureGL())
		return;

	SaveGLState();
	RocketRender::m_Instance.PrepareGLState();
	ctx->Render();
	RocketRender::m_Instance.EndFrame();
	RestoreGLState();
}

void RocketUIImpl::SetActiveContext(Rml::Context *ctx)
{
	m_ctxCurrent = ctx;
}

void RocketUIImpl::SetInputContext(Rml::Context *ctx)
{
	m_ctxInput = ctx;
}

void RocketUIImpl::RegisterPauseMenu(void (*showPauseMenuFunc)(void))
{
	m_togglePauseMenuFunc = showPauseMenuFunc;
}

void RocketUIImpl::ToggleDebugger()
{
	static bool open = false;
	static bool firstTime = true;

	open = !open;

	if (!m_ctxCurrent)
		return;

	if (open)
	{
		if (firstTime)
		{
			if (Rml::Debugger::Initialise(m_ctxCurrent))
			{
				firstTime = false;
			}
			else
			{
				Msg("[RocketUI] Error initializing debugger\n");
				return;
			}
		}

		Msg("[RocketUI] Opening debugger\n");
		if (!Rml::Debugger::SetContext(m_ctxCurrent))
		{
			Msg("[RocketUI] Error setting context!\n");
			return;
		}

		m_isDebuggerOpen = true;
		Rml::Debugger::SetVisible(true);
		DenyInputToGame(true, "RocketUI Debugger");
	}
	else
	{
		Msg("[RocketUI] Closing debugger\n");
		Rml::Debugger::SetVisible(false);
		m_isDebuggerOpen = false;
		DenyInputToGame(false, "RocketUI Debugger");
	}
}

namespace
{
int Lua_RocketUICommand(lua_State *L)
{
	const char *command = luaL_checkstring(L, 1);
	if (command)
		RocketUIImpl::m_Instance.DispatchMenuCommand(command);
	return 0;
}

int Lua_Localize(lua_State *L)
{
	const char *token = luaL_checkstring(L, 1);

	// Only '#'-prefixed strings are localisation tokens; everything else is
	// plain text and is passed through unchanged.
	if (!token || token[0] != '#')
	{
		lua_pushstring(L, token ? token : "");
		return 1;
	}

	wchar_t *localized = g_pVGuiLocalize ? g_pVGuiLocalize->Find(token) : nullptr;
	if (!localized)
	{
		// Missing token: keep the original text so the UI stays readable and
		// the missing token remains visible for debugging.
		lua_pushstring(L, token);
		return 1;
	}

	char utf8[4096] = {0};
	Q_UnicodeToUTF8(localized, utf8, sizeof(utf8));
	lua_pushstring(L, utf8);
	return 1;
}

int Lua_GetEngineAPI(lua_State *L)
{
	if (!RocketUI_HasEngineFuncs())
	{
		lua_pushnil(L);
		return 1;
	}

	lua_pushlightuserdata(L, &gEngfuncs);
	return 1;
}

int Lua_GetVideoInfo(lua_State *L)
{
	IGameUIFuncs *funcs = RocketUIImpl::m_Instance.GetGameUIFuncs();
	if (!funcs)
	{
		lua_pushnil(L);
		return 1;
	}

	int width = 0;
	int height = 0;
	int bpp = 0;
	funcs->GetCurrentVideoMode(&width, &height, &bpp);

	char renderer[128] = {0};
	int windowed = 0;
	int hdmodels = 0;
	int addons = 0;
	int vidlevel = 0;
	funcs->GetCurrentRenderer(renderer, sizeof(renderer), &windowed, &hdmodels, &addons, &vidlevel);

	for (char *p = renderer; *p; ++p)
		*p = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));

	vmode_t *modes = nullptr;
	int modeCount = 0;
	funcs->GetVideoModes(&modes, &modeCount);

	lua_createtable(L, 0, 9);

	lua_pushinteger(L, width);
	lua_setfield(L, -2, "width");

	lua_pushinteger(L, height);
	lua_setfield(L, -2, "height");

	lua_pushinteger(L, bpp);
	lua_setfield(L, -2, "bpp");

	lua_pushstring(L, renderer);
	lua_setfield(L, -2, "renderer");

	lua_pushboolean(L, windowed != 0);
	lua_setfield(L, -2, "windowed");

	lua_pushboolean(L, hdmodels != 0);
	lua_setfield(L, -2, "hdmodels");

	lua_pushboolean(L, addons != 0);
	lua_setfield(L, -2, "addons");

	lua_pushinteger(L, vidlevel);
	lua_setfield(L, -2, "vidlevel");

	lua_createtable(L, modeCount > 0 ? modeCount : 0, 0);
	if (modes && modeCount > 0)
	{
		for (int i = 0; i < modeCount; ++i)
		{
			lua_createtable(L, 0, 3);
			lua_pushinteger(L, modes[i].iWidth);
			lua_setfield(L, -2, "width");
			lua_pushinteger(L, modes[i].iHeight);
			lua_setfield(L, -2, "height");
			lua_pushinteger(L, modes[i].iBPP);
			lua_setfield(L, -2, "bpp");
			lua_rawseti(L, -2, i + 1);
		}
	}
	lua_setfield(L, -2, "modes");

	return 1;
}

int Lua_ReadFile(lua_State *L)
{
	const char *path = luaL_checkstring(L, 1);
	const char *pathID = lua_isnoneornil(L, 2) ? "GAME" : luaL_checkstring(L, 2);

	char *data = nullptr;
	int size = 0;
	if (!RocketLua::ReadFile(path, pathID, &data, &size))
	{
		lua_pushnil(L);
		return 1;
	}

	lua_pushlstring(L, data, static_cast<size_t>(size));
	free(data);
	return 1;
}

int Lua_FindFiles(lua_State *L)
{
	const char *pattern = luaL_checkstring(L, 1);
	const char *pathID = lua_isnoneornil(L, 2) ? "GAME" : luaL_checkstring(L, 2);

	lua_newtable(L);
	if (!g_pFullFileSystem || !pattern || !pattern[0])
		return 1;

	std::set<std::string> seen;
	int index = 1;

	FileFindHandle_t fh = -1;
	const char *entry = g_pFullFileSystem->FindFirst(pattern, &fh, pathID);
	while (entry)
	{
		if (entry[0] && strcmp(entry, ".") != 0 && strcmp(entry, "..") != 0)
		{
			std::string lower(entry);
			std::transform(lower.begin(), lower.end(), lower.begin(),
			    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (seen.insert(lower).second)
			{
				lua_pushstring(L, entry);
				lua_rawseti(L, -2, index++);
			}
		}
		entry = g_pFullFileSystem->FindNext(fh);
	}
	if (fh != -1)
		g_pFullFileSystem->FindClose(fh);

	return 1;
}

int Lua_FileExists(lua_State *L)
{
	const char *path = luaL_checkstring(L, 1);
	bool exists = g_pFullFileSystem && path && path[0] && g_pFullFileSystem->FileExists(path);
	lua_pushboolean(L, exists ? 1 : 0);
	return 1;
}
} // namespace

void RocketUIImpl::DispatchMenuCommand(const char *command)
{
	if (command && m_menuCommandCallback)
		m_menuCommandCallback(command, m_menuCommandUser);
}

void RocketUIImpl::SetMenuCommandCallback(RocketUICommandCallback fn, void *user)
{
	m_menuCommandCallback = fn;
	m_menuCommandUser = user;
}

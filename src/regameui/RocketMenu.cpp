#include "RocketMenu.h"

#include <IEngineVGui.h>
#include <FileSystem.h>
#include <vgui/ISurface.h>

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core.h>
#pragma pop_macro("Assert")
#include "RocketBasePanel.h"
#include "GameUI_Interface.h"

#include "rocket_interface.h"

#include "tier0/dbg.h"
#include "tier0/platform.h"
#include "tier1/interface.h"
#include "tier1/strtools.h"

// Each consumer module defines its own pointer to the shared interface.
IRocketUI *g_pRocketUI = nullptr;

extern IEngineVGui *enginevguifuncs;
Rml::DataModelHandle m_basepanelDataModel = nullptr;
bool isInGame;
namespace rocketmenu
{
namespace
{
CSysModule *s_hRocketUI = nullptr;
Rml::ElementDocument *s_pMenuDocument = nullptr;
bool s_bActive = false;

void LoadMenuDocument();
void UnloadMenuDocument();

documentReloadFuncs s_reloadFuncs = {&LoadMenuDocument, &UnloadMenuDocument};

void LoadMenuDocument()
{
	if (!RocketUI() || !RocketUI()->IsInitialized())
		return;

	Rml::Context *menuCtx = RocketUI()->AccessMenuContext();
	if (!menuCtx)
		return;

	if (s_pMenuDocument || m_basepanelDataModel)
		UnloadMenuDocument();

	menuCtx->RemoveDataModel("basepanel_model");

	Rml::DataModelConstructor constructor = menuCtx->CreateDataModel("basepanel_model");
	if (!constructor)
	{
		Error("Couldn't create datamodel for basepanel!\n");
		return;
	}
	constructor.Bind("isInLevel", &isInGame);
	m_basepanelDataModel = constructor.GetModelHandle();
	const char *levelName = gEngfuncs.pfnGetLevelName();
	isInGame = (levelName && levelName[0]) ? true : false;
	s_pMenuDocument = RocketUI()->LoadDocumentFileIntoMenu("menu", "GAME", "rocketui/gameui/basepanel.rml", &s_reloadFuncs);
	if (!s_pMenuDocument)
	{
		Warning("[RocketUI] Failed to load rocketui/gameui/basepanel.rml\n");
		return;
	}

	// ReloadDocuments() unloads every document and loads it again. Freshly
	// loaded documents start hidden, so restore the menu layer if GameUI was
	// visible when the reload happened.
	if (s_bActive)
	{
		s_pMenuDocument->Show();
		s_pMenuDocument->PullToFront();
		if (m_basepanelDataModel)
			m_basepanelDataModel.DirtyVariable("isInLevel");
		g_pRocketUI->SetActiveContext(menuCtx);
		g_pRocketUI->SetInputContext(menuCtx);
	}
}

void UnloadMenuDocument()
{
	if (s_pMenuDocument)
	{
		s_pMenuDocument->Close();
		s_pMenuDocument = nullptr;
	}

	if (RocketUI() && RocketUI()->IsInitialized())
	{
		if (Rml::Context *menuCtx = RocketUI()->AccessMenuContext())
			menuCtx->RemoveDataModel("basepanel_model");
	}
	m_basepanelDataModel = nullptr;
}

} // namespace

static void RocketMenu_OnCommand(const char *command, void *user)
{
	(void)user;

	if (!command || !command[0])
		return;

	// "resume" is raised by documents that close the GameUI layer.
	if (!V_stricmp(command, "resume"))
	{
		GameUI().HideGameUI();
		return;
	}

	// Everything else maps onto the existing VGUI panel command surface, so an
	// RML button can open any of the classic dialogs.
	if (RocketBasePanel())
		RocketBasePanel()->OnCommand(command);
}

bool Init(CreateInterfaceFn *factories, int factoryCount, cl_enginefunc_t *engineFuncs, const char *gameDir)
{
	// A different consumer (usually client.so) may have initialised the shared
	// runtime first. GameUI still owns the menu document.
	if (RocketUI() && RocketUI()->IsInitialized())
	{
		g_pRocketUI->SetMenuCommandCallback(&RocketMenu_OnCommand, nullptr);
		LoadMenuDocument();
		return true;
	}

	const char *candidates[4] = {nullptr, nullptr, nullptr, nullptr};
	char localPath[MAX_PATH];

	if (g_pFullFileSystem &&
	    g_pFullFileSystem->GetLocalPath("cl_dlls/rocketui" DLL_EXT_STRING, localPath, sizeof(localPath)))
		candidates[0] = localPath;

#ifdef PLATFORM_WINDOWS
	candidates[1] = "cl_dlls/rocketui" DLL_EXT_STRING;
#else
	candidates[1] = "valve/cl_dlls/rocketui" DLL_EXT_STRING;
	candidates[2] = "cl_dlls/rocketui" DLL_EXT_STRING;
#endif
	candidates[3] = "rocketui" DLL_EXT_STRING;

	for (const char *path : candidates)
	{
		if (!path)
			continue;
		s_hRocketUI = Sys_LoadModule(path);
		if (s_hRocketUI)
			break;
	}

	if (!s_hRocketUI)
	{
		Warning("[RocketUI] GameUI: failed to load rocketui module\n");
		return false;
	}

	CreateInterfaceFn factory = Sys_GetFactory(s_hRocketUI);
	if (!factory)
	{
		Warning("[RocketUI] GameUI: Sys_GetFactory failed\n");
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	g_pRocketUI = static_cast<IRocketUI *>(factory(ROCKETUI_INTERFACE_VERSION, nullptr));
	if (!g_pRocketUI)
	{
		Warning("[RocketUI] GameUI: interface %s not found\n", ROCKETUI_INTERFACE_VERSION);
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	int wide = 640, tall = 480;
	if (vgui2::surface())
		vgui2::surface()->GetScreenSize(wide, tall);

	RocketUIInit_t init = {};
	init.structSize = sizeof(init);
	init.factories = factories;
	init.factoryCount = factoryCount;
	init.engineFuncs = engineFuncs;
	init.gameDir = gameDir;
	init.screenWidth = wide;
	init.screenHeight = tall;

	if (!g_pRocketUI->Init(&init))
	{
		Warning("[RocketUI] GameUI: Init failed\n");
		g_pRocketUI = nullptr;
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	g_pRocketUI->SetMenuCommandCallback(&RocketMenu_OnCommand, nullptr);

	// The document is loaded on first activation. GameUI can be initialised
	// before the engine has a current OpenGL context; loading RML here would
	// create textures without GL and RmlUi would cache those failures.
	return true;
}

void Shutdown()
{
	UnloadMenuDocument();
	// Unload no longer clears the flag (it has to survive reloads), but a full
	// module shutdown must reset it.
	s_bActive = false;

	if (g_pRocketUI)
		g_pRocketUI->SetMenuCommandCallback(nullptr, nullptr);

	if (g_pRocketUI)
		g_pRocketUI->Shutdown();

	// The module stays mapped: client.so owns another reference and may still
	// be using the shared contexts.
	g_pRocketUI = nullptr;
}

bool IsReady()
{
	return g_pRocketUI && g_pRocketUI->IsInitialized();
}

void Activate()
{
	if (!IsReady())
		return;

	s_bActive = true;

	// Loaded here rather than in Init(): by the time the GameUI is shown the
	// engine has a current GL context, so RmlUi can create its textures.
	if (!s_pMenuDocument)
		LoadMenuDocument();

	if (s_pMenuDocument)
		s_pMenuDocument->Show();
	const char *levelName = gEngfuncs.pfnGetLevelName();
	isInGame = (levelName && levelName[0]) ? true : false;
	g_pRocketUI->SetActiveContext(g_pRocketUI->AccessMenuContext());
	g_pRocketUI->SetInputContext(g_pRocketUI->AccessMenuContext());
	g_pRocketUI->DenyInputToGame(true, "GameUI Menu");
	if (m_basepanelDataModel)
		m_basepanelDataModel.DirtyVariable("isInLevel");
}

void Deactivate()
{
	if (!IsReady())
		return;

	s_bActive = false;

	if (s_pMenuDocument)
		s_pMenuDocument->Hide();

	g_pRocketUI->SetInputContext(nullptr);
	g_pRocketUI->DenyInputToGame(false, "GameUI Menu");
}

bool IsActive()
{
	return s_bActive;
}

void RunFrame(float time, int screenWidth, int screenHeight)
{
	if (!IsReady())
		return;

	if (screenWidth > 0 && screenHeight > 0)
		g_pRocketUI->SetScreenSize(screenWidth, screenHeight);

	if (s_bActive)
	{
		const char *levelName = gEngfuncs.pfnGetLevelName();
		const bool inLevel = (levelName && levelName[0]) ? true : false;
		if (inLevel != isInGame)
		{
			isInGame = inLevel;
			if (m_basepanelDataModel)
				m_basepanelDataModel.DirtyVariable("isInLevel");
		}
	}

	// Only the menu context is owned by GameUI; the client updates the HUD.
	Rml::Context *menuContext = g_pRocketUI->AccessMenuContext();
	if (menuContext)
		g_pRocketUI->Update(menuContext);
}

void OpenOptionsDialog()
{
	if (RocketBasePanel())
		RocketBasePanel()->OnCommand("OpenOptionsDialog");
}

} // namespace rocketmenu

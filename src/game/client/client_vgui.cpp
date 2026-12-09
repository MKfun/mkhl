#include <tier0/dbg.h>
#include <tier1/interface.h>
#include <tier1/tier1.h>
#include <tier2/tier2.h>
#include <IEngineVGui.h>
#include <FileSystem.h>
#include <KeyValues.h>
#include <vgui/IPanel.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/Controls.h>
#include <convar.h>
#include "console.h"
#include "client_vgui.h"
#include "cl_dll.h"
#include "engfuncs.h"
#include "hud.h"
#include "luamanager.h"
#include "sdl_rt.h"
#include "rocket_interface.h"
#include "vgui/client_viewport.h"
#include "gameui/gameui_viewport.h"

EXPOSE_SINGLE_INTERFACE(CClientVGUI, IClientVGUI, ICLIENTVGUI_NAME);

IRocketUI *g_pRocketUI = nullptr;
static CSysModule *s_hRocketUI = nullptr;

extern lua_State *gLuaState;

static void RocketClient_Cursor(bool visible, void *user)
{
	(void)user;

	if (gEngfuncs.pfnSetMouseEnable)
		gEngfuncs.pfnSetMouseEnable(!visible);

	if (GetSDL() && GetSDL()->SetRelativeMouseMode)
		GetSDL()->SetRelativeMouseMode(visible ? SDL_FALSE : SDL_TRUE);
}

static bool LoadRocketUI(CreateInterfaceFn *pFactories, int iNumFactories)
{
	if (g_pRocketUI)
		return true;

	const char *candidates[3] = {nullptr, nullptr, nullptr};
	char localPath[MAX_PATH];

	// Prefer the current game/mod directory; GetLocalPath works for both
	// dedicated and SteamPipe layouts.
	if (g_pFullFileSystem &&
	    g_pFullFileSystem->GetLocalPath("cl_dlls/rocketui" DLL_EXT_STRING, localPath, sizeof(localPath)))
		candidates[0] = localPath;

#ifdef PLATFORM_WINDOWS
	candidates[1] = "cl_dlls/rocketui" DLL_EXT_STRING;
#else
	candidates[1] = "valve/cl_dlls/rocketui" DLL_EXT_STRING;
#endif
	candidates[2] = "rocketui" DLL_EXT_STRING;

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
		Warning("RocketUI: failed to load rocketui module\n");
		return false;
	}

	CreateInterfaceFn factory = Sys_GetFactory(s_hRocketUI);
	if (!factory)
	{
		Warning("RocketUI: Sys_GetFactory failed\n");
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	g_pRocketUI = static_cast<IRocketUI *>(factory(ROCKETUI_INTERFACE_VERSION, nullptr));
	if (!g_pRocketUI)
	{
		Warning("RocketUI: interface %s not found\n", ROCKETUI_INTERFACE_VERSION);
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	int major = 0, minor = 0;
	g_pRocketUI->GetInterfaceVersion(major, minor);
	Msg("RocketUI: loaded interface %d.%d\n", major, minor);

	RocketUIInit_t init = {};
	init.structSize = sizeof(init);
	init.factories = pFactories;
	init.factoryCount = iNumFactories;
	init.engineFuncs = EngFuncs_GetOriginal();
	init.gameDir = gEngfuncs.pfnGetGameDirectory();

	SCREENINFO scrinfo;
	scrinfo.iSize = sizeof(scrinfo);
	gEngfuncs.pfnGetScreenInfo(&scrinfo);
	init.screenWidth = scrinfo.iWidth;
	init.screenHeight = scrinfo.iHeight;

	if (!g_pRocketUI->Init(&init))
	{
		Warning("RocketUI: Init failed\n");
		g_pRocketUI = nullptr;
		Sys_UnloadModule(s_hRocketUI);
		s_hRocketUI = nullptr;
		return false;
	}

	g_pRocketUI->SetCursorCallback(&RocketClient_Cursor, nullptr);

	gLuaState = static_cast<lua_State *>(g_pRocketUI->GetLuaState());
	CLuaManager::initLua(gLuaState);

	return true;
}

namespace vgui2
{

HScheme VGui_GetDefaultScheme()
{
	return 0;
}

}

void CClientVGUI::Initialize(CreateInterfaceFn *pFactories, int iNumFactories)
{
	ConnectTier1Libraries(pFactories, iNumFactories);
	ConnectTier2Libraries(pFactories, iNumFactories);

	if (!vgui2::VGui_InitInterfacesList("CLIENT", pFactories, iNumFactories))
	{
		Error("Failed to intialize VGUI2\n");
		Assert(false);
	}

	// Override proportional scale
	// The Anniverssary Update changed the base resolution from 640x480 to 1280x720.
	// This causes all old UI to be down-scaled.
	vgui2::VGui_SetProportionalBaseCallback(&GetProportionalBase);

	// Add language files
	g_pVGuiLocalize->AddFile(g_pFullFileSystem, VGUI2_ROOT_DIR "resource/language/bugfixedhl_%language%.txt");

	// rocketui is initialised here: IClientVGUI::Initialize() provides the
	// factory list, and gEngfuncs already contains the original engine table.
	if (LoadRocketUI(pFactories, iNumFactories))
		gHUD.InitRocketHudElements();

	// Keep client Lua scripts working even if rocketui could not be loaded.
	if (!gLuaState)
		CLuaManager::initLua(gLuaState);

	new CClientViewport();
	new CGameUIViewport();
}

void CClientVGUI::Start()
{
	g_pViewport->Start();
}

void CClientVGUI::SetParent(vgui2::VPANEL parent)
{
}

int CClientVGUI::UseVGUI1()
{
	return false;
}

void CClientVGUI::HideScoreBoard()
{
	g_pViewport->HideScoreBoard();
}

void CClientVGUI::HideAllVGUIMenu()
{
	g_pViewport->HideAllVGUIMenu();
}

void CClientVGUI::ActivateClientUI()
{
	g_pViewport->ActivateClientUI();
}

void CClientVGUI::HideClientUI()
{
	g_pViewport->HideClientUI();
}

void CClientVGUI::Shutdown()
{
	// Warning! Only called for CS & CZ
	// Do not use!
}

void CClientVGUI::GetProportionalBase(int &wide, int &tall)
{
	// Pre-HL25 values
	wide = 640;
	tall = 480;
}

static void DumpPanel(vgui2::VPANEL panel, int offset, bool bParentVisible, bool bDumpAll)
{
	constexpr int INDENT_WIDTH = 4;
	char indent[256];

	memset(indent, ' ', sizeof(indent));
	if (offset * INDENT_WIDTH >= sizeof(indent))
		offset = (sizeof(indent) - 1) / INDENT_WIDTH;
	indent[offset * INDENT_WIDTH] = '\0';

	int wide, tall, x, y;
	g_pVGuiPanel->GetSize(panel, wide, tall);
	g_pVGuiPanel->GetPos(panel, x, y);

	bool bIsVisible = g_pVGuiPanel->IsVisible(panel) && bParentVisible;
	Color color = console::GetColor();
	const char *visibleStr = "";
	if (bParentVisible)
	{
		if (bIsVisible)
		{
			color = ConColor::Green;
			visibleStr = " [Vis]";
		}
		else
		{
			color = ConColor::Red;
		}
	}

	char flags[32];
	snprintf(flags, sizeof(flags), "%s%s%s",
	    g_pVGuiPanel->IsKeyBoardInputEnabled(panel) ? "K" : "",
	    g_pVGuiPanel->IsMouseInputEnabled(panel) ? "M" : "",
	    g_pVGuiPanel->IsPopup(panel) ? "P" : "");

	const char *name = g_pVGuiPanel->GetName(panel);
	if (!name)
		name = "< null name >";
	else if (!name[0])
		name = "< no name >";

	ConPrintf(color, "%s%s [%s %d x %d] @ (%d; %d) [%s]%s\n", indent,
	    name,
	    g_pVGuiPanel->GetClassName(panel),
	    wide, tall, x, y, flags, visibleStr);

	if (bIsVisible || bDumpAll)
	{
		int count = g_pVGuiPanel->GetChildCount(panel);
		for (int i = 0; i < count; i++)
		{
			DumpPanel(g_pVGuiPanel->GetChild(panel, i), offset + 1, bIsVisible, bDumpAll);
		}
	}
}

CON_COMMAND(vgui_dumptree, "Dumps VGUI2 panel tree for debugging.")
{
	ConPrintf("Usage:\n");
	ConPrintf("    vgui_dumptree - show list of visible panels\n");
	ConPrintf("    vgui_dumptree all - show list of all panels\n");
	ConPrintf("Color coding:\n");
	ConPrintf("    Green - visible\n");
	ConPrintf("    Red - hidden\n");
	ConPrintf("\n");

	bool bDumpAll = ConCommand::ArgC() > 1 && !strcmp(ConCommand::ArgV(1), "all");
	DumpPanel(g_pEngineVGui->GetPanel(PANEL_ROOT), 0, true, bDumpAll);
}

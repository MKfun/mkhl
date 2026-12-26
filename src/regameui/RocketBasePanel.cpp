//
// Created by den4ik on 01.12.25.
//
#include <stdio.h>

#include "RocketBasePanel.h"
#include "EngineInterface.h"
#include "FileSystem.h"
#include "GameConsole.h"
#include "IEngineVGui.h"
#include "GameUI_Interface.h"
#include "ModInfo.h"
#include "VGuiSystemModuleLoader.h"
#include "options/optionsdialog.h"
#include "createmultiplayer/CreateMultiplayerGameDialog.h"
#include "NewGameDialog.h"

#include "convar.h"
#include "serverconnectpanel.h"
#include <vgui/IPanel.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui/IVGui.h>
#include <vgui/ILocalize.h>
#include <vgui/IInputInternal.h>
#include <vgui_controls/Controls.h>
#include <vgui_controls/Frame.h>

#include "tier0/dbg.h"
#include "tier1/strtools.h"

#include "rocket_interface.h"

#pragma push_macro("Assert")
#undef Assert
#include <RmlUi/Core.h>
#pragma pop_macro("Assert")

extern cl_enginefunc_t gEngfuncs;
using namespace vgui2;
static CRocketBasePanel	*g_pRocketBasePanel = NULL;

CRocketBasePanel *RocketBasePanel()
{
	return g_pRocketBasePanel;
}

namespace
{
Rml::Context *MenuContext()
{
	return RocketUI() && RocketUI()->IsInitialized() ? RocketUI()->AccessMenuContext() : nullptr;
}

Rml::Input::KeyIdentifier VGuiKeyToRml(vgui2::KeyCode code)
{
	using namespace Rml::Input;

	if (code >= vgui2::KEY_0 && code <= vgui2::KEY_9)
		return (KeyIdentifier)(KI_0 + (code - vgui2::KEY_0));
	if (code >= vgui2::KEY_A && code <= vgui2::KEY_Z)
		return (KeyIdentifier)(KI_A + (code - vgui2::KEY_A));
	if (code >= vgui2::KEY_PAD_0 && code <= vgui2::KEY_PAD_9)
		return (KeyIdentifier)(KI_NUMPAD0 + (code - vgui2::KEY_PAD_0));
	if (code >= vgui2::KEY_F1 && code <= vgui2::KEY_F12)
		return (KeyIdentifier)(KI_F1 + (code - vgui2::KEY_F1));

	switch (code)
	{
	case vgui2::KEY_SPACE: return KI_SPACE;
	case vgui2::KEY_ENTER: return KI_RETURN;
	case vgui2::KEY_TAB: return KI_TAB;
	case vgui2::KEY_BACKSPACE: return KI_BACK;
	case vgui2::KEY_ESCAPE: return KI_ESCAPE;
	case vgui2::KEY_DELETE: return KI_DELETE;
	case vgui2::KEY_INSERT: return KI_INSERT;
	case vgui2::KEY_HOME: return KI_HOME;
	case vgui2::KEY_END: return KI_END;
	case vgui2::KEY_PAGEUP: return KI_PRIOR;
	case vgui2::KEY_PAGEDOWN: return KI_NEXT;
	case vgui2::KEY_UP: return KI_UP;
	case vgui2::KEY_DOWN: return KI_DOWN;
	case vgui2::KEY_LEFT: return KI_LEFT;
	case vgui2::KEY_RIGHT: return KI_RIGHT;
	case vgui2::KEY_CAPSLOCK: return KI_CAPITAL;
	case vgui2::KEY_NUMLOCK: return KI_NUMLOCK;
	case vgui2::KEY_SCROLLLOCK: return KI_SCROLL;
	case vgui2::KEY_LSHIFT: return KI_LSHIFT;
	case vgui2::KEY_RSHIFT: return KI_RSHIFT;
	case vgui2::KEY_LCONTROL: return KI_LCONTROL;
	case vgui2::KEY_RCONTROL: return KI_RCONTROL;
	case vgui2::KEY_LALT: return KI_LMENU;
	case vgui2::KEY_RALT: return KI_RMENU;
	case vgui2::KEY_LWIN: return KI_LMETA;
	case vgui2::KEY_RWIN: return KI_RMETA;
	case vgui2::KEY_LBRACKET: return KI_OEM_4;
	case vgui2::KEY_RBRACKET: return KI_OEM_6;
	case vgui2::KEY_SEMICOLON: return KI_OEM_1;
	case vgui2::KEY_APOSTROPHE: return KI_OEM_7;
	case vgui2::KEY_BACKQUOTE: return KI_OEM_3;
	case vgui2::KEY_COMMA: return KI_OEM_COMMA;
	case vgui2::KEY_PERIOD: return KI_OEM_PERIOD;
	case vgui2::KEY_SLASH: return KI_OEM_2;
	case vgui2::KEY_BACKSLASH: return KI_OEM_5;
	case vgui2::KEY_MINUS: return KI_OEM_MINUS;
	case vgui2::KEY_EQUAL: return KI_OEM_PLUS;
	case vgui2::KEY_PAD_DIVIDE: return KI_DIVIDE;
	case vgui2::KEY_PAD_MULTIPLY: return KI_MULTIPLY;
	case vgui2::KEY_PAD_MINUS: return KI_SUBTRACT;
	case vgui2::KEY_PAD_PLUS: return KI_ADD;
	case vgui2::KEY_PAD_ENTER: return KI_NUMPADENTER;
	case vgui2::KEY_PAD_DECIMAL: return KI_DECIMAL;
	default: return KI_UNKNOWN;
	}
}

int GetRmlModifiers()
{
	using namespace Rml::Input;
	int mods = 0;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_LSHIFT) || vgui2::input()->IsKeyDown(vgui2::KEY_RSHIFT))
		mods |= KM_SHIFT;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_LCONTROL) || vgui2::input()->IsKeyDown(vgui2::KEY_RCONTROL))
		mods |= KM_CTRL;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_LALT) || vgui2::input()->IsKeyDown(vgui2::KEY_RALT))
		mods |= KM_ALT;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_LWIN) || vgui2::input()->IsKeyDown(vgui2::KEY_RWIN))
		mods |= KM_META;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_CAPSLOCK))
		mods |= KM_CAPSLOCK;
	if (vgui2::input()->IsKeyDown(vgui2::KEY_NUMLOCK))
		mods |= KM_NUMLOCK;
	return mods;
}
} // namespace

//-----------------------------------------------------------------------------
CRocketBasePanel::CRocketBasePanel() : EditablePanel(NULL, "BaseGameUIPanel")
{
	SetProportional(true);
	g_pRocketBasePanel = this;

	m_eBackgroundState = BACKGROUND_BLACK;
	m_iBaseResX = 640;
	m_iBaseResY = 480;
	m_iLoadingImageID = 0;
	m_bLevelLoading = false;
	m_bEverActivated = false;
	m_bFadingInMenus = false;
	m_bInitialLoading = false;
	m_flFadeMenuStartTime = 0.0f;
	m_flFadeMenuEndTime = 0.0f;
	m_bRenderingBackgroundTransition = false;
	m_flTransitionStartTime = 0.0f;
	m_flTransitionEndTime = 0.0f;
	m_bHaveDarkenedBackground = false;
	m_bHaveDarkenedTitleText = false;
	m_bForceTitleTextUpdate = false;
	m_flFrameFadeInTime = 0.3f;
	m_BackdropColor = Color(0, 0, 0, 128);
	// hack to support BugfixedHL (MKHL in our case :))
	ConVarRef typicalbhlcvar("hud_deathnotice_vgui");
	ConVarRef typicalgsxcvar("gsx_version");
	// another hack to support GSX
	isBHL = typicalbhlcvar.IsValid();
	isGSX = typicalgsxcvar.IsValid();

	RequestFocus();

	SetZPos(1000);

	SetBackgroundRenderState(BACKGROUND_DESKTOPIMAGE);
	// DLLHACKHACKHACK: So, if we don't have active frames at this point,
	// we are losing mouse input on the WHOOOLE panel, so just set up that
	// "invisible" frame to force our dear VGUI2 to think that we have some
	// frame.
	SetupThatFrickinPanel();
}

void CRocketBasePanel::SetupThatFrickinPanel()
{
	vgui2::Frame *frame = new vgui2::Frame(this, "");
	frame->Activate();
	frame->SetAlpha(0);
	frame->SetVisible(1);
	int wide, tall;
	vgui2::surface()->GetScreenSize(wide, tall);
	frame->SetPos(-100, -100);
	frame->SetTitleBarVisible(0);
	frame->SetMinimumSize(1, 1);
	frame->SetSizeable(0);
	frame->SetSize(1, 1);
	frame->SetFgColor(Color(0, 0, 0, 0));
	frame->SetBgColor(Color(0, 0, 0, 0));
	frame->SetPaintEnabled(false);
	frame->SetEnabled(0);
	frame->SetPaintBackgroundEnabled(0);
	frame->SetKeyBoardInputEnabled(0);
	frame->SetBorder(NULL);
	frame->SetCloseButtonVisible(0);
}

void CRocketBasePanel::OnOpenOptionsDialog(int tab)
{
	if (!m_hOptionsDialog)
	{
		m_hOptionsDialog = new COptionsDialog(this);
	}
	m_hOptionsDialog.Get()->Activate(tab);
	PositionDialog(m_hOptionsDialog);
}

void CRocketBasePanel::OnChildAdded(VPANEL child)
{
	BaseClass::OnChildAdded(child);
}

void CRocketBasePanel::PaintBackground()
{
#if 0
	const char *levelName = gEngfuncs.pfnGetLevelName();
	if (levelName && levelName[0])
	{
		// render filled background in game
		int swide, stall;
		surface()->GetScreenSize(swide, stall);
		surface()->DrawSetColor(0, 0, 0, 128);
		surface()->DrawFilledRect(0, 0, swide, stall);
		return;
	}

	switch (m_eBackgroundState)
	{
	case BACKGROUND_BLACK:
	{
		int swide, stall;
		surface()->GetScreenSize(swide, stall);
		surface()->DrawSetColor(0, 0, 0, 128);
		surface()->DrawFilledRect(0, 0, swide, stall);
		break;
	}

	case BACKGROUND_LOADING:
	{
		int swide, stall;
		surface()->GetScreenSize(swide, stall);
		surface()->DrawSetColor(0, 0, 0, 128);
		surface()->DrawFilledRect(0, 0, swide, stall);
		break;
	}

	case BACKGROUND_DESKTOPIMAGE:
		DrawBackgroundImage();
		break;

	case BACKGROUND_LOADINGTRANSITION:
	{
		int swide, stall;
		surface()->GetScreenSize(swide, stall);
		surface()->DrawSetColor(0, 0, 0, 128);
		surface()->DrawFilledRect(0, 0, swide, stall);
	}
	break;

	case BACKGROUND_NONE:
	default:
		break;
	}
#endif
}

void CRocketBasePanel::Paint()
{
	BaseClass::Paint();

	// RmlUI draws the menu directly with OpenGL. The VGUI panel exists only
	// to give us this paint callback and to host the classic dialogs.
	if (RocketUI() && RocketUI()->IsInitialized())
		RocketUI()->RenderMenuFrame();
}

void CRocketBasePanel::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	int wide, tall;
	surface()->GetScreenSize(wide, tall);

	SetBgColor(Color(0, 0, 0, 0));

	m_flFrameFadeInTime = 0.3f;
	m_BackdropColor = Color(0, 0, 0, 128);

	int screenWide, screenTall;
	vgui2::surface()->GetScreenSize(screenWide, screenTall);

	FileHandle_t file;
	if (ModInfo().IsHDBackground())
	{
		file = g_pFullFileSystem->Open("resource/HD_BackgroundLayout.txt", "rt");
	}
	else
	{
		file = g_pFullFileSystem->Open("resource/BackgroundLayout.txt", "rt");
	}
	if (!file)
		return;

	int fileSize = g_pFullFileSystem->Size(file);
	char *buffer = (char *)alloca(fileSize + 1);
	g_pFullFileSystem->Read(buffer, fileSize, file);
	g_pFullFileSystem->Close(file);
	buffer[fileSize] = 0;

	char token[512];
	while (buffer && *buffer)
	{
		buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
		if (!buffer || !buffer[0])
			break;

		if (!stricmp(token, "resolution"))
		{
			buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
			m_iBaseResX = atoi(token);
			buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
			m_iBaseResY = atoi(token);
		}
		else
		{
			bimage_t &bimage = m_ImageID[m_ImageID.AddToTail()];
			bimage.imageID = vgui2::surface()->CreateNewTextureID();

			char *ext = strstr(token, ".tga");
			if (ext)
				*ext = 0;

			vgui2::surface()->DrawSetTextureFile(bimage.imageID, token, 1, false);
			vgui2::surface()->DrawGetTextureSize(bimage.imageID, bimage.width, bimage.height);

			buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
			bimage.scaled = stricmp(token, "scaled") == 0;
			bimage.fit = true;
			buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
			bimage.x = atoi(token);
			buffer = g_pFullFileSystem->ParseFile(buffer, token, NULL);
			bimage.y = atoi(token);
		}
	}
}

void CRocketBasePanel::SetBackgroundRenderState(EBackgroundState state)
{
	float frametime = gEngfuncs.GetClientTime();
	if (state == BACKGROUND_NONE)
	{
	}
	else if (state == BACKGROUND_DESKTOPIMAGE)
	{
		m_bFadingInMenus = true;
		m_flFadeMenuStartTime = frametime;
		m_flFadeMenuEndTime = frametime + 0.2f;
	}
	m_eBackgroundState = state;
}

void CRocketBasePanel::OnGameUIActivated()
{
	if (!m_bEverActivated)
	{
		m_bEverActivated = true;
	}
}

void CRocketBasePanel::DrawBackgroundImage(void)
{
	int wide, tall;
	GetSize(wide, tall);

	int swide, stall;
	surface()->GetScreenSize(swide, stall);

	if (m_iBaseResX <= 0 || m_iBaseResY <= 0)
		return;

	float xScale = (float)swide / (float)m_iBaseResX;
	float yScale = (float)stall / (float)m_iBaseResY;

	float coverScale, coverWide, coverTall;
	if (swide > yScale * m_iBaseResX)
	{
		coverScale = xScale;
		coverWide = m_iBaseResX * xScale;
		coverTall = m_iBaseResY * xScale;
	}
	else
	{
		coverScale = yScale;
		coverWide = m_iBaseResX * yScale;
		coverTall = m_iBaseResY * yScale; // == stall
	}
	int fitOffsetX = swide / 2 - (int)(coverWide * 0.5f);
	int fitOffsetY = stall / 2 - (int)(coverTall * 0.5f);

	for (int i = 0; i < m_ImageID.Count(); i++)
	{
		bimage_t &bimage = m_ImageID[i];

		int dx, dy, dw, dt;

		if (bimage.scaled)
		{
			dx = bimage.x ? (int)ceil(bimage.x * xScale) : 0;
			dy = bimage.y ? (int)ceil(bimage.y * yScale) : 0;
			dw = (int)ceil((bimage.width + bimage.x) * xScale);
			dt = (int)ceil((bimage.height + bimage.y) * yScale);
		}
		else if (bimage.fit)
		{
			int x = bimage.x ? (int)ceil(bimage.x * coverScale) : 0;
			int y = bimage.y ? (int)ceil(bimage.y * coverScale) : 0;

			dx = fitOffsetX + x;
			dy = fitOffsetY + y;
			dw = dx + (int)ceil(bimage.width * coverScale);
			dt = dy + (int)ceil(bimage.height * coverScale);
		}
		else
		{
			dx = bimage.x ? (int)ceil((double)bimage.x) : 0;
			dy = bimage.y ? (int)ceil((double)bimage.y) : 0;
			dw = bimage.width + dx;
			dt = bimage.height + dy;
		}

		surface()->DrawSetColor(255, 255, 255, 255);
		surface()->DrawSetTexture(bimage.imageID);
		surface()->DrawTexturedRect(dx, dy, dw, dt);
	}
}

void CRocketBasePanel::RunFrame()
{
	InvalidateLayout();
}

void CRocketBasePanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CRocketBasePanel::OnCommand(const char *command)
{
	if (!stricmp(command, "OpenOptionsDialog"))
	{
		OnOpenOptionsDialog(0);
	}
	else if (!V_stricmp(command, "OpenServerBrowser"))
	{
		g_VModuleLoader.ActivateModule(0);
		g_VModuleLoader.ActivateModule(1);
	}
	else if (!V_strcmp(command, "FastConnectDialog"))
	{
		if (!m_hServerConnectDialog.Get())
		{
			m_hServerConnectDialog = new ServerConnectPanel(this);
		}
		m_hServerConnectDialog.Get()->Activate();
		PositionDialog(m_hServerConnectDialog);
	}
	else if (!V_strcmp(command, "AdvOptionsDialog") && isBHL)
	{
		gEngfuncs.pfnClientCmd("gameui_cl_open_adv_options");
	}
	else if (!V_strcmp(command, "CreateServerDialog"))
	{
		if (!m_hCreateMultiplayerGameDialog.Get())
			m_hCreateMultiplayerGameDialog = new CCreateMultiplayerGameDialog(this);
		m_hCreateMultiplayerGameDialog.Get()->Activate();
		PositionDialog(m_hCreateMultiplayerGameDialog);
	}
	else if (!V_strcmp(command, "NewGameDialog"))
	{
		if (!m_hNewGameDialog.Get())
			m_hNewGameDialog = new CNewGameDialog(this);
		m_hNewGameDialog.Get()->Activate();
		PositionDialog(m_hNewGameDialog);
	}
	else if (!V_strcmp(command, "LoadGameDialog"))
	{
		if (!m_hLoadGameDialog.Get())
			m_hLoadGameDialog = new CLoadGameDialog(this);
		m_hLoadGameDialog.Get()->Activate();
		PositionDialog(m_hLoadGameDialog);
	}
	else if (!V_strcmp(command, "SaveGameDialog"))
	{
		if (!m_hSaveGameDialog.Get())
			m_hSaveGameDialog = new CSaveGameDialog(this);
		m_hSaveGameDialog.Get()->Activate();
		PositionDialog(m_hSaveGameDialog);
	}
	else if (!V_strcmp(command, "OpenConsoleDialog"))
	{
		GameConsole().Activate();
	}
	else if (!V_strcmp(command, "OnDisconnect"))
	{
		gEngfuncs.pfnClientCmd("disconnect");
	}
	else if (!V_strcmp(command, "OnGSXOptions") && isGSX)
	{
		if (!m_hGSXOpts.Get())
			m_hGSXOpts = new CGSXOptionsDialog(this);
		m_hGSXOpts.Get()->Activate();
		PositionDialog(m_hGSXOpts);
	}
	else if (!V_strcmp(command, "OnQuitGame"))
	{
		gEngfuncs.pfnClientCmd("exit");
	}
	BaseClass::OnCommand(command);
}

void CRocketBasePanel::PositionDialog(vgui2::PHandle dlg)
{
	if (!dlg.Get())
		return;

	int x, y, ww, wt, wide, tall;
	vgui2::surface()->GetWorkspaceBounds(x, y, ww, wt);
	dlg->GetSize(wide, tall);

	// Center it, keeping requested size
	dlg->SetPos(x + ((ww - wide) / 2), y + ((wt - tall) / 2));
}

//-----------------------------------------------------------------------------
// RmlUI input
//-----------------------------------------------------------------------------
void CRocketBasePanel::OnCursorMoved(int x, int y)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;
	int px, py;
	vgui2::input()->GetCursorPos(px, py);
	ctx->ProcessMouseMove(px, py, GetRmlModifiers());
}

void CRocketBasePanel::OnMousePressed(vgui2::MouseCode code)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;
	int px, py;
	vgui2::input()->GetCursorPos(px, py);
	ctx->ProcessMouseMove(px, py, GetRmlModifiers());
	if (code >= vgui2::MOUSE_LEFT && code <= vgui2::MOUSE_5)
		ctx->ProcessMouseButtonDown(code - vgui2::MOUSE_LEFT, GetRmlModifiers());
}

void CRocketBasePanel::OnMouseReleased(vgui2::MouseCode code)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;
	if (code >= vgui2::MOUSE_LEFT && code <= vgui2::MOUSE_5)
		ctx->ProcessMouseButtonUp(code - vgui2::MOUSE_LEFT, GetRmlModifiers());
}

void CRocketBasePanel::OnMouseWheeled(int delta)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;
	int px, py;
	vgui2::input()->GetCursorPos(px, py);
	ctx->ProcessMouseMove(px, py, GetRmlModifiers());
	ctx->ProcessMouseWheel((float)-delta, GetRmlModifiers());
}

void CRocketBasePanel::OnKeyCodePressed(vgui2::KeyCode code)
{
	Rml::Context *ctx = MenuContext();

	if (code == vgui2::KEY_ESCAPE)
	{
		// Let the UI consume Escape first, e.g. to cancel a modal dialog.
		// ProcessKeyDown() returns false when a listener stopped propagation.
		if (ctx && !ctx->ProcessKeyDown(VGuiKeyToRml(code), GetRmlModifiers()))
			return;

		GameUI().HideGameUI();
		return;
	}

	if (!ctx)
		return;
	ctx->ProcessKeyDown(VGuiKeyToRml(code), GetRmlModifiers());
}

void CRocketBasePanel::OnKeyCodeTyped(vgui2::KeyCode code)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;

	// Printable characters. Action keys are handled in OnKeyCodePressed.
	bool shift = vgui2::input()->IsKeyDown(vgui2::KEY_LSHIFT) || vgui2::input()->IsKeyDown(vgui2::KEY_RSHIFT);
	char c = 0;
	if (code >= vgui2::KEY_0 && code <= vgui2::KEY_9)
		c = (shift ? ")!@#$%^&*(" : "0123456789")[code - vgui2::KEY_0];
	else if (code >= vgui2::KEY_A && code <= vgui2::KEY_Z)
		c = (shift ? 'A' : 'a') + (code - vgui2::KEY_A);
	else if (code >= vgui2::KEY_PAD_0 && code <= vgui2::KEY_PAD_9)
		c = '0' + (code - vgui2::KEY_PAD_0);
	else
	{
		switch (code)
		{
		case vgui2::KEY_SPACE: c = ' '; break;
		case vgui2::KEY_MINUS: c = shift ? '_' : '-'; break;
		case vgui2::KEY_EQUAL: c = shift ? '+' : '='; break;
		case vgui2::KEY_LBRACKET: c = shift ? '{' : '['; break;
		case vgui2::KEY_RBRACKET: c = shift ? '}' : ']'; break;
		case vgui2::KEY_SEMICOLON: c = shift ? ':' : ';'; break;
		case vgui2::KEY_APOSTROPHE: c = shift ? '"' : '\''; break;
		case vgui2::KEY_BACKQUOTE: c = shift ? '~' : '`'; break;
		case vgui2::KEY_COMMA: c = shift ? '<' : ','; break;
		case vgui2::KEY_PERIOD: c = shift ? '>' : '.'; break;
		case vgui2::KEY_SLASH: c = shift ? '?' : '/'; break;
		case vgui2::KEY_BACKSLASH: c = shift ? '|' : '\\'; break;
		case vgui2::KEY_PAD_DECIMAL: c = '.'; break;
		case vgui2::KEY_PAD_MINUS: c = '-'; break;
		case vgui2::KEY_PAD_PLUS: c = '+'; break;
		case vgui2::KEY_PAD_DIVIDE: c = '/'; break;
		case vgui2::KEY_PAD_MULTIPLY: c = '*'; break;
		default: break;
		}
	}

	if (c)
	{
		char text[2] = {c, '\0'};
		ctx->ProcessTextInput(Rml::String(text));
	}
}

void CRocketBasePanel::OnKeyCodeReleased(vgui2::KeyCode code)
{
	Rml::Context *ctx = MenuContext();
	if (!ctx)
		return;
	ctx->ProcessKeyUp(VGuiKeyToRml(code), GetRmlModifiers());
}

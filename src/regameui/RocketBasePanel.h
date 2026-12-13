//
// Created by den4ik on 01.12.25.
//

#ifndef ROCKETBASEPANEL_H
#define ROCKETBASEPANEL_H

#include "LoadGameDialog.h"
#include "SaveGameDialog.h"
#include "createmultiplayer/CreateMultiplayerGameDialog.h"
#include "gsx_options/GSXOptionsDialog.h"
#include "options/optionsdialog.h"
#include "serverconnectpanel.h"
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include <vgui_controls/EditablePanel.h>

class CNewGameDialog;

//-----------------------------------------------------------------------------
// Purpose: Root GameUI panel.
//
// This replaces the old CBasePanel. It keeps the same service contract
// (dialogs, background, commands, OnGameUIActivated/RunFrame) but its visible
// menu is an RmlUI document rendered from Paint() instead of a VGUI menu bar.
// The panel itself remains the VGUI paint/input host the engine requires.
//-----------------------------------------------------------------------------
class CRocketBasePanel : public vgui2::EditablePanel
{
public:
	CRocketBasePanel();

	virtual void OnChildAdded(vgui2::VPANEL child);
	virtual void PaintBackground();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui2::IScheme *pScheme);
	virtual void OnCommand(const char *command);

	enum EBackgroundState
	{
		BACKGROUND_NONE,
		BACKGROUND_BLACK,
		BACKGROUND_DESKTOPIMAGE,
		BACKGROUND_LOADING,
		BACKGROUND_LOADINGTRANSITION,
	};

	void SetBackgroundRenderState(EBackgroundState state);
	void OnGameUIActivated();
	virtual void RunFrame();
	virtual void PerformLayout();

	// RmlUI input routing. Only meaningful while the RML menu document is
	// shown; dialogs on top of the panel receive their input first.
	virtual void OnCursorMoved(int x, int y);
	virtual void OnMousePressed(vgui2::MouseCode code);
	virtual void OnMouseReleased(vgui2::MouseCode code);
	virtual void OnMouseWheeled(int delta);
	virtual void OnKeyCodePressed(vgui2::KeyCode code);
	virtual void OnKeyCodeTyped(vgui2::KeyCode code);
	virtual void OnKeyCodeReleased(vgui2::KeyCode code);

private:
	void DrawBackgroundImage();
	void OnOpenOptionsDialog(int tab = 0);
	EBackgroundState m_eBackgroundState;

	struct bimage_t
	{
		int imageID;
		int x, y;
		int width, height;
		bool scaled;
		bool fit;
	};
	CUtlVector<bimage_t> m_ImageID;
	int m_iBaseResX, m_iBaseResY;

	typedef vgui2::Panel BaseClass;

	vgui2::DHANDLE<COptionsDialog> m_hOptionsDialog;
	vgui2::DHANDLE<ServerConnectPanel> m_hServerConnectDialog;
	vgui2::DHANDLE<CCreateMultiplayerGameDialog> m_hCreateMultiplayerGameDialog;
	vgui2::DHANDLE<CNewGameDialog> m_hNewGameDialog;
	vgui2::DHANDLE<CLoadGameDialog> m_hLoadGameDialog;
	vgui2::DHANDLE<CSaveGameDialog> m_hSaveGameDialog;
	vgui2::DHANDLE<CGSXOptionsDialog> m_hGSXOpts;
	// misc
	void PositionDialog(vgui2::PHandle dlg);
	void SetupThatFrickinPanel();

	int m_iLoadingImageID;
	bool m_bLevelLoading;
	bool m_bEverActivated;
	bool m_bFadingInMenus;
	bool m_bInitialLoading;
	float m_flFadeMenuStartTime;
	float m_flFadeMenuEndTime;
	bool m_bRenderingBackgroundTransition;
	float m_flTransitionStartTime;
	float m_flTransitionEndTime;
	bool m_bHaveDarkenedBackground;
	bool m_bHaveDarkenedTitleText;
	bool m_bForceTitleTextUpdate;
	float m_flFrameFadeInTime;
	Color m_BackdropColor;

	bool isBHL;
	bool isGSX;
};

//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
extern CRocketBasePanel *RocketBasePanel();

#endif // ROCKETBASEPANEL_H

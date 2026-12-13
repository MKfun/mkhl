#include "OptionsSubUI.h"
#include "../CvarToggleCheckButton.h"

#include "../EngineInterface.h"

#include <KeyValues.h>
#include <vgui_controls/RadioButton.h>

using namespace vgui2;

enum
{
	MENU_STYLE_HL25 = 0, // gsx_hl25menu 1 + gsx_ui03 0
	MENU_STYLE_UI03, // gsx_ui03 1
	MENU_STYLE_NONE, // gsx_hl25menu 0 + gsx_ui03 0 (steam_legacy)
};

COptionsSubUI::COptionsSubUI(vgui2::Panel* parent) : BaseClass(parent, NULL)
{
	m_pMenuStyleHL25 = new RadioButton(this, "MenuStyleHL25", "#GSX_HL25Menu");
	m_pMenuStyleUI03 = new RadioButton(this, "MenuStyleUI03", "#GSX_UI03");
	m_pMenuStyleNone = new RadioButton(this, "MenuStyleNone", "#GSX_MenuStyleNone");

	m_pMenuStyleHL25->AddActionSignalTarget(this);
	m_pMenuStyleUI03->AddActionSignalTarget(this);
	m_pMenuStyleNone->AddActionSignalTarget(this);

	m_pOldFontCheckBox = new CCvarToggleCheckButton(
		this, "OldFont", "#GSX_OldFont", "gsx_oldfont");

	m_pOldConsoleCheckBox = new CCvarToggleCheckButton(
		this, "OldConsole", "#GSX_OldConsole", "gsx_oldconsole");

	m_pNoHDProportionalCheckBox = new CCvarToggleCheckButton(
		this, "NoHDProportional", "#GSX_NoHDProportional", "gsx_nohdproportional");

	m_pMultiProgressCheckBox = new CCvarToggleCheckButton(
		this, "MultiProgress", "#GSX_MultiProgress", "gameui_multiprogress");

	LoadControlSettings("Resource\\OptionsSubUI.res");
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
COptionsSubUI::~COptionsSubUI()
{
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int COptionsSubUI::GetCvarMenuStyle()
{
	if (gEngfuncs.pfnGetCvarFloat("gsx_ui03") != 0)
		return MENU_STYLE_UI03;

	if (gEngfuncs.pfnGetCvarFloat("gsx_hl25menu") != 0)
		return MENU_STYLE_HL25;

	return MENU_STYLE_NONE;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int COptionsSubUI::GetSelectedMenuStyle()
{
	if (m_pMenuStyleUI03->IsSelected())
		return MENU_STYLE_UI03;

	if (m_pMenuStyleHL25->IsSelected())
		return MENU_STYLE_HL25;

	return MENU_STYLE_NONE;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubUI::OnResetData()
{
	int style = GetCvarMenuStyle();
	m_pMenuStyleHL25->SetSelected(style == MENU_STYLE_HL25);
	m_pMenuStyleUI03->SetSelected(style == MENU_STYLE_UI03);
	m_pMenuStyleNone->SetSelected(style == MENU_STYLE_NONE);

	m_pOldFontCheckBox->Reset();
	m_pOldConsoleCheckBox->Reset();
	m_pNoHDProportionalCheckBox->Reset();
	m_pMultiProgressCheckBox->Reset();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubUI::OnApplyChanges()
{
	int style = GetSelectedMenuStyle();
	gEngfuncs.Cvar_SetValue("gsx_hl25menu", style == MENU_STYLE_HL25 ? 1.0f : 0.0f);
	gEngfuncs.Cvar_SetValue("gsx_ui03", style == MENU_STYLE_UI03 ? 1.0f : 0.0f);

	m_pOldFontCheckBox->ApplyChanges();
	m_pOldConsoleCheckBox->ApplyChanges();
	m_pNoHDProportionalCheckBox->ApplyChanges();
	m_pMultiProgressCheckBox->ApplyChanges();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubUI::OnMenuStyleChanged()
{
	if (GetSelectedMenuStyle() != GetCvarMenuStyle())
		PostActionSignal(new KeyValues("ApplyButtonEnable"));
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubUI::OnControlModified(Panel* panel)
{
	PostActionSignal(new KeyValues("ApplyButtonEnable"));
}

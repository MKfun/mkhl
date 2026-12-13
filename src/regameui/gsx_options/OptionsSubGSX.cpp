#include "OptionsSubGSX.h"
#include "../CvarToggleCheckButton.h"
#include "../CvarSlider.h"

#include "../EngineInterface.h"

#include <KeyValues.h>
// #include <vgui2/IScheme.h>
#include <vgui_controls/TextEntry.h>
#include <stdio.h>

using namespace vgui2;

COptionsSubGSX::COptionsSubGSX(vgui2::Panel* parent) : BaseClass(parent, NULL)
{
	m_pHudScaleSlider = new CCvarSlider(this, "HudScaleSlider", "#GSX_HudScale",
		1.0f, 3.0f, "gsx_hud_scale", true);

	m_pHudScaleLabel = new TextEntry(this, "HudScaleLabel");
	m_pHudScaleLabel->AddActionSignalTarget(this);

	m_pShowPosCheckBox = new CCvarToggleCheckButton(
		this, "ShowPos", "#GSX_ShowPos", "cl_showpos");

	m_pFixModelInterpCheckBox = new CCvarToggleCheckButton(
		this, "FixModelInterp", "#GSX_FixModelInterp", "cl_fixmodelinterpolationartifacts");

	m_pCheckGamedirCheckBox = new CCvarToggleCheckButton(
		this, "CheckGamedir", "#GSX_CheckGamedir", "cl_check_gamedir");

	m_pDiscordCheckBox = new CCvarToggleCheckButton(
		this, "Discord", "#GSX_Discord", "gsx_discord");

	m_pWidescreenFovCheckBox = new CCvarToggleCheckButton(
		this, "WidescreenFov", "#GSX_WidescreenFov", "gl_widescreen_yfov");

	m_pPngSnapshotCheckBox = new CCvarToggleCheckButton(
		this, "PngSnapshot", "#GSX_PngSnapshot", "snapshot_png");

	LoadControlSettings("Resource\\OptionsSubGSX.res");

	float hudScale = gEngfuncs.pfnGetCvarFloat("gsx_hud_scale");

	char buf[64];
	_snprintf(buf, sizeof(buf) - 1, " %.1f", hudScale);
	buf[sizeof(buf) - 1] = 0;
	m_pHudScaleLabel->SetText(buf);
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
COptionsSubGSX::~COptionsSubGSX()
{
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubGSX::OnResetData()
{
	m_pHudScaleSlider->Reset();
	m_pShowPosCheckBox->Reset();
	m_pFixModelInterpCheckBox->Reset();
	m_pCheckGamedirCheckBox->Reset();
	m_pDiscordCheckBox->Reset();
	m_pWidescreenFovCheckBox->Reset();
	m_pPngSnapshotCheckBox->Reset();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubGSX::OnApplyChanges()
{
	m_pHudScaleSlider->ApplyChanges();
	m_pShowPosCheckBox->ApplyChanges();
	m_pFixModelInterpCheckBox->ApplyChanges();
	m_pCheckGamedirCheckBox->ApplyChanges();
	m_pDiscordCheckBox->ApplyChanges();
	m_pWidescreenFovCheckBox->ApplyChanges();
	m_pPngSnapshotCheckBox->ApplyChanges();
}

//-----------------------------------------------------------------------------
// Purpose: sets background color & border
//-----------------------------------------------------------------------------
void COptionsSubGSX::ApplySchemeSettings(IScheme* pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pHudScaleLabel->SetBorder(pScheme->GetBorder("ButtonDepressedBorder"));
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubGSX::OnControlModified(Panel* panel)
{
	PostActionSignal(new KeyValues("ApplyButtonEnable"));

	if (panel == m_pHudScaleSlider && m_pHudScaleSlider->HasBeenModified())
	{
		UpdateHudScaleLabel();
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubGSX::OnTextChanged(Panel* panel)
{
	if (panel == m_pHudScaleLabel)
	{
		char buf[64];
		m_pHudScaleLabel->GetText(buf, sizeof(buf));

		float fValue = (float)atof(buf);
		if (fValue >= 1.0)
		{
			m_pHudScaleSlider->SetSliderValue(fValue);
			PostActionSignal(new KeyValues("ApplyButtonEnable"));
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubGSX::UpdateHudScaleLabel()
{
	char buf[64];
	sprintf(buf, " %.1f", m_pHudScaleSlider->GetSliderValue());
	m_pHudScaleLabel->SetText(buf);
}

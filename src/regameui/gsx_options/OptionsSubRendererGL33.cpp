#include "OptionsSubRendererGL33.h"
#include "../CvarToggleCheckButton.h"
#include "../EngineInterface.h"
#include "../LabeledCommandComboBox.h"

#include <KeyValues.h>

using namespace vgui2;

COptionsSubRendererGL33::COptionsSubRendererGL33(vgui2::Panel* parent) : BaseClass(parent, NULL)
{
	m_pShadowMap = new CCvarToggleCheckButton(this, "ShadowMap", "#GSX_ShadowMap", "r_shadowmap");
	m_pShadowFirstPerson = new CCvarToggleCheckButton(this, "ShadowFirstPerson", "#GSX_ShadowFirstPerson", "r_shadowmap_firstperson");
	m_pShadowBrush = new CCvarToggleCheckButton(this, "ShadowBrush", "#GSX_ShadowBrush", "r_shadowmap_brush");

	m_pShadowQuality = new CLabeledCommandComboBox(this, "ShadowQuality");
	m_pShadowQuality->AddItem("#GSX_QualityLow", "r_shadowmap_quality 0\n");
	m_pShadowQuality->AddItem("#GSX_QualityMedium", "r_shadowmap_quality 1\n");
	m_pShadowQuality->AddItem("#GSX_QualityHigh", "r_shadowmap_quality 2\n");
	m_pShadowQuality->AddItem("#GSX_QualityVeryHigh", "r_shadowmap_quality 3\n");

	m_pScreenFx = new CCvarToggleCheckButton(this, "ScreenFx", "#GSX_ScreenFx", "r_screenfx");
	m_pMenuBlur = new CCvarToggleCheckButton(this, "MenuBlur", "#GSX_MenuBlur", "r_menublur");
	m_pMotionBlur = new CCvarToggleCheckButton(this, "MotionBlur", "#GSX_MotionBlur", "r_screenfx_motionblur");

	m_pUnderwater = new CLabeledCommandComboBox(this, "Underwater");
	m_pUnderwater->AddItem("#GSX_UnderwaterOff", "r_underwater_fx 0; r_underwater_pixelate 0\n");
	m_pUnderwater->AddItem("#GSX_UnderwaterFx", "r_underwater_fx 1; r_underwater_pixelate 0\n");
	m_pUnderwater->AddItem("#GSX_UnderwaterPixelate", "r_underwater_fx 0; r_underwater_pixelate 1\n");
	m_pUnderwater->AddItem("#GSX_UnderwaterBoth", "r_underwater_fx 1; r_underwater_pixelate 1\n");
	m_pSoftWater = new CCvarToggleCheckButton(this, "SoftWater", "#GSX_SoftWater", "r_softwater");
	m_pSky = new CLabeledCommandComboBox(this, "Sky");
	m_pSky->AddItem("#GSX_SkyTextured", "r_sky_shader 0\n");
	m_pSky->AddItem("#GSX_SkyProcedural", "r_sky_shader 1\n");

	m_pFlashlightSpot = new CCvarToggleCheckButton(this, "FlashlightSpot", "#GSX_FlashlightSpot", "r_flashlight_spot");
	m_pFlashlightSpot->SetVisible(false);

	m_pWad3Luma = new CCvarToggleCheckButton(this, "Wad3Luma", "#GSX_Wad3Luma", "r_allow_wad3_luma");
	m_pWad3Luma->SetVisible(false);

	LoadControlSettings("Resource\\OptionsSubRendererGL33.res");
	OnResetData();
}

COptionsSubRendererGL33::~COptionsSubRendererGL33()
{
}

void COptionsSubRendererGL33::OnResetData()
{
	m_pShadowMap->Reset();
	m_pShadowFirstPerson->Reset();
	m_pShadowBrush->Reset();
	m_pScreenFx->Reset();
	m_pMenuBlur->Reset();
	m_pMotionBlur->Reset();
	m_pSoftWater->Reset();
	m_pFlashlightSpot->Reset();
	m_pWad3Luma->Reset();

	int quality = (int)gEngfuncs.pfnGetCvarFloat("r_shadowmap_quality");
	if (quality < 0)
		quality = 0;
	else if (quality > 3)
		quality = 3;

	m_pShadowQuality->SetInitialItem(quality);
	int underwater = gEngfuncs.pfnGetCvarFloat("r_underwater_fx") != 0.0f ? 1 : 0;
	if (gEngfuncs.pfnGetCvarFloat("r_underwater_pixelate") != 0.0f)
		underwater |= 2;

	m_pUnderwater->SetInitialItem(underwater);
	m_pSky->SetInitialItem(gEngfuncs.pfnGetCvarFloat("r_sky_shader") != 0.0f ? 1 : 0);
	UpdateControls();
}

void COptionsSubRendererGL33::OnApplyChanges()
{
	m_pShadowMap->ApplyChanges();
	m_pShadowFirstPerson->ApplyChanges();
	m_pShadowBrush->ApplyChanges();
	m_pScreenFx->ApplyChanges();
	m_pMenuBlur->ApplyChanges();
	m_pMotionBlur->ApplyChanges();
	m_pSoftWater->ApplyChanges();

	if (m_pFlashlightSpot->HasBeenModified())
		m_pFlashlightSpot->ApplyChanges();

	if (m_pWad3Luma->HasBeenModified())
		m_pWad3Luma->ApplyChanges();

	if (m_pShadowQuality->HasBeenModified())
		m_pShadowQuality->ApplyChanges();

	if (m_pUnderwater->HasBeenModified())
		m_pUnderwater->ApplyChanges();
		
	if (m_pSky->HasBeenModified())
		m_pSky->ApplyChanges();
}

void COptionsSubRendererGL33::UpdateControls()
{
	bool shadows = m_pShadowMap->IsSelected();
	bool effects = m_pScreenFx->IsSelected();

	m_pShadowFirstPerson->SetEnabled(shadows);
	m_pShadowBrush->SetEnabled(shadows);
	m_pShadowQuality->SetEnabled(shadows);
	SetControlEnabled( "QualityTitle", shadows );

	m_pMenuBlur->SetEnabled(effects);
	m_pMotionBlur->SetEnabled(effects);
	m_pUnderwater->SetEnabled(effects);
}

void COptionsSubRendererGL33::OnControlModified()
{
	PostActionSignal(new KeyValues("ApplyButtonEnable"));
}

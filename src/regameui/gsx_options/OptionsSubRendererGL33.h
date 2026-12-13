#ifndef OPTIONS_SUB_RENDERER_GL33_H
#define OPTIONS_SUB_RENDERER_GL33_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyPage.h>

class CCvarToggleCheckButton;
class CLabeledCommandComboBox;

class COptionsSubRendererGL33 : public vgui2::PropertyPage
{
	DECLARE_CLASS_SIMPLE(COptionsSubRendererGL33, vgui2::PropertyPage);

public:
	COptionsSubRendererGL33(vgui2::Panel* parent);
	~COptionsSubRendererGL33();

	virtual void OnResetData();
	virtual void OnApplyChanges();

private:
	MESSAGE_FUNC(OnControlModified, "ControlModified");
	MESSAGE_FUNC( UpdateControls, "CheckButtonChecked" );

	CCvarToggleCheckButton* m_pShadowMap;
	CCvarToggleCheckButton* m_pShadowFirstPerson;
	CCvarToggleCheckButton* m_pShadowBrush;
	CLabeledCommandComboBox* m_pShadowQuality;

	CCvarToggleCheckButton* m_pScreenFx;
	CCvarToggleCheckButton* m_pMenuBlur;
	CCvarToggleCheckButton* m_pMotionBlur;
	CLabeledCommandComboBox* m_pUnderwater;
	CCvarToggleCheckButton* m_pSoftWater;
	CLabeledCommandComboBox* m_pSky;
	CCvarToggleCheckButton* m_pFlashlightSpot;
	CCvarToggleCheckButton* m_pWad3Luma;
};

#endif // OPTIONS_SUB_RENDERER_GL33_H

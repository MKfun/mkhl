#ifndef OPTIONS_SUB_GSX_H
#define OPTIONS_SUB_GSX_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyPage.h>

class CCvarToggleCheckButton;
class CCvarSlider;

namespace vgui2
{
	class Panel;
	class TextEntry;
}

class COptionsSubGSX : public vgui2::PropertyPage
{
	DECLARE_CLASS_SIMPLE(COptionsSubGSX, vgui2::PropertyPage);

public:
	COptionsSubGSX(vgui2::Panel* parent);
	~COptionsSubGSX();

	virtual void OnResetData();
	virtual void OnApplyChanges();

protected:
	virtual void ApplySchemeSettings(vgui2::IScheme* pScheme);

private:
	MESSAGE_FUNC_PTR(OnControlModified, "ControlModified", panel);
	MESSAGE_FUNC_PTR(OnTextChanged, "TextChanged", panel);

	void UpdateHudScaleLabel();

	CCvarSlider* m_pHudScaleSlider;
	vgui2::TextEntry* m_pHudScaleLabel;

	CCvarToggleCheckButton*	m_pShowPosCheckBox;
	CCvarToggleCheckButton*	m_pFixModelInterpCheckBox;
	CCvarToggleCheckButton*	m_pCheckGamedirCheckBox;
	CCvarToggleCheckButton*	m_pDiscordCheckBox;
	CCvarToggleCheckButton*	m_pWidescreenFovCheckBox;
	CCvarToggleCheckButton*	m_pPngSnapshotCheckBox;
};

#endif // OPTIONS_SUB_GSX_H

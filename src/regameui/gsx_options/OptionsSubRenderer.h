#ifndef OPTIONS_SUB_RENDERER_H
#define OPTIONS_SUB_RENDERER_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyPage.h>

class CCvarToggleCheckButton;
class CCvarSlider;
class CLabeledCommandComboBox;

namespace vgui2
{
	class Panel;
	class TextEntry;
}

class COptionsSubRenderer : public vgui2::PropertyPage
{
	DECLARE_CLASS_SIMPLE(COptionsSubRenderer, vgui2::PropertyPage);

public:
	COptionsSubRenderer(vgui2::Panel* parent);
	~COptionsSubRenderer();

	virtual void OnResetData();
	virtual void OnApplyChanges();

protected:
	virtual void ApplySchemeSettings(vgui2::IScheme* pScheme);

private:
	MESSAGE_FUNC_PTR(OnControlModified, "ControlModified", panel);
	MESSAGE_FUNC_PTR(OnTextChanged, "TextChanged", panel);

	void InitTextureModeCombo();
	void UpdatePicmipLabel();
	void UpdateDecalsLabel();

	// OpenGL
	CLabeledCommandComboBox* m_pTextureModeCombo;
	CCvarToggleCheckButton*	m_pOverbrightCheckBox;
	CCvarToggleCheckButton*	m_pDynamicCheckBox;
	CCvarSlider* m_pPicmipSlider;
	vgui2::TextEntry* m_pPicmipLabel;

	// Generic settings
	CCvarToggleCheckButton*	m_pViewModelCheckBox;
	CCvarSlider* m_pDecalsSlider;
	vgui2::TextEntry* m_pDecalsLabel;
};

#endif // OPTIONS_SUB_RENDERER_H

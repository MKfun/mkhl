#ifndef OPTIONS_SUB_UI_H
#define OPTIONS_SUB_UI_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyPage.h>

class CCvarToggleCheckButton;

namespace vgui2
{
	class Panel;
	class RadioButton;
}

class COptionsSubUI : public vgui2::PropertyPage
{
	DECLARE_CLASS_SIMPLE(COptionsSubUI, vgui2::PropertyPage);

public:
	COptionsSubUI(vgui2::Panel* parent);
	~COptionsSubUI();

	virtual void OnResetData();
	virtual void OnApplyChanges();

private:
	MESSAGE_FUNC_PTR(OnControlModified, "ControlModified", panel);
	MESSAGE_FUNC(OnMenuStyleChanged, "RadioButtonChecked");

	int GetSelectedMenuStyle();
	int GetCvarMenuStyle();

	vgui2::RadioButton*	m_pMenuStyleHL25;
	vgui2::RadioButton*	m_pMenuStyleUI03;
	vgui2::RadioButton*	m_pMenuStyleNone;
	CCvarToggleCheckButton*	m_pOldFontCheckBox;
	CCvarToggleCheckButton*	m_pOldConsoleCheckBox;
	CCvarToggleCheckButton*	m_pNoHDProportionalCheckBox;
	CCvarToggleCheckButton*	m_pMultiProgressCheckBox;
};

#endif // OPTIONS_SUB_UI_H

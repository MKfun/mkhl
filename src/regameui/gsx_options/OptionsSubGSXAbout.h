#ifndef OPTIONS_SUB_GSX_ABOUT_H
#define OPTIONS_SUB_GSX_ABOUT_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyPage.h>

namespace vgui2
{
	class Label;
	class Panel;
}

class COptionsSubGSXAbout : public vgui2::PropertyPage
{
	DECLARE_CLASS_SIMPLE(COptionsSubGSXAbout, vgui2::PropertyPage);

public:
	COptionsSubGSXAbout(vgui2::Panel* parent);
	~COptionsSubGSXAbout();

private:
	void OnCommand( const char *command ) override;

	vgui2::Label *m_pVersionLabel;
};

#endif // OPTIONS_SUB_GSX_ABOUT_H

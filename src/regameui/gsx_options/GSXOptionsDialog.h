#ifndef GSXOPTIONSDIALOG_H
#define GSXOPTIONSDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyDialog.h>

//-----------------------------------------------------------------------------
// Purpose: GSX options dialog
//-----------------------------------------------------------------------------
class CGSXOptionsDialog : public vgui2::PropertyDialog
{
public:
	CGSXOptionsDialog(vgui2::Panel* parent);
	~CGSXOptionsDialog();

	void Run();
	virtual void Activate();

protected:
	virtual void SetTitle(const char* title, bool surfaceTitle);
	virtual void OnClose();

	typedef vgui2::PropertyDialog BaseClass;
};

#endif // GSXOPTIONSDIALOG_H

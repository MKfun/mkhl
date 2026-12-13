#include "GSXOptionsDialog.h"

#include <KeyValues.h>
#include <vgui_controls/PropertySheet.h>

#include "OptionsSubGSX.h"
#include "OptionsSubUI.h"
#include "OptionsSubRenderer.h"
#include "OptionsSubRendererGL33.h"
#include "OptionsSubGSXAbout.h"

using namespace vgui2;

// #include "Taskbar.h"
// extern CTaskbar* g_pTaskbar;
#include <vgui/ILocalize.h>

#include "../EngineInterface.h"

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGSXOptionsDialog::CGSXOptionsDialog(vgui2::Panel* parent) : BaseClass(parent, "GSXOptionsDialog")
{
	// SetHDProportional( true );
	SetBounds(0, 0, (512), (406));
	SetSizeable(false);
	// SetCloseSound("sound/UI/launch_dnmenu1.wav");

	// g_pTaskbar->AddTask(GetVPanel());

	SetTitle("#GSX_Options", true);

	AddPage(new COptionsSubGSX(this), "#GSX_Tab_GSX");
	AddPage(new COptionsSubUI(this), "#GSX_Tab_UI");
	AddPage(new COptionsSubRenderer(this), "#GSX_Tab_Renderer");

	if (gEngfuncs.pfnGetCvarFloat("gl_gl33") != 0.0f)
		AddPage(new COptionsSubRendererGL33(this), "#GSX_Tab_RendererGL33");

	AddPage(new COptionsSubGSXAbout(this), "#GSX_Tab_About");

	SetApplyButtonVisible(true);

	GetPropertySheet()->SetTabWidth((72));
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGSXOptionsDialog::~CGSXOptionsDialog()
{
}

//-----------------------------------------------------------------------------
// Purpose: Overrides the base class so it can setup the taskbar title properly
//-----------------------------------------------------------------------------
void CGSXOptionsDialog::SetTitle(const char* title, bool surfaceTitle)
{
	BaseClass::SetTitle(title, surfaceTitle);
}

//-----------------------------------------------------------------------------
// Purpose: Brings the dialog to the fore
//-----------------------------------------------------------------------------
void CGSXOptionsDialog::Activate()
{
	BaseClass::Activate();
	EnableApplyButton(false);
}

//-----------------------------------------------------------------------------
// Purpose: Opens the dialog
//-----------------------------------------------------------------------------
void CGSXOptionsDialog::Run()
{
	SetTitle("#GSX_Options", true);
	Activate();
}

//-----------------------------------------------------------------------------
// Purpose: Deletes the dialog on close
//-----------------------------------------------------------------------------
void CGSXOptionsDialog::OnClose()
{
	BaseClass::OnClose();
	MarkForDeletion();
}

#include "OptionsSubRenderer.h"
#include "../CvarToggleCheckButton.h"
#include "../CvarSlider.h"
#include "../LabeledCommandComboBox.h"

#include "../EngineInterface.h"
#include <IGameUIFuncs.h>

#include <KeyValues.h>
// #include <vgui2/IScheme.h>
#include <vgui_controls/TextEntry.h>
#include <stdio.h>

using namespace vgui2;

static const struct
{
	const char* label;
	const char* mode;
} s_TextureModes[] =
{
	{ "#GSX_Tex_Nearest",			"GL_NEAREST" },
	{ "#GSX_Tex_Linear",			"GL_LINEAR" },
	{ "#GSX_Tex_NearestMipNearest",	"GL_NEAREST_MIPMAP_NEAREST" },
	{ "#GSX_Tex_LinearMipNearest",	"GL_LINEAR_MIPMAP_NEAREST" },
	{ "#GSX_Tex_NearestMipLinear",	"GL_NEAREST_MIPMAP_LINEAR" },
	{ "#GSX_Tex_LinearMipLinear",	"GL_LINEAR_MIPMAP_LINEAR" },
};

COptionsSubRenderer::COptionsSubRenderer(vgui2::Panel* parent) : BaseClass(parent, NULL)
{
	// OpenGL settings
	m_pTextureModeCombo = new CLabeledCommandComboBox(this, "TextureMode");

	m_pOverbrightCheckBox = new CCvarToggleCheckButton(
		this, "Overbright", "#GSX_Overbright", "gl_overbright");

	m_pDynamicCheckBox = new CCvarToggleCheckButton(
		this, "Dynamic", "#GSX_Dynamic", "r_dynamic");

	m_pPicmipSlider = new CCvarSlider(this, "PicmipSlider", "#GSX_Picmip",
		0.0f, 4.0f, "gl_picmip", true);

	m_pPicmipLabel = new TextEntry(this, "PicmipLabel");
	m_pPicmipLabel->AddActionSignalTarget(this);

	// Generic settings
	m_pViewModelCheckBox = new CCvarToggleCheckButton(
		this, "ViewModel", "#GSX_ViewModel", "r_drawviewmodel");

	m_pDecalsSlider = new CCvarSlider(this, "DecalsSlider", "#GSX_Decals",
		0.0f, 4096.0f, "r_decals", true);

	m_pDecalsLabel = new TextEntry(this, "DecalsLabel");
	m_pDecalsLabel->AddActionSignalTarget(this);

	LoadControlSettings("Resource\\OptionsSubRenderer.res");

	char buf[64];
	_snprintf(buf, sizeof(buf) - 1, " %.0f", gEngfuncs.pfnGetCvarFloat("gl_picmip"));
	buf[sizeof(buf) - 1] = 0;
	m_pPicmipLabel->SetText(buf);

	_snprintf(buf, sizeof(buf) - 1, " %.0f", gEngfuncs.pfnGetCvarFloat("r_decals"));
	buf[sizeof(buf) - 1] = 0;
	m_pDecalsLabel->SetText(buf);

	char renderer[64] = { 0 };
	int windowed = 0, hdmodels = 0, addons = 0, vidlevel = 0;
	gameuifuncs->GetCurrentRenderer(renderer, sizeof(renderer), &windowed, &hdmodels, &addons, &vidlevel);

	if (!stricmp(renderer, "software"))
	{
		m_pTextureModeCombo->SetEnabled(false);
		m_pOverbrightCheckBox->SetEnabled(false);
		m_pDynamicCheckBox->SetEnabled(false);
		m_pPicmipSlider->SetEnabled(false);
		m_pPicmipLabel->SetEnabled(false);

		Panel* pLabel;
		if ((pLabel = FindChildByName("TextureModeTitle")) != NULL)
			pLabel->SetEnabled(false);
		if ((pLabel = FindChildByName("PicmipTitle")) != NULL)
			pLabel->SetEnabled(false);
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
COptionsSubRenderer::~COptionsSubRenderer()
{
}

//-----------------------------------------------------------------------------
// Purpose: builds the texture filtering combo and selects the current mode
//-----------------------------------------------------------------------------
void COptionsSubRenderer::InitTextureModeCombo()
{
	m_pTextureModeCombo->DeleteAllItems();

	char command[128];
	for (int i = 0; i < (int)(sizeof(s_TextureModes) / sizeof(s_TextureModes[0])); i++)
	{
		_snprintf(command, sizeof(command) - 1, "gl_texturemode %s", s_TextureModes[i].mode);
		command[sizeof(command) - 1] = 0;
		m_pTextureModeCombo->AddItem(s_TextureModes[i].label, command);
	}

	const char *current = gEngfuncs.pfnGetCvarString("gl_texturemode");
	int selected = (int)(sizeof(s_TextureModes) / sizeof(s_TextureModes[0])) - 1;
	if (current && current[0])
	{
		for (int i = 0; i < (int)(sizeof(s_TextureModes) / sizeof(s_TextureModes[0])); i++)
		{
			if (!stricmp(current, s_TextureModes[i].mode))
			{
				selected = i;
				break;
			}
		}
	}

	m_pTextureModeCombo->SetInitialItem(selected);
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::OnResetData()
{
	InitTextureModeCombo();
	m_pOverbrightCheckBox->Reset();
	m_pDynamicCheckBox->Reset();
	m_pPicmipSlider->Reset();
	m_pViewModelCheckBox->Reset();
	m_pDecalsSlider->Reset();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::OnApplyChanges()
{
	m_pTextureModeCombo->ApplyChanges();
	m_pOverbrightCheckBox->ApplyChanges();
	m_pDynamicCheckBox->ApplyChanges();
	m_pPicmipSlider->ApplyChanges();
	m_pViewModelCheckBox->ApplyChanges();
	m_pDecalsSlider->ApplyChanges();
}

//-----------------------------------------------------------------------------
// Purpose: sets background color & border
//-----------------------------------------------------------------------------
void COptionsSubRenderer::ApplySchemeSettings(IScheme* pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pPicmipLabel->SetBorder(pScheme->GetBorder("ButtonDepressedBorder"));
	m_pDecalsLabel->SetBorder(pScheme->GetBorder("ButtonDepressedBorder"));
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::OnControlModified(Panel* panel)
{
	PostActionSignal(new KeyValues("ApplyButtonEnable"));

	if (panel == m_pPicmipSlider && m_pPicmipSlider->HasBeenModified())
	{
		UpdatePicmipLabel();
	}
	else if (panel == m_pDecalsSlider && m_pDecalsSlider->HasBeenModified())
	{
		UpdateDecalsLabel();
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::OnTextChanged(Panel* panel)
{
	if (panel == m_pPicmipLabel)
	{
		char buf[64];
		m_pPicmipLabel->GetText(buf, sizeof(buf));

		float fValue = (float)atof(buf);
		if (fValue >= 0.0)
		{
			m_pPicmipSlider->SetSliderValue(fValue);
			PostActionSignal(new KeyValues("ApplyButtonEnable"));
		}
	}
	else if (panel == m_pDecalsLabel)
	{
		char buf[64];
		m_pDecalsLabel->GetText(buf, sizeof(buf));

		float fValue = (float)atof(buf);
		if (fValue >= 0.0)
		{
			m_pDecalsSlider->SetSliderValue(fValue);
			PostActionSignal(new KeyValues("ApplyButtonEnable"));
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::UpdatePicmipLabel()
{
	char buf[64];
	sprintf(buf, " %.0f", m_pPicmipSlider->GetSliderValue());
	m_pPicmipLabel->SetText(buf);
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void COptionsSubRenderer::UpdateDecalsLabel()
{
	char buf[64];
	sprintf(buf, " %.0f", m_pDecalsSlider->GetSliderValue());
	m_pDecalsLabel->SetText(buf);
}

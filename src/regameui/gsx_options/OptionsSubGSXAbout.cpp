#include "OptionsSubGSXAbout.h"

#include "FileSystem.h"
// #include "goldsrcplus.h"

#include <tier1/utlvector.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/Controls.h>
#include <vgui_controls/Frame.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/RichText.h>
#include <vstdlib/strtools.h>

using namespace vgui2;

COptionsSubGSXAbout::COptionsSubGSXAbout(vgui2::Panel* parent) : BaseClass(parent, NULL)
{
	m_pVersionLabel = new Label(this, "VersionLabel", "1.7.0");

	LoadControlSettings("Resource\\OptionsSubGSXAbout.res");

	m_pVersionLabel->SetText("1.7.0");
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
COptionsSubGSXAbout::~COptionsSubGSXAbout()
{
}

void COptionsSubGSXAbout::OnCommand( const char *command )
{
	if ( stricmp( command, "ShowCredits" ) )
	{
		BaseClass::OnCommand( command );
		return;
	}

	Frame *dialog = new Frame( this, "GSXCreditsDialog", false );

	// dialog->SetHDProportional( true );
	dialog->SetTitle( "#GSX_Credits", false );
	dialog->SetSizeable( false );
	dialog->SetMenuButtonVisible( false );
	dialog->SetDeleteSelfOnClose( true );

	const int wide = (432);
	const int tall = (288);
	const int margin = (12);
	const int textTop = (32);
	const int buttonWide = (88);
	const int buttonTall = (24);
	const int buttonY = tall - margin - buttonTall;

	dialog->SetSize( wide, tall );

	RichText *text = new RichText(dialog, "CreditsText");
	Button *close = new Button( dialog, "CloseButton", "#GameUI_Close" );

	text->SetBounds( margin, textTop, wide - 2 * margin, buttonY - textTop - margin );
	text->SetVerticalScrollbar( true );
	text->SetFgColor( Color( 0, 255, 255, 255 ) );
	close->SetBounds( wide - margin - buttonWide, buttonY, buttonWide, buttonTall );
	close->SetTabPosition( 1 );
	close->SetCommand( "Close" );

	// ScriptedSnark: TODO: hardcode credits
	if (FileHandle_t file = g_pFullFileSystem->Open("resource/gsx_credits.txt", "rb", "DEFAULTGAME"))
	{
		const unsigned int size = g_pFullFileSystem->Size(file);

		if ( size > 0 && size < INT_MAX / sizeof( wchar_t ) )
		{
			CUtlVector<char> bytes;

			bytes.SetCount( size + 1 );

			if (g_pFullFileSystem->Read(bytes.Base(), size, file) == (int)size)
			{
				bytes[size] = '\0';

				const char *input = bytes.Base();
				char *output = bytes.Base();

				if ( size >= 3 && !memcmp( input, "\xEF\xBB\xBF", 3 ) )
					input += 3;

				for ( ; *input; ++input )
				{
					if ( *input != '\r' || input[1] != '\n' )
						*output++ = *input;
				}
				*output = '\0';

				CUtlVector<wchar_t> contents;

				contents.SetCount( output - bytes.Base() + 1 );

				const int converted = Q_UTF8ToUnicode( bytes.Base(), contents.Base(), contents.Count() * sizeof( wchar_t ) );

				if ( converted > 0 && contents[0] )
					text->SetText( contents.Base() );
			}
		}

		g_pFullFileSystem->Close(file);
	}

	dialog->DoModal();
}

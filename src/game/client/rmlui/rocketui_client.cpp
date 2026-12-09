#include <convar.h>
#include <tier0/dbg.h>

#include "rocket_interface.h"

// Client-side policy cvars. rocketui itself does not know about them.
ConVar rocket_enable("rocket_enable", "1", 0, "Enables RocketUI");
ConVar rocket_hud_scale("rocket_hud_scale", "1.0", FCVAR_ARCHIVE, "Hud scale modifier");

CON_COMMAND(rocket_reload, "Reloads all RocketUI Documents")
{
	if (RocketUI() && RocketUI()->ReloadDocuments())
		Msg("[RocketUI] Documents Reloaded.\n");
	else
		Msg("[RocketUI] Error reloading Documents!\n");
}

CON_COMMAND(rocket_debug, "Open/Close the RocketUI Debugger")
{
	if (RocketUI())
		RocketUI()->ToggleDebugger();
}

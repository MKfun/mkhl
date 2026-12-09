#include "rocket_steam.h"

#include <steam/steam_api.h>

namespace
{
CSteamAPIContext g_SteamContext;
bool g_bSteamInitialised = false;
bool g_bSteamAvailable = false;

void EnsureSteam()
{
	if (g_bSteamInitialised)
		return;

	g_bSteamInitialised = true;

	if (!SteamAPI_IsAvailable())
		return;

	// Idempotent: the client may already have called this. Failure is not
	// fatal, the avatar code simply falls back to the default image.
	SteamAPI_InitSafe();

	g_bSteamAvailable = g_SteamContext.Init();
}
} // namespace

bool RocketUI_InitSteam()
{
	EnsureSteam();
	return g_bSteamAvailable;
}

ISteamFriends *RocketUI_SteamFriends()
{
	EnsureSteam();
	return g_bSteamAvailable ? g_SteamContext.SteamFriends() : nullptr;
}

ISteamUtils *RocketUI_SteamUtils()
{
	EnsureSteam();
	return g_bSteamAvailable ? g_SteamContext.SteamUtils() : nullptr;
}

#ifndef ROCKET_STEAM_H
#define ROCKET_STEAM_H

class ISteamFriends;
class ISteamUtils;

// Lazily brings up a module-local CSteamAPIContext. Returns false when Steam
// is unavailable (e.g. a non-Steam engine build).
bool RocketUI_InitSteam();

ISteamFriends *RocketUI_SteamFriends();
ISteamUtils *RocketUI_SteamUtils();

#endif // ROCKET_STEAM_H

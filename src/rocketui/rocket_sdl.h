#ifndef ROCKET_SDL_H
#define ROCKET_SDL_H

#include "SDL2/SDL.h"

/**
 * Module-local runtime SDL2 loader. rocketui.so must be self-contained: GameUI
 * can run before client.so is loaded, so it cannot share the client's instance.
 */
class CSDLRuntime
{
public:
	decltype(SDL_GetRelativeMouseState) *GetRelativeMouseState = nullptr;
	decltype(SDL_SetRelativeMouseMode) *SetRelativeMouseMode = nullptr;
	decltype(SDL_NumJoysticks) *NumJoysticks = nullptr;
	decltype(SDL_IsGameController) *IsGameController = nullptr;
	decltype(SDL_GameControllerOpen) *GameControllerOpen = nullptr;
	decltype(SDL_GameControllerClose) *GameControllerClose = nullptr;
	decltype(SDL_GameControllerName) *GameControllerName = nullptr;
	decltype(SDL_GameControllerGetAxis) *GameControllerGetAxis = nullptr;
	decltype(SDL_GameControllerGetButton) *GameControllerGetButton = nullptr;
	decltype(SDL_JoystickUpdate) *JoystickUpdate = nullptr;
	decltype(SDL_GetMouseState) *GetMouseState = nullptr;
	decltype(SDL_GetModState) *GetModState = nullptr;
	decltype(SDL_GL_GetProcAddress) *GL_GetProcAddress = nullptr;
	decltype(SDL_AddEventWatch) *AddEventWatch = nullptr;
	decltype(SDL_DelEventWatch) *DelEventWatch = nullptr;
	decltype(SDL_StartTextInput) *StartTextInput = nullptr;
	decltype(SDL_StopTextInput) *StopTextInput = nullptr;
	decltype(SDL_IsTextInputActive) *IsTextInputActive = nullptr;
	decltype(SDL_SetClipboardText) *SetClipboardText = nullptr;
	decltype(SDL_GetClipboardText) *GetClipboardText = nullptr;
	decltype(SDL_HasClipboardText) *HasClipboardText = nullptr;
	decltype(SDL_free) *Free = nullptr;

	void ShowSimpleMessageBox(Uint32 flags, const char *title, const char *message);

	/**
	 * Sets SDL function pointers.
	 */
	void Init();

	/**
	 * Returns true if all function pointers are valid.
	 */
	bool IsGood();

private:
	bool m_bIsGood = false;

	void InitWindows();
	void InitOther();
};

CSDLRuntime *GetSDL();

#endif // ROCKET_SDL_H

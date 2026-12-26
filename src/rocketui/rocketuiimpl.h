#ifndef KISAKSTRIKE_ROCKETUI_H
#define KISAKSTRIKE_ROCKETUI_H

#include <mathlib/mathlib.h>
#include "wrect.h"
#include "cdll_int.h"
#include "tier1/utlstring.h"
#include "tier1/utlvector.h"
#include "rocket_interface.h"

#pragma push_macro("Assert")
#undef Assert
#include "RmlUi/Core/ElementDocument.h"
#pragma pop_macro("Assert")

typedef struct lua_State lua_State;
class IGameUIFuncs;

class RocketUIImpl : public IRocketUI
{
public:
	static RocketUIImpl m_Instance;

public:
	RocketUIImpl();

	/** IRocketUI **/
	void GetInterfaceVersion(int &major, int &minor) override;
	bool Init(const RocketUIInit_t *init) override;
	void Shutdown() override;
	bool IsInitialized() override;

	void *GetLuaState() override;

	void RunFrame(float time) override;
	bool ReloadDocuments() override;

	bool HandleInputEvent(bool keyDown, int keyNumber, const char *bindName) override;
	void DenyInputToGame(bool value, const char *why) override;
	bool IsConsumingInput() override;
	void EnableCursor(bool state) override;
	void SetCursorCallback(RocketUICursorCallback fn, void *user) override;
	void SetMenuCommandCallback(RocketUICommandCallback fn, void *user) override;
	void DispatchMenuCommand(const char *command) override;

	Rml::ElementDocument *LoadDocumentFile(Rml::Context *ctx, const char *tag, const char *pathId, const char *filepath) override;
	Rml::ElementDocument *LoadDocumentFileIntoHud(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs) override;
	Rml::ElementDocument *LoadDocumentFileIntoMenu(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs) override;

	void RenderHUDFrame() override;
	void RenderMenuFrame() override;
	Rml::Context *AccessHudContext() override;
	Rml::Context *AccessMenuContext() override;

	void SetScreenSize(int width, int height) override;
	Rml::Context *CreateContext(const char *name, int width, int height) override;
	Rml::Context *GetContext(const char *name) override;
	void DestroyContext(const char *name) override;
	void Update(Rml::Context *ctx) override;
	void Render(Rml::Context *ctx) override;
	void SetActiveContext(Rml::Context *ctx) override;
	void SetInputContext(Rml::Context *ctx) override;

	void RegisterPauseMenu(void (*showPauseMenuFunc)(void)) override;

	/** Local helpers **/
	void ToggleDebugger() override;
	Rml::Context *GetCurrentContext() { return m_ctxCurrent; }
	Rml::Context *GetActiveInputContext();
	float GetTime() const { return m_fTime; }
	IGameUIFuncs *GetGameUIFuncs() const { return m_pGameUIFuncs; }

private:
	bool LoadFont(const char *filepath, const char *fontName, const char *path);
	bool LoadFonts();
	bool InitSteam();

private:
	// Fonts must outlive RmlUI; freetype keeps pointers into this memory.
	CUtlVector<unsigned char *> m_fontAllocs;
	CUtlVector<CUtlString> m_inputConsumers;

	float m_fTime = 0.0f;
	bool m_bCursorVisible = false;
	bool m_bInitialised = false;
	int m_iRefCount = 0;
	int m_screenWidth = 0;
	int m_screenHeight = 0;

	lua_State *m_luaState = nullptr;

	Rml::Context *m_ctxMenu = nullptr;
	Rml::Context *m_ctxHud = nullptr;
	Rml::Context *m_ctxCurrent = nullptr;
	Rml::Context *m_ctxInput = nullptr;

	bool m_isDebuggerOpen = false;
	void (*m_togglePauseMenuFunc)(void) = nullptr;

	// Document reload callbacks are owned by the UI consumer.
	CUtlVector<documentReloadFuncs *> m_documentReloadFuncs;

	// If > 0, input is being consumed and the game must not see it.
	int m_numInputConsumers = 0;

	RocketUICursorCallback m_cursorCallback = nullptr;
	void *m_cursorUser = nullptr;

	RocketUICommandCallback m_menuCommandCallback = nullptr;
	void *m_menuCommandUser = nullptr;
	IGameUIFuncs *m_pGameUIFuncs = nullptr;
};

#endif // KISAKSTRIKE_ROCKETUI_H

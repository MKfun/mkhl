#ifndef __ROCKETUI_H__
#define __ROCKETUI_H__

#include <tier1/interface.h>

#define ROCKETUI_INTERFACE_VERSION "RocketUI002"

struct cl_enginefunc_t;

namespace Rml
{
class Context;
class ElementDocument;
}

class IRocketUI;
extern IRocketUI *g_pRocketUI;

inline IRocketUI *RocketUI()
{
	return g_pRocketUI;
}

// Called when RmlUI wants to show or hide the mouse cursor. The owner of the
// UI (client or GameUI) decides what this actually means for the engine.
typedef void (*RocketUICursorCallback)(bool visible, void *user);

// Called when a document invokes the rocketui_command('name') Lua helper.
// The UI consumer decides which commands are meaningful.
typedef void (*RocketUICommandCallback)(const char *command, void *user);

// Hot-reload callbacks are owned by the UI consumer. rocketui only stores the
// pointers and calls them on ReloadDocuments().
typedef struct
{
	void (*LoadDocument)(void);
	void (*UnloadDocument)(void);
} documentReloadFuncs;

struct RocketUIInit_t
{
	// Must be set to sizeof(RocketUIInit_t). Protects against mixing modules
	// built at different times.
	int structSize;

	CreateInterfaceFn *factories;
	int factoryCount;

	// Original engine function table, before client-side hooks.
	const cl_enginefunc_t *engineFuncs;

	// Retained for ABI compatibility. Lua module paths are resolved through
	// g_pFullFileSystem, so the game directory no longer needs to be passed.
	const char *gameDir;

	int screenWidth;
	int screenHeight;
};

class IRocketUI : public IBaseInterface
{
public:
	virtual void GetInterfaceVersion(int &major, int &minor) = 0;

	// Ref-counted. The first call performs full initialisation; later calls
	// only update the screen size and increase the reference count.
	virtual bool Init(const RocketUIInit_t *init) = 0;
	virtual void Shutdown() = 0;
	virtual bool IsInitialized() = 0;

	// Module-owned Lua state shared by every RmlUI consumer.
	virtual void *GetLuaState() = 0;

	// Updates every context created by the module.
	virtual void RunFrame(float time) = 0;

	// Reload all documents registered through LoadDocumentFileInto*().
	virtual bool ReloadDocuments() = 0;

	// Feed input into the active context. Returns true when the game should
	// not receive the input.
	virtual bool HandleInputEvent(bool keyDown, int keyNumber, const char *bindName) = 0;
	virtual void DenyInputToGame(bool value, const char *why = "Unknown") = 0;
	virtual bool IsConsumingInput() = 0;
	virtual void EnableCursor(bool state) = 0;
	virtual void SetCursorCallback(RocketUICursorCallback fn, void *user) = 0;

	// Receives commands raised from RML documents via rocketui_command('...').
	virtual void SetMenuCommandCallback(RocketUICommandCallback fn, void *user) = 0;
	virtual void DispatchMenuCommand(const char *command) = 0;

	// Document manipulation.
	virtual Rml::ElementDocument *LoadDocumentFile(Rml::Context *ctx, const char *tag, const char *pathId, const char *filepath) = 0;
	virtual Rml::ElementDocument *LoadDocumentFileIntoHud(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs) = 0;
	virtual Rml::ElementDocument *LoadDocumentFileIntoMenu(const char *tag, const char *pathId, const char *filepath, documentReloadFuncs *reloadFuncs) = 0;

	// Rendering and context access.
	virtual void RenderHUDFrame() = 0;
	virtual void RenderMenuFrame() = 0;
	virtual Rml::Context *AccessHudContext() = 0;
	virtual Rml::Context *AccessMenuContext() = 0;

	virtual void SetScreenSize(int width, int height) = 0;
	virtual Rml::Context *CreateContext(const char *name, int width, int height) = 0;
	virtual Rml::Context *GetContext(const char *name) = 0;
	virtual void DestroyContext(const char *name) = 0;
	virtual void Update(Rml::Context *ctx) = 0;
	virtual void Render(Rml::Context *ctx) = 0;
	virtual void SetActiveContext(Rml::Context *ctx) = 0;

	// Explicit target for keyboard/mouse input. Pass nullptr to fall back to
	// the active rendering context. Used by HUD chat so menu rendering does
	// not steal typed text.
	virtual void SetInputContext(Rml::Context *ctx) = 0;

	// Opens/closes the RmlUI debugger on the active context.
	virtual void ToggleDebugger() = 0;

	// The pause menu registers here so the module can open/close it on ESC.
	virtual void RegisterPauseMenu(void (*showPauseMenuFunc)(void)) = 0;
};

#endif // __ROCKETUI_H__

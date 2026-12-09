#ifndef REGAMEUI_ROCKETMENU_H
#define REGAMEUI_ROCKETMENU_H

#include <tier1/interface.h>

struct cl_enginefunc_t;

namespace rocketmenu
{
// Loads the shared rocketui module, initialises it and loads the RML main
// menu. Safe to call more than once; the module is ref-counted.
bool Init(CreateInterfaceFn *factories, int factoryCount, cl_enginefunc_t *engineFuncs, const char *gameDir);

// Releases this module's reference to rocketui.
void Shutdown();

bool IsReady();

// Shows/hides the RML main menu and routes input to it.
void Activate();
void Deactivate();
bool IsActive();

// Updates the RML contexts. Safe to call every frame.
void RunFrame(float time, int screenWidth, int screenHeight);

// Opens the existing VGUI options dialog from an RML callback.
void OpenOptionsDialog();
} // namespace rocketmenu

#endif // REGAMEUI_ROCKETMENU_H

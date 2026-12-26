#include "rocket_engfuncs.h"

#include <mathlib/mathlib.h>
#include "wrect.h"
#include "cdll_int.h"

#include <string.h>

// Module-local copy. rocketui.so is built with hidden visibility, so this does
// not collide with the client's gEngfuncs on ELF platforms.
cl_enginefunc_t gEngfuncs;
static bool s_bHasEngineFuncs = false;

void RocketUI_SetEngineFuncs(const cl_enginefunc_t *pEngFuncs)
{
	if (!pEngFuncs)
		return;

	memcpy(&gEngfuncs, pEngFuncs, sizeof(gEngfuncs));
	s_bHasEngineFuncs = true;
}

bool RocketUI_HasEngineFuncs()
{
	return s_bHasEngineFuncs;
}

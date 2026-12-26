#ifndef ROCKET_ENGFUNCS_H
#define ROCKET_ENGFUNCS_H

struct cl_enginefunc_t;

// Module-local engine function table (defined in rocket_engfuncs.cpp).
extern cl_enginefunc_t gEngfuncs;

// Copies the engine function table into the module. The module must not see
// client-side hooks, so callers should pass the original cl_enginefunc_t.
void RocketUI_SetEngineFuncs(const cl_enginefunc_t *pEngFuncs);

// Returns true once RocketUI_SetEngineFuncs has been called with a non-null table.
bool RocketUI_HasEngineFuncs();

#endif // ROCKET_ENGFUNCS_H

#ifndef ENGFUNCS_H
#define ENGFUNCS_H

struct cl_enginefunc_t;

void EngFuncs_Init(cl_enginefunc_t *pEngFuncs);
void EngFuncs_UpdateHooks();

// Original engine table, before client-side hooks. Used when passing the table
// to a module that must not see client policy.
const cl_enginefunc_t *EngFuncs_GetOriginal();

#endif

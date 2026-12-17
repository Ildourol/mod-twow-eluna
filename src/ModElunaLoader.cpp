/*
 * Copyright (C) 2010 - 2025 Eluna Lua Engine <https://elunaluaengine.github.io/>
 * Copyright (C) 2026 TortoiseWoW
 *
 * This program is free software licensed under GPL version 3.
 */

#include "Config/Config.h"

void RegisterModElunaWorldScript();
void RegisterModElunaRuntimeScripts();
void ClampModElunaThreads();

void Addmod_twow_elunaScripts()
{
    RegisterModElunaWorldScript();

    if (sConfig.GetBoolDefault("Eluna.Enabled", false))
    {
        ClampModElunaThreads();
        RegisterModElunaRuntimeScripts();
    }
}

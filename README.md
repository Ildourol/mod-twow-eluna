# mod-twow-eluna

Eluna Lua Engine module for TortoiseWoW (VMaNGOS `tortoise-1181`), implemented without modifying `core/src/`.

## Features
- **Zero-overhead when disabled**: `Eluna.Enabled = 0` (and an absent key) is treated as disabled; only the startup config/module hook is registered and no `lua_State` or runtime `ScriptObject` hooks are allocated.
- **External state management**: `ModElunaStateMgr` manages the global `Eluna*` state, per-map `Eluna*` states (keyed by `Map const*`), and per-`WorldObject` timed event processors without altering `Map`, `World`, or `WorldObject`.
- **PlayerBot & headless session awareness**: Integrates `OnBotLogin`/`OnBotLogout` and guards packet hooks against `WorldSession::IsHeadless()`.
- **Turtle WoW `ElunaSpellInfo` compatibility**: Exposes `GetSpellInfo` and `ElunaSpellInfo` getters from `CustomMethods.h`.
- **C++14 & MSVC compatible**: core sets `CMAKE_CXX_STANDARD 14`; the VMaNGOS-only Eluna sources target C++14, and the isolated MSVC static target adds `/bigobj /MP`.

## Configuration
Copy `conf/mod-twow-eluna.conf.dist` to your server's `modules/mod-twow-eluna.conf` and set:
```ini
Eluna.Enabled = 1
```
Place Lua scripts in `lua_scripts/` (extensions are copied to `lua_scripts/extensions/` on build/install).

`Eluna.Enabled` is a startup switch: a missing key is treated as disabled, and
changing it requires a server restart (config reload does not enable or disable
live Lua states).

### Threading side effects when enabled
Enabling Eluna also changes world threading settings in memory. `ClampModElunaThreads()` only lowers values, never writes them back to `worldserver.conf`, and logs once when it changes something:
- `Continents.MotionUpdate.Threads` -> `0` (max)
- `MapUpdate.ObjectsUpdate.MaxThreads` -> `1` (max)
- `MapUpdate.VisibilityUpdate.MaxThreads` -> `1` (max)
- `MapUpdate.Continents.MTCells.Threads` -> `0` (max)

This runs at startup when `Eluna.Enabled = 1` and again on config reload while Eluna stays enabled. Runtime registration also calls `sWorld.SetChatWorldThreadRequired(true)`, forcing `CMSG_MESSAGECHAT` packets onto the world thread instead of the async chat threads. Restart the server with Eluna disabled to restore the original world config values.

### Script reloading on VMaNGOS
- **`Eluna.ScriptReloader` is inert on VMaNGOS (no effect).** The key is parsed into `CONFIG_ELUNA_SCRIPT_RELOADER` but never read. The `efsw` file-watcher code is compiled only under `ELUNA_TRINITY` (not defined for this VMaNGOS build), and even there `ElunaLoader::InitializeFileWatcher()` has no call site. Scripts are **not** re-read automatically when files change.
- **`Eluna.ReloadCommand` / `Eluna.ReloadSecurityLevel` are active.** There is no core command-table entry; instead `ModElunaAllCommandScript::CanExecuteCommand` (registered only when Eluna is enabled at startup) forwards chat/console input to `Eluna::OnCommand` in `hooks/PlayerHooks.cpp`. For an in-game player, account security must be at least `Eluna.ReloadSecurityLevel` (default `3` = `SEC_GAMEMASTER`; `SEC_ADMINISTRATOR` is `6` in this core); console calls bypass that check. Commands with the prefix `reload eluna` are intercepted before core dispatch:
  - `reload eluna` (or `reload eluna -2`) reloads all states
  - `reload eluna <mapId>` reloads matching per-map states
  - `reload eluna -1` reloads the global state only
  - `reload eluna -3` rescans the script cache without reloading states

  The script folder is re-read asynchronously into the cache, and flagged states reload on their next world/map update once the cache is ready. With Eluna disabled at startup, or with `Eluna.ReloadCommand = 0`, `reload eluna` is not intercepted and does nothing for Eluna.
- The Lua global `ReloadEluna()` only flags the current Lua state to re-run the already cached scripts; it does not rescan `Eluna.ScriptPath` on disk.

## Build (opt-in, isolated)

`mod-twow-eluna` is disabled in normal module builds and builds nothing when
`MODULE_MOD_TWOW_ELUNA` is left at its default (`default`). It does not modify
the core or `TortoiseBots-extended`; keep all Eluna code in this repository.

To compile it, explicitly opt in with static linkage (recommended):

```sh
cmake -S <core> -B <build> -DMODULES=static -DMODULE_MOD_TWOW_ELUNA=static
```

`-DMODULE_MOD_TWOW_ELUNA=dynamic` is also accepted by `mod-twow-eluna.cmake` and builds through the core module target instead of the isolated static target (Linux/POSIX only; core rejects `MODULES=dynamic` on Windows).

### Build modes
- **`static`**: compiles into its own static target (`mod_twow_eluna`) with private include directories (including `${CMAKE_BINARY_DIR}/generated`), compile definitions (`ENABLE_ELUNA`, `ELUNA_EXPANSION=0`, `ELUNA_VMANGOS`, `ELUNA_USE_CUSTOM_METHODS`), and `lualib` linkage; it is linked into `modules` but not added to the shared `modules` target's sources or public include directories.
- **`dynamic`**: uses the core-created module target (`GetModuleProjectName("mod-twow-eluna")`), links `lualib` publicly, adds the module include directories publicly, and applies the same compile definitions privately.

The module loader still registers `Addmod_twow_elunaScripts()` so runtime behavior
stays disabled unless `Eluna.Enabled = 1` in the module config.

### Lua runtime
- `dep/lualib` is CMake glue (plus `lua.hpp`); the Lua sources are not stored in this repository. CMake `FetchContent` downloads the selected version at configure time, so offline builds need that source already provided/cached.
- `LUA_VERSION` defaults to `lua52` (Lua 5.2.4). Accepted values: `luajit`, `lua51`, `lua52`, `lua53`, `lua54` (override with e.g. `-DLUA_VERSION=lua51`).
- `LUA_STATIC` defaults to `ON` on Windows and `OFF` elsewhere.
- For non-LuaJIT builds, `LUA_COMPAT_MODULE` is added to `lualib` (falling back to `lualib_static`) and to the Eluna target.

## License & Credits
- Upstream Eluna Lua Engine (`https://elunaluaengine.github.io/`) sources under `src/` are licensed under the **GNU General Public License v3 (`GPL-3.0`)** per their existing file headers (Copyright (C) 2010–2024 Eluna Lua Engine). The full GPLv3 text is provided in [LICENSE](LICENSE) (the upstream source headers reference `DOCS/LICENSE.md`, which is not included in this repository).
- Bundled extension `StackTracePlus` (`src/Eluna/extensions/StackTracePlus/`) is licensed under the **MIT License** (Copyright (c) 2010 Ignacio Burgueño); see [src/Eluna/extensions/StackTracePlus/LICENSE](src/Eluna/extensions/StackTracePlus/LICENSE).
- All existing upstream GPLv3 source headers and third-party notices are preserved unchanged.

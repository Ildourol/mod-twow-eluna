# mod-twow-eluna

Eluna Lua Engine module for TortoiseWoW (VMaNGOS `tortoise-1181`), implemented without modifying `core/src/`.

## Features
- **Zero-overhead when disabled**: `Eluna.Enabled = 0` by default; only a `WorldScript` config/startup check is registered and no `lua_State` or runtime `ScriptObject` hooks are allocated.
- **External state management**: `ModElunaStateMgr` manages the global `Eluna*` state, per-map `Eluna*` states (keyed by `Map const*`), and per-`WorldObject` timed event processors without altering `Map`, `World`, or `WorldObject`.
- **PlayerBot & headless session awareness**: Integrates `OnBotLogin`/`OnBotLogout` and guards packet hooks against `WorldSession::IsHeadless()`.
- **Turtle WoW `ElunaSpellInfo` compatibility**: Exposes `GetSpellInfo` and `ElunaSpellInfo` getters from `CustomMethods.h`.
- **C++14 & MSVC compatible**: Vendored `dep/lualib` and VMaNGOS-only Eluna engine sources adapted for C++14 (`CMAKE_CXX_STANDARD 14`).

## Configuration
Copy `conf/mod-twow-eluna.conf.dist` to your server's `modules/mod-twow-eluna.conf` and set:
```ini
Eluna.Enabled = 1
```
Place Lua scripts in `lua_scripts/` (extensions are copied to `lua_scripts/extensions/` on build/install).

## Build (opt-in, isolated)

`mod-twow-eluna` is disabled in normal module builds and builds nothing when
`MODULE_MOD_TWOW_ELUNA` is left at its default (`default`). It does not modify
the core or `TortoiseBots-extended`; keep all Eluna code in this repository.

To compile it, explicitly opt in:

```sh
cmake -S <core> -B <build> -DMODULES=static -DMODULE_MOD_TWOW_ELUNA=static
```

When enabled, the module compiles into its own static target (`mod_twow_eluna`)
with its own `lualib` linkage and include directories; it is not added to the
shared `modules` target's sources or public include directories. The module
loader still registers `Addmod_twow_elunaScripts()` so runtime behavior stays
disabled unless `Eluna.Enabled = 1` in the module config.

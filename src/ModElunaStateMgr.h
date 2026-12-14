/*
 * Copyright (C) 2010 - 2025 Eluna Lua Engine <https://elunaluaengine.github.io/>
 * Copyright (C) 2026 TortoiseWoW
 *
 * This program is free software licensed under GPL version 3.
 */

#ifndef _MOD_ELUNA_STATE_MGR_H
#define _MOD_ELUNA_STATE_MGR_H

#include "Common.h"
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>

class Eluna;
class ElunaEventProcessor;
class Map;
class WorldObject;

class ModElunaStateMgr
{
public:
    static ModElunaStateMgr* instance();

    void CreateGlobalEluna();
    void DestroyGlobalEluna();
    Eluna* GetGlobalEluna() const;

    Eluna* CreateMapEluna(Map* map);
    void DestroyMapEluna(Map const* map);
    Eluna* GetEluna(Map const* map) const;
    Eluna* GetEluna(WorldObject const* obj) const;

    ElunaEventProcessor* GetOrCreateObjectEvents(Eluna* E, WorldObject* obj);
    ElunaEventProcessor* GetObjectEvents(Eluna* E, WorldObject const* obj);
    void DestroyObjectEvents(WorldObject const* obj);

    void ForEachEluna(std::function<void(Eluna*)> const& fn);
    void Shutdown();

private:
    ModElunaStateMgr() = default;
    ~ModElunaStateMgr();

    ModElunaStateMgr(ModElunaStateMgr const&) = delete;
    ModElunaStateMgr& operator=(ModElunaStateMgr const&) = delete;

    mutable std::mutex m_mutex;
    std::unique_ptr<Eluna> m_globalEluna;
    std::unordered_map<Map const*, std::unique_ptr<Eluna>> m_mapElunas;
    std::unordered_map<WorldObject const*, std::unordered_map<int32, uint64>> m_objectEventIds;
};

#define sModElunaStateMgr ModElunaStateMgr::instance()

#endif // _MOD_ELUNA_STATE_MGR_H

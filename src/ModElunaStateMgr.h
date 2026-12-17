/*
 * Copyright (C) 2010 - 2025 Eluna Lua Engine <https://elunaluaengine.github.io/>
 * Copyright (C) 2026 TortoiseWoW
 *
 * This program is free software licensed under GPL version 3.
 */

#ifndef _MOD_ELUNA_STATE_MGR_H
#define _MOD_ELUNA_STATE_MGR_H

#include "Common.h"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

class Eluna;
class ElunaEventProcessor;
class Map;
class WorldObject;

class ModElunaStateMgr
{
public:
    static ModElunaStateMgr* instance();

    // The world thread is the only thread allowed to enter the world state.
    // Map states are entered by the thread updating their map (or by the
    // world thread while the map is idle).
    void SetWorldThread();
    bool IsWorldThread() const;

    void CreateGlobalEluna();
    void DestroyGlobalEluna();
    Eluna* GetGlobalEluna() const;

    Eluna* CreateMapEluna(Map* map);
    void DestroyMapEluna(Map const* map);
    Eluna* GetEluna(Map const* map) const;
    Eluna* GetEluna(WorldObject const* obj) const;
    Eluna* GetMapElunaForLifecycle(Map const* map) const;
    void SetMapUpdateThread(Map* map);

    ElunaEventProcessor* GetOrCreateObjectEvents(Eluna* E, WorldObject* obj);
    ElunaEventProcessor* GetObjectEvents(Eluna* E, WorldObject const* obj);
    void DestroyObjectEvents(WorldObject const* obj);
    void ReleaseObjectEventsForMap(WorldObject const* obj, Map const* map);

    void ForEachEluna(std::function<void(Eluna*)> const& fn);
    void ProcessPendingGlobalEventReleases();
    void Shutdown();

private:
    struct MapElunaState
    {
        std::unique_ptr<Eluna> eluna;
        std::atomic<std::thread::id> updateThread;
        std::atomic<bool> hasUpdated;
        std::atomic<bool> offThreadLogged;

        MapElunaState();
    };

    ModElunaStateMgr();
    ~ModElunaStateMgr();

    ModElunaStateMgr(ModElunaStateMgr const&) = delete;
    ModElunaStateMgr& operator=(ModElunaStateMgr const&) = delete;

    mutable std::mutex m_mutex;
    mutable std::atomic<std::thread::id> m_worldThread;
    mutable std::atomic<bool> m_globalOffThreadLogged;
    std::unique_ptr<Eluna> m_globalEluna;
    std::unordered_map<Map const*, std::unique_ptr<MapElunaState>> m_mapElunas;
    std::unordered_map<WorldObject const*, std::unordered_map<int32, uint64>> m_objectEventIds;
    std::vector<uint64> m_pendingGlobalEventReleases;
};

#define sModElunaStateMgr ModElunaStateMgr::instance()

#endif // _MOD_ELUNA_STATE_MGR_H

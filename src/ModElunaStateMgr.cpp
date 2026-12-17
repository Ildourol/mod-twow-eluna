/*
 * Copyright (C) 2010 - 2025 Eluna Lua Engine <https://elunaluaengine.github.io/>
 * Copyright (C) 2026 TortoiseWoW
 *
 * This program is free software licensed under GPL version 3.
 */

#include "ModElunaStateMgr.h"
#include "ElunaConfig.h"
#include "ElunaEventMgr.h"
#include "LuaEngine.h"
#include "Log.h"
#include "Map.h"
#include "Object.h"

#include <vector>

ModElunaStateMgr::MapElunaState::MapElunaState()
    : updateThread(std::thread::id()),
      hasUpdated(false),
      offThreadLogged(false)
{
}

ModElunaStateMgr::ModElunaStateMgr()
    : m_worldThread(std::thread::id()),
      m_globalOffThreadLogged(false)
{
}

ModElunaStateMgr* ModElunaStateMgr::instance()
{
    static ModElunaStateMgr inst;
    return &inst;
}

ModElunaStateMgr::~ModElunaStateMgr()
{
    Shutdown();
}

void ModElunaStateMgr::SetWorldThread()
{
    m_worldThread.store(std::this_thread::get_id(), std::memory_order_relaxed);
}

bool ModElunaStateMgr::IsWorldThread() const
{
    return std::this_thread::get_id() == m_worldThread.load(std::memory_order_relaxed);
}

void ModElunaStateMgr::CreateGlobalEluna()
{
    if (!sElunaConfig->IsElunaEnabled())
        return;

    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_globalEluna)
        m_globalEluna = std::make_unique<Eluna>(nullptr);
}

void ModElunaStateMgr::DestroyGlobalEluna()
{
    std::unique_ptr<Eluna> old;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        old = std::move(m_globalEluna);
    }
}

Eluna* ModElunaStateMgr::GetGlobalEluna() const
{
    Eluna* eluna = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        eluna = m_globalEluna.get();
    }

    if (!eluna)
        return nullptr;

    if (IsWorldThread())
        return eluna;

    if (!m_globalOffThreadLogged.exchange(true, std::memory_order_relaxed))
        sLog.Out(LOG_BASIC, LOG_LVL_ERROR, "Eluna: a hook asked for the world Lua state on a thread that does not own it; it was skipped (logged once).");
    return nullptr;
}

Eluna* ModElunaStateMgr::CreateMapEluna(Map* map)
{
    if (!map || !sElunaConfig->IsElunaEnabled())
        return nullptr;

    if (!sElunaConfig->ShouldMapLoadEluna(map->GetId()))
        return nullptr;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_mapElunas.find(map);
    if (it != m_mapElunas.end() && it->second && it->second->eluna)
        return it->second->eluna.get();

    auto state = std::make_unique<MapElunaState>();
    state->eluna = std::make_unique<Eluna>(map);
    Eluna* raw = state->eluna.get();
    m_mapElunas[map] = std::move(state);
    return raw;
}

void ModElunaStateMgr::DestroyMapEluna(Map const* map)
{
    if (!map)
        return;

    std::unique_ptr<MapElunaState> old;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_mapElunas.find(map);
        if (it == m_mapElunas.end())
            return;
        old = std::move(it->second);
        m_mapElunas.erase(it);
    }
}

Eluna* ModElunaStateMgr::GetMapElunaForLifecycle(Map const* map) const
{
    if (!map)
        return nullptr;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_mapElunas.find(map);
    if (it == m_mapElunas.end() || !it->second || !it->second->eluna)
        return nullptr;
    return it->second->eluna.get();
}

void ModElunaStateMgr::SetMapUpdateThread(Map* map)
{
    if (!map)
        return;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_mapElunas.find(map);
    if (it == m_mapElunas.end() || !it->second)
        return;
    it->second->updateThread.store(std::this_thread::get_id(), std::memory_order_relaxed);
    it->second->hasUpdated.store(true, std::memory_order_release);
}

Eluna* ModElunaStateMgr::GetEluna(Map const* map) const
{
    if (!map)
        return nullptr;

    MapElunaState* state = nullptr;
    Eluna* eluna = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_mapElunas.find(map);
        if (it == m_mapElunas.end() || !it->second || !it->second->eluna)
            return nullptr;
        state = it->second.get();
        eluna = it->second->eluna.get();
    }

    std::thread::id const self = std::this_thread::get_id();
    if (state->updateThread.load(std::memory_order_relaxed) == self)
        return eluna;

    if (self == m_worldThread.load(std::memory_order_relaxed))
    {
        bool const idle = !state->hasUpdated.load(std::memory_order_acquire) || map->IsUpdateFinished();
        if (idle)
            return eluna;
    }

    if (!state->offThreadLogged.exchange(true, std::memory_order_relaxed))
        sLog.Out(LOG_BASIC, LOG_LVL_ERROR, "Eluna: a hook asked for the Lua state of map %u (instance %u) on a thread that does not update it; it was skipped (logged once per map).",
            map->GetId(), map->GetInstanceId());
    return nullptr;
}

Eluna* ModElunaStateMgr::GetEluna(WorldObject const* obj) const
{
    if (!obj)
        return nullptr;

    return GetEluna(obj->FindMap());
}

ElunaEventProcessor* ModElunaStateMgr::GetOrCreateObjectEvents(Eluna* E, WorldObject* obj)
{
    if (!E || !E->eventMgr || !obj)
        return nullptr;

    int32 const boundMapId = E->GetBoundMapId();
    std::lock_guard<std::mutex> lock(m_mutex);
    auto& byMap = m_objectEventIds[obj];
    auto it = byMap.find(boundMapId);
    if (it != byMap.end())
    {
        if (ElunaEventProcessor* existing = E->eventMgr->GetObjectProcessor(it->second))
            return existing;
    }

    uint64 const processorId = E->eventMgr->CreateObjectProcessor(obj);
    byMap[boundMapId] = processorId;
    return E->eventMgr->GetObjectProcessor(processorId);
}

ElunaEventProcessor* ModElunaStateMgr::GetObjectEvents(Eluna* E, WorldObject const* obj)
{
    if (!E || !E->eventMgr || !obj)
        return nullptr;

    int32 const boundMapId = E->GetBoundMapId();
    std::lock_guard<std::mutex> lock(m_mutex);
    auto objIt = m_objectEventIds.find(obj);
    if (objIt == m_objectEventIds.end())
        return nullptr;

    auto mapIt = objIt->second.find(boundMapId);
    if (mapIt == objIt->second.end())
        return nullptr;

    return E->eventMgr->GetObjectProcessor(mapIt->second);
}

void ModElunaStateMgr::ReleaseObjectEventsForMap(WorldObject const* obj, Map const* map)
{
    if (!obj || !map)
        return;

    int32 const boundMapId = static_cast<int32>(map->GetId());
    uint64 processorId = 0;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto objIt = m_objectEventIds.find(obj);
        if (objIt == m_objectEventIds.end())
            return;
        auto mapIt = objIt->second.find(boundMapId);
        if (mapIt == objIt->second.end())
            return;
        processorId = mapIt->second;
        objIt->second.erase(mapIt);
        if (objIt->second.empty())
            m_objectEventIds.erase(objIt);
        found = true;
    }

    if (!found)
        return;

    if (Eluna* mapE = GetMapElunaForLifecycle(map))
    {
        if (mapE->eventMgr)
            mapE->eventMgr->FlagObjectProcessorForDeletion(processorId);
    }
}

void ModElunaStateMgr::DestroyObjectEvents(WorldObject const* obj)
{
    if (!obj)
        return;

    std::unordered_map<int32, uint64> entries;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_objectEventIds.find(obj);
        if (it == m_objectEventIds.end())
            return;
        entries = std::move(it->second);
        m_objectEventIds.erase(it);
    }

    for (auto const& kv : entries)
    {
        int32 const boundMapId = kv.first;
        uint64 const processorId = kv.second;

        if (boundMapId == -1)
        {
            if (IsWorldThread())
            {
                if (Eluna* globalE = GetGlobalEluna())
                {
                    if (globalE->eventMgr)
                        globalE->eventMgr->FlagObjectProcessorForDeletion(processorId);
                }
            }
            else
            {
                // An object destroyed on a map thread releases its world-state
                // processor on the world thread at the next world update.
                std::lock_guard<std::mutex> lock(m_mutex);
                m_pendingGlobalEventReleases.push_back(processorId);
            }
        }
        else if (Eluna* mapE = GetEluna(obj->FindMap()))
        {
            if (mapE->GetBoundMapId() == boundMapId && mapE->eventMgr)
                mapE->eventMgr->FlagObjectProcessorForDeletion(processorId);
        }
    }
}

void ModElunaStateMgr::ProcessPendingGlobalEventReleases()
{
    std::vector<uint64> pending;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        pending.swap(m_pendingGlobalEventReleases);
    }

    if (pending.empty())
        return;

    Eluna* globalE = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        globalE = m_globalEluna.get();
    }
    if (!globalE || !globalE->eventMgr)
        return;

    for (uint64 processorId : pending)
        globalE->eventMgr->FlagObjectProcessorForDeletion(processorId);
}

void ModElunaStateMgr::ForEachEluna(std::function<void(Eluna*)> const& fn)
{
    std::vector<Eluna*> states;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_globalEluna)
            states.push_back(m_globalEluna.get());
        states.reserve(states.size() + m_mapElunas.size());
        for (auto const& kv : m_mapElunas)
        {
            if (kv.second && kv.second->eluna)
                states.push_back(kv.second->eluna.get());
        }
    }

    for (Eluna* E : states)
        fn(E);
}

void ModElunaStateMgr::Shutdown()
{
    std::unique_ptr<Eluna> globalOld;
    std::unordered_map<Map const*, std::unique_ptr<MapElunaState>> mapsOld;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_objectEventIds.clear();
        m_pendingGlobalEventReleases.clear();
        globalOld = std::move(m_globalEluna);
        mapsOld.swap(m_mapElunas);
    }
    mapsOld.clear();
    globalOld.reset();
}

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
#include "Map.h"
#include "Object.h"

#include <vector>

ModElunaStateMgr* ModElunaStateMgr::instance()
{
    static ModElunaStateMgr inst;
    return &inst;
}

ModElunaStateMgr::~ModElunaStateMgr()
{
    Shutdown();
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
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_globalEluna.get();
}

Eluna* ModElunaStateMgr::CreateMapEluna(Map* map)
{
    if (!map || !sElunaConfig->IsElunaEnabled())
        return nullptr;

    if (!sElunaConfig->ShouldMapLoadEluna(map->GetId()))
        return nullptr;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_mapElunas.find(map);
    if (it != m_mapElunas.end())
        return it->second.get();

    auto eluna = std::make_unique<Eluna>(map);
    Eluna* raw = eluna.get();
    m_mapElunas.emplace(map, std::move(eluna));
    return raw;
}

void ModElunaStateMgr::DestroyMapEluna(Map const* map)
{
    if (!map)
        return;

    std::unique_ptr<Eluna> old;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_mapElunas.find(map);
        if (it == m_mapElunas.end())
            return;
        old = std::move(it->second);
        m_mapElunas.erase(it);
    }
}

Eluna* ModElunaStateMgr::GetEluna(Map const* map) const
{
    if (!map)
        return nullptr;

    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_mapElunas.find(map);
    return (it != m_mapElunas.end()) ? it->second.get() : nullptr;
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
            if (Eluna* globalE = GetGlobalEluna())
            {
                if (globalE->eventMgr)
                    globalE->eventMgr->FlagObjectProcessorForDeletion(processorId);
            }
        }
        else if (Eluna* mapE = GetEluna(obj->FindMap()))
        {
            if (mapE->GetBoundMapId() == boundMapId && mapE->eventMgr)
                mapE->eventMgr->FlagObjectProcessorForDeletion(processorId);
        }
    }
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
            if (kv.second)
                states.push_back(kv.second.get());
        }
    }

    for (Eluna* E : states)
        fn(E);
}

void ModElunaStateMgr::Shutdown()
{
    std::unique_ptr<Eluna> globalOld;
    std::unordered_map<Map const*, std::unique_ptr<Eluna>> mapsOld;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_objectEventIds.clear();
        globalOld = std::move(m_globalEluna);
        mapsOld.swap(m_mapElunas);
    }
    mapsOld.clear();
    globalOld.reset();
}

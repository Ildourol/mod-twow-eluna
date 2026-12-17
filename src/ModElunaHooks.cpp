/*
 * Copyright (C) 2010 - 2025 Eluna Lua Engine <https://elunaluaengine.github.io/>
 * Copyright (C) 2026 TortoiseWoW
 *
 * This program is free software licensed under GPL version 3.
 */

#include "ModElunaStateMgr.h"
#include "BindingMap.h"
#include "Spells/SpellEntry.h"
#include "BattleGround.h"
#include "Chat.h"
#include "Config/Config.h"
#include "Creature.h"
#include "ElunaConfig.h"
#include "ElunaCreatureAI.h"
#include "ElunaLoader.h"
#include "GameObject.h"
#include "Group.h"
#include "Guild.h"
#include "Item.h"
#include "Log.h"
#include "LuaEngine.h"
#include "Map.h"
#include "Player.h"
#include "ScriptObjects.h"
#include "Spell.h"
#include "World.h"
#include "Weather.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <string>

void ClampModElunaThreads();

namespace
{
    bool g_runtimeScriptsRegistered = false;

    template<typename Fn>
    void DispatchToMapAndGlobal(WorldObject const* obj, Fn&& fn)
    {
        if (Eluna* mapE = sModElunaStateMgr->GetEluna(obj))
            fn(mapE);
        if (sModElunaStateMgr->IsWorldThread())
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                fn(globalE);
    }

    template<typename Fn>
    void DispatchToMapAndGlobal(Map const* map, Fn&& fn)
    {
        if (Eluna* mapE = sModElunaStateMgr->GetEluna(map))
            fn(mapE);
        if (sModElunaStateMgr->IsWorldThread())
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                fn(globalE);
    }

    template<typename Fn>
    bool DispatchBoolToMapAndGlobal(WorldObject const* obj, bool defaultVal, Fn&& fn)
    {
        bool result = defaultVal;
        if (Eluna* mapE = sModElunaStateMgr->GetEluna(obj))
        {
            if (fn(mapE) != defaultVal)
                result = !defaultVal;
        }
        if (sModElunaStateMgr->IsWorldThread())
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
            {
                if (fn(globalE) != defaultVal)
                    result = !defaultVal;
            }
        return result;
    }

    bool HasCreatureBinding(Eluna* E, Creature* creature)
    {
        if (!E || !creature)
            return false;

        if (auto* binding = E->GetBinding<EntryKey<Hooks::CreatureEvents>>(Hooks::REGTYPE_CREATURE))
        {
            for (uint32 eventId = 1; eventId < Hooks::CREATURE_EVENT_COUNT; ++eventId)
            {
                if (binding->HasBindingsFor(EntryKey<Hooks::CreatureEvents>(static_cast<Hooks::CreatureEvents>(eventId), creature->GetEntry())))
                    return true;
            }
        }
        return false;
    }

    class ModElunaWorldScript final : public WorldScript
    {
    public:
        ModElunaWorldScript() : WorldScript("ModElunaWorldScript")
        {
            sModElunaStateMgr->SetWorldThread();
        }

        void OnAfterConfigLoad(bool reload) override
        {
            if (!reload)
                return;

            if (!g_runtimeScriptsRegistered)
            {
                if (sConfig.GetBoolDefault("Eluna.Enabled", false))
                    sLog.Out(LOG_SCRIPTS, LOG_LVL_BASIC, "[Eluna] Eluna.Enabled was changed to 1, but runtime hooks require a server restart.");
                return;
            }

            if (!sModElunaStateMgr->IsWorldThread())
                return;
            sElunaConfig->Initialize();
            if (sElunaConfig->IsElunaEnabled())
                ClampModElunaThreads();
            sModElunaStateMgr->ForEachEluna([reload](Eluna* E)
            {
                E->OnConfigLoad(reload);
            });
        }

        void OnStartup() override
        {
            sModElunaStateMgr->SetWorldThread();
            if (!g_runtimeScriptsRegistered || !sConfig.GetBoolDefault("Eluna.Enabled", false))
            {
                sLog.Out(LOG_SCRIPTS, LOG_LVL_BASIC, "[Eluna] Disabled (Eluna.Enabled = 0). No Lua states allocated.");
                return;
            }

            sElunaConfig->Initialize();
            sElunaLoader->LoadScripts();
            sModElunaStateMgr->CreateGlobalEluna();

            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnStartup();

            sLog.Out(LOG_SCRIPTS, LOG_LVL_BASIC, "[Eluna] Initialized global Lua state.");
        }

        void OnShutdown() override
        {
            sModElunaStateMgr->SetWorldThread();
            if (!g_runtimeScriptsRegistered)
                return;

            if (!sModElunaStateMgr->IsWorldThread())
                return;
            sModElunaStateMgr->ForEachEluna([](Eluna* E)
            {
                E->OnShutdown();
            });
            sModElunaStateMgr->Shutdown();
        }

        void OnOpenStateChange(bool open) override
        {
            if (!g_runtimeScriptsRegistered || !sModElunaStateMgr->IsWorldThread())
                return;

            sModElunaStateMgr->ForEachEluna([open](Eluna* E)
            {
                E->OnOpenStateChange(open);
            });
        }

        void OnShutdownInitiate(uint32 shutdownMask, uint32 exitCode) override
        {
            if (!g_runtimeScriptsRegistered || !sModElunaStateMgr->IsWorldThread())
                return;

            sModElunaStateMgr->ForEachEluna([shutdownMask, exitCode](Eluna* E)
            {
                E->OnShutdownInitiate(static_cast<ShutdownExitCode>(exitCode), static_cast<ShutdownMask>(shutdownMask));
            });
        }

        void OnShutdownCancel() override
        {
            if (!g_runtimeScriptsRegistered || !sModElunaStateMgr->IsWorldThread())
                return;

            sModElunaStateMgr->ForEachEluna([](Eluna* E)
            {
                E->OnShutdownCancel();
            });
        }

        void OnUpdate(uint32 diff) override
        {
            sModElunaStateMgr->SetWorldThread();
            if (!g_runtimeScriptsRegistered)
                return;

            sModElunaStateMgr->ProcessPendingGlobalEventReleases();
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
            {
                globalE->UpdateEluna(diff);
                globalE->OnWorldUpdate(diff);
            }
        }
    };

    class ModElunaAllMapScript final : public AllMapScript
    {
    public:
        ModElunaAllMapScript() : AllMapScript("ModElunaAllMapScript") {}

        InstanceData* GetInstanceData(Map* map) const override
        {
            if (!map)
                return nullptr;

            // Creates/loads the map's Lua state on demand; Eluna only returns
            // an ElunaInstanceAI when map/instance event bindings exist.
            Eluna* mapE = sModElunaStateMgr->CreateMapEluna(map);
            return mapE ? mapE->GetInstanceData(map) : nullptr;
        }

        void OnCreateMap(Map* map) override
        {
            if (Eluna* mapE = sModElunaStateMgr->CreateMapEluna(map))
                mapE->OnCreate(map);
            if (sModElunaStateMgr->IsWorldThread())
            {
                if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                    globalE->OnCreate(map);
            }
        }

        void OnDestroyMap(Map* map) override
        {
            if (Eluna* mapE = sModElunaStateMgr->GetMapElunaForLifecycle(map))
                mapE->OnDestroy(map);
            if (sModElunaStateMgr->IsWorldThread())
            {
                if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                    globalE->OnDestroy(map);
            }
            sModElunaStateMgr->DestroyMapEluna(map);
        }

        void OnPlayerEnterAll(Map* map, Player* player) override
        {
            DispatchToMapAndGlobal(map, [map, player](Eluna* E) { E->OnPlayerEnter(map, player); });
        }

        void OnPlayerLeaveAll(Map* map, Player* player) override
        {
            DispatchToMapAndGlobal(map, [map, player](Eluna* E) { E->OnPlayerLeave(map, player); });
            sModElunaStateMgr->ReleaseObjectEventsForMap(player, map);
        }

        void OnMapUpdate(Map* map, uint32 diff) override
        {
            sModElunaStateMgr->SetMapUpdateThread(map);
            if (Eluna* mapE = sModElunaStateMgr->GetEluna(map))
            {
                mapE->UpdateEluna(diff);
                mapE->OnMapUpdate(map, diff);
            }
        }

        void OnWeatherChange(Map const* map, Weather* weather, uint32 zone, uint32 state, float grade) override
        {
            if (!map || !weather)
                return;

            if (Eluna* mapE = sModElunaStateMgr->GetEluna(map))
                mapE->OnChange(weather, zone, static_cast<WeatherState>(state), grade);
        }
    };

    class ModElunaPlayerScript final : public PlayerScript
    {
    public:
        ModElunaPlayerScript() : PlayerScript("ModElunaPlayerScript") {}

        void OnPVPKill(Player* killer, Player* killed) override
        {
            DispatchToMapAndGlobal(killer, [killer, killed](Eluna* E) { E->OnPVPKill(killer, killed); });
        }

        void OnCreatureKill(Player* killer, Creature* killed) override
        {
            DispatchToMapAndGlobal(killer, [killer, killed](Eluna* E) { E->OnCreatureKill(killer, killed); });
        }

        void OnLevelChanged(Player* player, uint8 oldLevel) override
        {
            DispatchToMapAndGlobal(player, [player, oldLevel](Eluna* E) { E->OnLevelChanged(player, oldLevel); });
        }

        void OnTalentsReset(Player* player, bool noCost) override
        {
            DispatchToMapAndGlobal(player, [player, noCost](Eluna* E) { E->OnTalentsReset(player, noCost); });
        }

        void OnMoneyChanged(Player* player, int32& amount) override
        {
            DispatchToMapAndGlobal(player, [player, &amount](Eluna* E) { E->OnMoneyChanged(player, amount); });
        }

        void OnGiveXP(Player* player, uint32& amount, Unit* victim) override
        {
            DispatchToMapAndGlobal(player, [player, &amount, victim](Eluna* E) { E->OnGiveXP(player, amount, victim); });
        }

        void OnReputationChange(Player* player, uint32 factionId, int32& standing) override
        {
            DispatchToMapAndGlobal(player, [player, factionId, &standing](Eluna* E) { E->OnReputationChange(player, factionId, standing, false); });
        }

        void OnLearnSpell(Player* player, uint32 spellId) override
        {
            DispatchToMapAndGlobal(player, [player, spellId](Eluna* E) { E->OnLearnSpell(player, spellId); });
        }

        void OnDuelRequest(Player* target, Player* challenger) override
        {
            DispatchToMapAndGlobal(target, [target, challenger](Eluna* E) { E->OnDuelRequest(target, challenger); });
        }

        void OnDuelStart(Player* player1, Player* player2) override
        {
            DispatchToMapAndGlobal(player1, [player1, player2](Eluna* E) { E->OnDuelStart(player1, player2); });
        }

        void OnDuelEnd(Player* winner, Player* loser, uint32 type) override
        {
            DispatchToMapAndGlobal(winner, [winner, loser, type](Eluna* E) { E->OnDuelEnd(winner, loser, static_cast<DuelCompleteType>(type)); });
        }

        void OnEmote(Player* player, uint32 emote) override
        {
            DispatchToMapAndGlobal(player, [player, emote](Eluna* E) { E->OnEmote(player, emote); });
        }

        void OnTextEmote(Player* player, uint32 textEmote, uint32 emoteNum, ObjectGuid guid) override
        {
            DispatchToMapAndGlobal(player, [player, textEmote, emoteNum, guid](Eluna* E) { E->OnTextEmote(player, textEmote, emoteNum, guid); });
        }

        void OnSpellCast(Player* player, Spell* spell, bool skipCheck) override
        {
            DispatchToMapAndGlobal(player, [player, spell, skipCheck](Eluna* E) { E->OnSpellCast(player, spell, skipCheck); });
        }

        void OnFirstLogin(Player* player) override
        {
            if (player && player->GetSession() && player->GetSession()->IsHeadless())
                return;

            DispatchToMapAndGlobal(player, [player](Eluna* E) { E->OnFirstLogin(player); });
        }

        bool CanSendChatMessage(Player* player, uint32& type, uint32& lang, std::string& msg) override
        {
            if (!player)
                return true;

            bool allow = true;
            auto apply = [&](Eluna* E)
            {
                std::string stateMsg = msg;
                if (!E->OnChat(player, type, lang, stateMsg))
                    allow = false;
                msg = stateMsg;
            };

            if (Eluna* mapE = sModElunaStateMgr->GetEluna(player))
                apply(mapE);
            if (sModElunaStateMgr->IsWorldThread())
                if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                    apply(globalE);

            return allow;
        }

        void OnLogin(Player* player) override
        {
            if (player && player->GetSession() && player->GetSession()->IsHeadless())
                return;

            DispatchToMapAndGlobal(player, [player](Eluna* E) { E->OnLogin(player); });
        }

        void OnLogout(Player* player) override
        {
            if (player && player->GetSession() && player->GetSession()->IsHeadless())
                return;

            DispatchToMapAndGlobal(player, [player](Eluna* E) { E->OnLogout(player); });
        }

        void OnBotLogin(Player* bot) override
        {
            DispatchToMapAndGlobal(bot, [bot](Eluna* E) { E->OnLogin(bot); });
        }

        void OnBotLogout(Player* bot) override
        {
            DispatchToMapAndGlobal(bot, [bot](Eluna* E) { E->OnLogout(bot); });
        }

        void OnCreate(Player* player) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnCreate(player);
        }

        void OnDelete(ObjectGuid guid, uint32 /*accountId*/) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnDelete(guid.GetCounter());
        }

        void OnSave(Player* player) override
        {
            DispatchToMapAndGlobal(player, [player](Eluna* E) { E->OnSave(player); });
        }

        void OnUpdateZone(Player* player, uint32 newZone, uint32 newArea) override
        {
            DispatchToMapAndGlobal(player, [player, newZone, newArea](Eluna* E) { E->OnUpdateZone(player, newZone, newArea); });
        }

        void OnUpdateArea(Player* player, uint32 oldArea, uint32 newArea) override
        {
            DispatchToMapAndGlobal(player, [player, oldArea, newArea](Eluna* E) { E->OnUpdateArea(player, oldArea, newArea); });
        }

        void OnMapChanged(Player* player) override
        {
            DispatchToMapAndGlobal(player, [player](Eluna* E) { E->OnMapChanged(player); });
        }

        void OnLootItem(Player* player, Item* item, uint32 count, ObjectGuid lootGuid) override
        {
            DispatchToMapAndGlobal(player, [player, item, count, lootGuid](Eluna* E) { E->OnLootItem(player, item, count, lootGuid); });
        }

        bool OnAddonMessage(Player* from, std::string const& msg) override
        {
            std::string mutableMsg = msg;
            bool allowNormal = DispatchBoolToMapAndGlobal(from, true, [from, &mutableMsg](Eluna* E)
            {
                return E->OnAddonMessage(from, 0, mutableMsg, nullptr, nullptr, nullptr, nullptr);
            });
            return !allowNormal;
        }
    };

    class ModElunaAllCommandScript final : public AllCommandScript
    {
    public:
        ModElunaAllCommandScript() : AllCommandScript("ModElunaAllCommandScript") {}

        bool CanExecuteCommand(ChatHandler* handler, char const* command, char const* args) override
        {
            std::string fullCmd = command ? command : "";
            if (args && *args)
            {
                if (!fullCmd.empty())
                    fullCmd += ' ';
                fullCmd += args;
            }

            Player* player = (handler && handler->GetSession()) ? handler->GetSession()->GetPlayer() : nullptr;
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
            {
                if (!globalE->OnCommand(player, fullCmd.c_str()))
                    return false;
            }
            if (Eluna* mapE = sModElunaStateMgr->GetEluna(player))
            {
                if (!mapE->OnCommand(player, fullCmd.c_str()))
                    return false;
            }
            return true;
        }
    };

    class ModElunaAllCreatureScript final : public AllCreatureScript
    {
    public:
        ModElunaAllCreatureScript() : AllCreatureScript("ModElunaAllCreatureScript") {}

        void OnCreatureAddWorld(Creature* creature) override
        {
            DispatchToMapAndGlobal(creature, [creature](Eluna* E) { E->OnAddToWorld(creature); });
        }

        void OnCreatureRemoveWorld(Creature* creature) override
        {
            DispatchToMapAndGlobal(creature, [creature](Eluna* E) { E->OnRemoveFromWorld(creature); });
            if (Map* map = creature ? creature->FindMap() : nullptr)
                sModElunaStateMgr->ReleaseObjectEventsForMap(creature, map);
        }

        bool CanCreatureGossipHello(Player* player, Creature* creature) override
        {
            return DispatchBoolToMapAndGlobal(creature, false, [player, creature](Eluna* E)
            {
                return E->OnGossipHello(player, creature);
            });
        }

        CreatureAI* GetCreatureAI(Creature* creature) const override
        {
            if (HasCreatureBinding(sModElunaStateMgr->GetEluna(creature), creature) ||
                HasCreatureBinding(sModElunaStateMgr->GetGlobalEluna(), creature))
                return new ElunaCreatureAI(creature);

            return nullptr;
        }
    };

    class ModElunaAllGameObjectScript final : public AllGameObjectScript
    {
    public:
        ModElunaAllGameObjectScript() : AllGameObjectScript("ModElunaAllGameObjectScript") {}

        void OnGameObjectAddWorld(GameObject* go) override
        {
            DispatchToMapAndGlobal(go, [go](Eluna* E) { E->OnAddToWorld(go); });
        }

        void OnGameObjectSpawn(GameObject* go) override
        {
            DispatchToMapAndGlobal(go, [go](Eluna* E) { E->OnSpawn(go); });
        }

        void OnGameObjectRemoveWorld(GameObject* go) override
        {
            DispatchToMapAndGlobal(go, [go](Eluna* E) { E->OnRemoveFromWorld(go); });
            if (Map* map = go ? go->FindMap() : nullptr)
                sModElunaStateMgr->ReleaseObjectEventsForMap(go, map);
        }

        void OnGameObjectUpdate(GameObject* go, uint32 diff) override
        {
            DispatchToMapAndGlobal(go, [go, diff](Eluna* E) { E->UpdateAI(go, diff); });
        }

        bool CanGameObjectGossipHello(Player* player, GameObject* go) override
        {
            return DispatchBoolToMapAndGlobal(go, false, [player, go](Eluna* E)
            {
                return E->OnGossipHello(player, go);
            });
        }

        bool CanGameObjectGossipSelect(Player* player, GameObject* go, uint32 sender, uint32 action, char const* code) override
        {
            return DispatchBoolToMapAndGlobal(go, false, [player, go, sender, action, code](Eluna* E)
            {
                if (code && *code)
                    return E->OnGossipSelectCode(player, go, sender, action, code);
                return E->OnGossipSelect(player, go, sender, action);
            });
        }
    };

    class ModElunaAllItemScript final : public AllItemScript
    {
    public:
        ModElunaAllItemScript() : AllItemScript("ModElunaAllItemScript") {}

        bool CanItemUse(Player* player, Item* item, SpellCastTargets& targets) override
        {
            return DispatchBoolToMapAndGlobal(player, false, [player, item, &targets](Eluna* E)
            {
                return !E->OnUse(player, item, targets);
            });
        }

        bool CanItemQuestAccept(Player* player, Item* item, Quest const* quest) override
        {
            return DispatchBoolToMapAndGlobal(player, false, [player, item, quest](Eluna* E)
            {
                return E->OnQuestAccept(player, item, quest);
            });
        }

        void OnItemRemove(Player* player, Item* item) override
        {
            DispatchToMapAndGlobal(player, [player, item](Eluna* E) { E->OnRemove(player, item); });
        }
    };

    class ModElunaWorldObjectScript final : public WorldObjectScript
    {
    public:
        ModElunaWorldObjectScript() : WorldObjectScript("ModElunaWorldObjectScript") {}

        void OnWorldObjectDestroy(WorldObject* object) override
        {
            sModElunaStateMgr->DestroyObjectEvents(object);
        }
    };

    class ModElunaGroupScript final : public GroupScript
    {
    public:
        ModElunaGroupScript() : GroupScript("ModElunaGroupScript") {}

        void OnAddMember(Group* group, ObjectGuid guid) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnAddMember(group, guid);
        }

        void OnRemoveMember(Group* group, ObjectGuid guid, uint8 method) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnRemoveMember(group, guid, method);
        }

        void OnChangeLeader(Group* group, ObjectGuid newLeaderGuid, ObjectGuid oldLeaderGuid) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnChangeLeader(group, newLeaderGuid, oldLeaderGuid);
        }

        void OnDisband(Group* group) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnDisband(group);
        }
    };

    class ModElunaGuildScript final : public GuildScript
    {
    public:
        ModElunaGuildScript() : GuildScript("ModElunaGuildScript") {}

        void OnAddMember(Guild* guild, Player* player, uint8& rank) override
        {
            DispatchToMapAndGlobal(player, [guild, player, rank](Eluna* E) { E->OnAddMember(guild, player, rank); });
        }

        void OnRemoveMember(Guild* guild, Player* player, bool isDisbanding, bool /*isKicked*/) override
        {
            DispatchToMapAndGlobal(player, [guild, player, isDisbanding](Eluna* E) { E->OnRemoveMember(guild, player, isDisbanding); });
        }

        void OnCreate(Guild* guild, Player* leader, std::string const& name) override
        {
            DispatchToMapAndGlobal(leader, [guild, leader, &name](Eluna* E) { E->OnCreate(guild, leader, name); });
        }

        void OnDisband(Guild* guild) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnDisband(guild);
        }
    };

    class ModElunaGameEventScript final : public GameEventScript
    {
    public:
        ModElunaGameEventScript() : GameEventScript("ModElunaGameEventScript") {}

        bool IsDatabaseBound() const override { return false; }

        void OnStart(uint16 eventId) override
        {
            sModElunaStateMgr->ForEachEluna([eventId](Eluna* E) { E->OnGameEventStart(eventId); });
        }

        void OnStop(uint16 eventId) override
        {
            sModElunaStateMgr->ForEachEluna([eventId](Eluna* E) { E->OnGameEventStop(eventId); });
        }
    };

    class ModElunaAuctionHouseScript final : public AuctionHouseScript
    {
    public:
        ModElunaAuctionHouseScript() : AuctionHouseScript("ModElunaAuctionHouseScript") {}

        void OnAuctionAdd(AuctionHouseObject* ah, AuctionEntry* entry) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnAdd(ah, entry);
        }

        void OnAuctionRemove(AuctionHouseObject* ah, AuctionEntry* entry) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnRemove(ah, entry);
        }

        void OnAuctionSuccessful(AuctionHouseObject* ah, AuctionEntry* entry) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnSuccessful(ah, entry);
        }

        void OnAuctionExpire(AuctionHouseObject* ah, AuctionEntry* entry) override
        {
            if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                globalE->OnExpire(ah, entry);
        }
    };

    class ModElunaAllBattlegroundScript final : public AllBattlegroundScript
    {
    public:
        ModElunaAllBattlegroundScript() : AllBattlegroundScript("ModElunaAllBattlegroundScript") {}

        void OnBattlegroundStart(BattleGround* bg) override
        {
            if (!bg)
                return;

            Map* bgMap = bg->GetBgMap();
            if (Eluna* mapE = sModElunaStateMgr->GetEluna(bgMap))
                mapE->OnBGStart(bg, bg->GetTypeID(), bg->GetInstanceID());
            if (sModElunaStateMgr->IsWorldThread())
            {
                if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                    globalE->OnBGStart(bg, bg->GetTypeID(), bg->GetInstanceID());
            }
        }

        void OnBattlegroundEnd(BattleGround* bg, uint32 winner) override
        {
            if (!bg)
                return;

            Map* bgMap = bg->GetBgMap();
            if (Eluna* mapE = sModElunaStateMgr->GetEluna(bgMap))
                mapE->OnBGEnd(bg, bg->GetTypeID(), bg->GetInstanceID(), static_cast<Team>(winner));
            if (sModElunaStateMgr->IsWorldThread())
            {
                if (Eluna* globalE = sModElunaStateMgr->GetGlobalEluna())
                    globalE->OnBGEnd(bg, bg->GetTypeID(), bg->GetInstanceID(), static_cast<Team>(winner));
            }
        }
    };

    class ModElunaLootScript final : public LootScript
    {
    public:
        ModElunaLootScript() : LootScript("ModElunaLootScript") {}

        void OnLootMoney(Player* player, uint32 gold) override
        {
            DispatchToMapAndGlobal(player, [player, gold](Eluna* E) { E->OnLootMoney(player, gold); });
        }
    };
} // namespace

void ClampModElunaThreads()
{
    bool limited = false;
    auto limit = [&](eConfigUInt32Values index, uint32 value)
    {
        if (sWorld.getConfig(index) > value)
        {
            sWorld.setConfig(index, value);
            limited = true;
        }
    };

    limit(CONFIG_UINT32_CONTINENTS_MOTIONUPDATE_THREADS, 0);
    limit(CONFIG_UINT32_MAP_OBJECTSUPDATE_THREADS, 1);
    limit(CONFIG_UINT32_MAP_VISIBILITYUPDATE_THREADS, 1);
    limit(CONFIG_UINT32_MTCELLS_THREADS, 0);

    static bool logged = false;
    if (limited && !logged)
    {
        logged = true;
        sLog.Out(LOG_SCRIPTS, LOG_LVL_BASIC,
            "[Eluna] thread limits applied (Continents.MotionUpdate.Threads=0, "
            "MapUpdate.ObjectsUpdate.MaxThreads=1, MapUpdate.VisibilityUpdate.MaxThreads=1, "
            "MapUpdate.Continents.MTCells.Threads=0).");
    }
}

void RegisterModElunaWorldScript()
{
    new ModElunaWorldScript();
}

void RegisterModElunaRuntimeScripts()
{
    if (g_runtimeScriptsRegistered)
        return;

    g_runtimeScriptsRegistered = true;
    sWorld.SetChatWorldThreadRequired(true);

    new ModElunaAllMapScript();
    new ModElunaPlayerScript();
    new ModElunaAllCommandScript();
    new ModElunaAllCreatureScript();
    new ModElunaAllGameObjectScript();
    new ModElunaAllItemScript();
    new ModElunaWorldObjectScript();
    new ModElunaGroupScript();
    new ModElunaGuildScript();
    new ModElunaGameEventScript();
    new ModElunaAuctionHouseScript();
    new ModElunaAllBattlegroundScript();
    new ModElunaLootScript();
}

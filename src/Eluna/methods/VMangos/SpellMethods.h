/*
* Copyright (C) 2010 - 2024 Eluna Lua Engine <https://elunaluaengine.github.io/>
* This program is free software licensed under GPL version 3
* Please see the included DOCS/LICENSE.md for more information
*/

#ifndef SPELLMETHODS_H
#define SPELLMETHODS_H

#include "Objects/TradeData.h"

/***
 * An instance of a spell, created when the spell is cast by a [Unit].
 *
 * Inherits all methods from: none
 */
namespace LuaSpell
{
    /**
     * Returns `true` if the [Spell] is automatically repeating, `false` otherwise.
     *
     * @return bool isAutoRepeating
     */
    int IsAutoRepeat(Eluna* E, Spell* spell)
    {
        E->Push(spell->IsAutoRepeat());
        return 1;
    }

    /**
     * Returns the [Unit] that casted the [Spell].
     *
     * @return [Unit] caster
     */
    int GetCaster(Eluna* E, Spell* spell)
    {
        E->Push(spell->GetCaster());
        return 1;
    }

    /**
     * Returns the cast time of the [Spell].
     *
     * @return int32 castTime
     */
    int GetCastTime(Eluna* E, Spell* spell)
    {
        E->Push(spell->GetCastTime());
        return 1;
    }

    /**
     * Returns the entry ID of the [Spell].
     *
     * @return uint32 entryId
     */
    int GetEntry(Eluna* E, Spell* spell)
    {
        E->Push(spell->m_spellInfo->Id);
        return 1;
    }

    /**
     * Returns the power cost of the [Spell].
     *
     * @return uint32 powerCost
     */
    int GetPowerCost(Eluna* E, Spell* spell)
    {
        E->Push(spell->GetPowerCost());
        return 1;
    }

    /**
     * Returns the spell duration of the [Spell].
     *
     * @return int32 duration
     */
    int GetDuration(Eluna* E, Spell* spell)
    {
        E->Push(spell->m_spellInfo->GetDuration());
        return 1;
    }

    /**
     * Returns the target destination coordinates of the [Spell].
     *
     * @return float x : x coordinate of the [Spell]
     * @return float y : y coordinate of the [Spell]
     * @return float z : z coordinate of the [Spell]
     */
    int GetTargetDest(Eluna* E, Spell* spell)
    {
        if (!(spell->m_targets.m_targetMask & TARGET_FLAG_DEST_LOCATION))
            return 3;
        float x, y, z;
        spell->m_targets.getDestination(x, y, z);
        E->Push(x);
        E->Push(y);
        E->Push(z);
        return 3;
    }

    /**
     * Returns the target [Object] of the [Spell].
     *
     * The target can be any of the following [Object] types:
     * - [Player]
     * - [Creature]
     * - [GameObject]
     * - [Item]
     * - [Corpse]
     *
     * @return [Object] target
     */
    int GetTarget(Eluna* E, Spell* spell)
    {
        // The caster is a WorldObject: a game object can cast too.
        WorldObject* caster = spell->GetCaster();
        Map* map = caster ? caster->GetMap() : nullptr;

        // The target pointers kept in m_targets are refreshed only by
        // SpellCastTargets::Update in Spell::update while the spell is casting.
        // A projectile that went to SPELL_STATE_DELAYED stays in the caster's
        // spell list until it lands, and if its target is deleted meanwhile the
        // cached pointers are freed memory. The guids stay valid, so the
        // targets are looked up again, as SpellCastTargets::Update does.
        //
        // The item target is the caster player's item, found the way
        // SpellCastTargets::Update finds it: TARGET_FLAG_ITEM carries the item
        // guid. TARGET_FLAG_TRADE_ITEM is an item in the trade partner's offer,
        // which is how a trade enchant reaches Lua, and it comes in two forms:
        // a slot number (0..TRADE_SLOT_COUNT-1) before Spell::cast, and the
        // item's real guid after it, because Spell::cast calls
        // SpellCastTargets::updateTradeSlotItem before the cast hook while the
        // flag stays set.
        Item* item = nullptr;
        if (Player* player = caster ? caster->ToPlayer() : nullptr)
        {
            if (spell->m_targets.m_targetMask & TARGET_FLAG_ITEM)
                item = player->GetItemByGuid(spell->m_targets.getItemTargetGuid());
            else if (spell->m_targets.m_targetMask & TARGET_FLAG_TRADE_ITEM)
            {
                ObjectGuid itemGuid = spell->m_targets.getItemTargetGuid();
                TradeData* trade = player->GetTradeData();
                TradeData* trader = trade ? trade->GetTraderData() : nullptr;
                if (trader)
                {
                    if (itemGuid.GetRawValue() < TRADE_SLOT_COUNT)
                        item = trader->GetItem(TradeSlots(itemGuid.GetRawValue()));
                    else
                    {
                        TradeSlots slot = trader->GetTradeSlotForItem(itemGuid);
                        if (slot != TRADE_SLOT_INVALID)
                            item = trader->GetItem(slot);
                    }
                }
            }
        }

        if (GameObject* target = map ? map->GetGameObject(spell->m_targets.getGOTargetGuid()) : nullptr)
            E->Push(target);
        else if (item)
            E->Push(item);
        else if (Corpse* target = map ? map->GetCorpse(spell->m_targets.getCorpseTargetGuid()) : nullptr)
            E->Push(target);
        else
            E->Push(caster ? ObjectAccessor::GetUnit(*caster, spell->m_targets.getUnitTargetGuid()) : nullptr);
        return 1;
    }

    /**
     * Sets the [Spell] to automatically repeat.
     *
     * @param bool repeat : set variable to 'true' for spell to automatically repeat
     */
    int SetAutoRepeat(Eluna* E, Spell* spell)
    {
        bool repeat = E->CHECKVAL<bool>(2);
        spell->SetAutoRepeat(repeat);
        return 0;
    }

    /**
     * Casts the [Spell].
     *
     * @param bool skipCheck = false : skips initial checks to see if the [Spell] can be casted or not, this is optional
     */
    int Cast(Eluna* E, Spell* spell)
    {
        bool skipCheck = E->CHECKVAL<bool>(2, false);
        spell->cast(skipCheck);
        return 0;
    }

    /**
     * Cancels the [Spell].
     */
    int Cancel(Eluna* /*E*/, Spell* spell)
    {
        spell->cancel();
        return 0;
    }

    /**
     * Finishes the [Spell].
     */
    int Finish(Eluna* /*E*/, Spell* spell)
    {
        spell->finish();
        return 0;
    }
    
    ElunaRegister<Spell> SpellMethods[] =
    {
        // Getters
        { "GetCaster", &LuaSpell::GetCaster },
        { "GetCastTime", &LuaSpell::GetCastTime },
        { "GetEntry", &LuaSpell::GetEntry },
        { "GetDuration", &LuaSpell::GetDuration },
        { "GetPowerCost", &LuaSpell::GetPowerCost },
        { "GetTargetDest", &LuaSpell::GetTargetDest },
        { "GetTarget", &LuaSpell::GetTarget },

        // Setters
        { "SetAutoRepeat", &LuaSpell::SetAutoRepeat },

        // Boolean
        { "IsAutoRepeat", &LuaSpell::IsAutoRepeat },

        // Other
        { "Cancel", &LuaSpell::Cancel },
        { "Cast", &LuaSpell::Cast },
        { "Finish", &LuaSpell::Finish }
    };
};
#endif

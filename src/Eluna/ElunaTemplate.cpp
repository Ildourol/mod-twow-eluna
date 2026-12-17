/*
* Copyright (C) 2010 - 2024 Eluna Lua Engine <https://elunaluaengine.github.io/>
* This program is free software licensed under GPL version 3
* Please see the included DOCS/LICENSE.md for more information
*/

// Eluna
#include "LuaEngine.h"
#include "ElunaIncludes.h"
#include "Corpse.h"
#include "Creature.h"
#include "GameObject.h"
#include "Item.h"
#include "Map.h"
#include "Player.h"
#include "Spells/Spell.h"
#include "ElunaTemplate.h"
#include "ElunaUtility.h"

#if defined TRACKABLE_PTR_NAMESPACE
ElunaConstrainedObjectRef<Aura> GetWeakPtrFor(Aura const* obj)
{
#if defined ELUNA_TRINITY
    Map* map = obj->GetOwner()->GetMap();
#elif defined ELUNA_CMANGOS
    Map* map = obj->GetTarget()->GetMap();
#endif
    return { obj->GetWeakPtr(), map };
}
#if defined ELUNA_TRINITY
ElunaConstrainedObjectRef<AuraEffect> GetWeakPtrFor(AuraEffect const* obj)
{
    Map* map = obj->GetBase()->GetOwner()->GetMap();
    return { obj->GetWeakPtr(), map };
}
#endif
ElunaConstrainedObjectRef<ElunaProcInfo> GetWeakPtrFor(ElunaProcInfo const* obj)
{
    return { obj->GetWeakPtr(), obj->GetMap()};
}
ElunaConstrainedObjectRef<BattleGround> GetWeakPtrFor(BattleGround const* obj) { return { obj->GetWeakPtr(), obj->GetBgMap() }; }
ElunaConstrainedObjectRef<Group> GetWeakPtrFor(Group const* obj) { return { obj->GetWeakPtr(), nullptr }; }
ElunaConstrainedObjectRef<Guild> GetWeakPtrFor(Guild const* obj) { return { obj->GetWeakPtr(), nullptr }; }
ElunaConstrainedObjectRef<Map> GetWeakPtrFor(Map const* obj) { return { obj->GetWeakPtr(), obj }; }
ElunaConstrainedObjectRef<Object> GetWeakPtrForObjectImpl(Object const* obj)
{
    if (obj->isType(TYPEMASK_WORLDOBJECT))
        return { obj->GetWeakPtr(), static_cast<WorldObject const*>(obj)->GetMap() };

    if (obj->GetTypeId() == TYPEID_ITEM)
        if (Player const* player = static_cast<Item const*>(obj)->GetOwner())
            return { obj->GetWeakPtr(), player->GetMap() };

    // possibly dangerous item
    return { obj->GetWeakPtr(), nullptr };
}
ElunaConstrainedObjectRef<Quest> GetWeakPtrFor(Quest const* obj) { return { obj->GetWeakPtr(), nullptr }; }
ElunaConstrainedObjectRef<Spell> GetWeakPtrFor(Spell const* obj) { return { obj->GetWeakPtr(), obj->GetCaster()->GetMap() }; }
#if ELUNA_EXPANSION >= EXP_WOTLK
ElunaConstrainedObjectRef<Vehicle> GetWeakPtrFor(Vehicle const* obj)
{
#if defined ELUNA_TRINITY
    Map* map = obj->GetBase()->GetMap();
#elif defined ELUNA_CMANGOS
    Map* map = obj->GetOwner()->GetMap();
#endif
    return { obj->GetWeakPtr(), map };
}
#endif
#endif

#if defined ELUNA_VMANGOS && !defined TRACKABLE_PTR_NAMESPACE
Map const* ElunaGetObjectMap(WorldObject const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(Unit const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(Player const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(Creature const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(GameObject const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(Corpse const* obj) { return obj->FindMap(); }
Map const* ElunaGetObjectMap(Map const* obj) { return obj; }

Map const* ElunaGetObjectMap(Item const* obj)
{
    // An item is on its owner's map; one without an online owner is on none.
    Player const* owner = obj->GetOwner();
    return owner ? owner->FindMap() : nullptr;
}

Map const* ElunaGetObjectMap(Object const* obj)
{
    if (obj->IsType(TYPEMASK_WORLDOBJECT))
        return static_cast<WorldObject const*>(obj)->FindMap();
    if (obj->GetTypeId() == TYPEID_ITEM)
        return ElunaGetObjectMap(static_cast<Item const*>(obj));
    return nullptr;
}
#endif

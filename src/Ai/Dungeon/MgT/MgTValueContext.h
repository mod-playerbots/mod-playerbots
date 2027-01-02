/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MGTVALUECONTEXT_H
#define PLAYERBOTS_MGTVALUECONTEXT_H

#include "MgTShared.h"
#include "NamedObjectContext.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "Unit.h"
#include "Value.h"

class MgTEscapeSpotsValue : public CalculatedValue<MagistersTerrace::EscapeSpots>
{
public:
    MgTEscapeSpotsValue(PlayerbotAI* botAI, std::string const name)
        : CalculatedValue<MagistersTerrace::EscapeSpots>(botAI, name, 200)
    {
    }
};

class MgTDampeningEscapeValue : public MgTEscapeSpotsValue
{
public:
    MgTDampeningEscapeValue(PlayerbotAI* botAI) : MgTEscapeSpotsValue(botAI, "mgt dampening escape") {}

protected:
    MagistersTerrace::EscapeSpots Calculate() override
    {
        MagistersTerrace::EscapeSpots spots;
        MagistersTerrace::CollectDampeningEscapes(bot, spots);
        return spots;
    }
};

class MgTNovaEscapeValue : public MgTEscapeSpotsValue
{
public:
    MgTNovaEscapeValue(PlayerbotAI* botAI) : MgTEscapeSpotsValue(botAI, "mgt nova escape") {}

protected:
    MagistersTerrace::EscapeSpots Calculate() override
    {
        MagistersTerrace::EscapeSpots spots;
        MagistersTerrace::CollectNovaEscapes(bot, spots);
        return spots;
    }
};

class MgTFlameStrikeEscapeValue : public MgTEscapeSpotsValue
{
public:
    MgTFlameStrikeEscapeValue(PlayerbotAI* botAI) : MgTEscapeSpotsValue(botAI, "mgt flame strike escape") {}

protected:
    MagistersTerrace::EscapeSpots Calculate() override
    {
        MagistersTerrace::EscapeSpots spots;
        MagistersTerrace::CollectFlameStrikeEscapes(bot, spots);
        return spots;
    }
};

class MgTPhoenixEscapeValue : public MgTEscapeSpotsValue
{
public:
    MgTPhoenixEscapeValue(PlayerbotAI* botAI) : MgTEscapeSpotsValue(botAI, "mgt phoenix escape") {}

protected:
    MagistersTerrace::EscapeSpots Calculate() override
    {
        MagistersTerrace::EscapeSpots spots;
        MagistersTerrace::CollectPhoenixEscapes(bot, spots);
        return spots;
    }
};

class MgTPhoenixRingValue : public CalculatedValue<MagistersTerrace::PhoenixRing>
{
public:
    MgTPhoenixRingValue(PlayerbotAI* botAI)
        : CalculatedValue<MagistersTerrace::PhoenixRing>(botAI, "mgt phoenix ring", 200)
    {
    }

protected:
    MagistersTerrace::PhoenixRing Calculate() override { return MagistersTerrace::GetPhoenixRing(bot); }
};

class MgTCrystalTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTCrystalTargetValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt crystal target", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        Unit* crystal = MagistersTerrace::GetActiveFelCrystal(bot);
        return crystal ? crystal->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTMageGuardTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTMageGuardTargetValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt mage guard target", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        if (!PlayerbotAI::IsTank(bot))
            return ObjectGuid::Empty;

        Unit* guard = MagistersTerrace::GetGlaiveThrowingMageGuard(bot);
        return guard ? guard->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTEnragedWretchedValue : public ObjectGuidCalculatedValue
{
public:
    MgTEnragedWretchedValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt enraged wretched", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        if (!PlayerbotAI::IsTank(bot))
            return ObjectGuid::Empty;

        Unit* wretched = MagistersTerrace::GetEnragedWretched(bot);
        return wretched ? wretched->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTInterruptTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTInterruptTargetValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt interrupt target", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = MagistersTerrace::GetInterruptTarget(bot);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTSunbladeFocusTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTSunbladeFocusTargetValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt focus target", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = MagistersTerrace::GetFocusTarget(bot, _latched);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }

private:
    ObjectGuid _latched;
};

class MgTDelrissaInterruptOrderValue : public ObjectGuidListCalculatedValue
{
public:
    MgTDelrissaInterruptOrderValue(PlayerbotAI* botAI)
        : ObjectGuidListCalculatedValue(botAI, "mgt delrissa interrupt order", 200)
    {
    }

protected:
    GuidVector Calculate() override
    {
        std::vector<Unit*> preference;
        MagistersTerrace::CollectDelrissaInterruptPreference(bot, preference);

        GuidVector order;
        order.reserve(preference.size());
        for (Unit* caster : preference)
            order.push_back(caster->GetGUID());

        return order;
    }
};

class MgTDelrissaFocusTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTDelrissaFocusTargetValue(PlayerbotAI* botAI)
        : ObjectGuidCalculatedValue(botAI, "mgt delrissa focus target", 200)
    {
    }

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = MagistersTerrace::GetDelrissaFocusTarget(bot, _latched);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }

private:
    ObjectGuid _latched;
};

class MgTDelrissaTremorTotemValue : public BoolCalculatedValue
{
public:
    MgTDelrissaTremorTotemValue(PlayerbotAI* botAI) : BoolCalculatedValue(botAI, "mgt delrissa tremor totem", 500) {}

protected:
    bool Calculate() override { return MagistersTerrace::ShouldHoldTremorTotem(bot); }
};

class MgTDelrissaPetsValue : public ObjectGuidListCalculatedValue
{
public:
    MgTDelrissaPetsValue(PlayerbotAI* botAI) : ObjectGuidListCalculatedValue(botAI, "mgt delrissa pets", 500) {}

protected:
    GuidVector Calculate() override
    {
        GuidVector pets;
        MagistersTerrace::CollectDelrissaPets(bot, pets);
        return pets;
    }
};

class MgTKaelFocusTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTKaelFocusTargetValue(PlayerbotAI* botAI) : ObjectGuidCalculatedValue(botAI, "mgt kael focus target", 200) {}

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = MagistersTerrace::GetKaelFocusTarget(bot);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTGravityLapseValue : public BoolCalculatedValue
{
public:
    MgTGravityLapseValue(PlayerbotAI* botAI) : BoolCalculatedValue(botAI, "mgt gravity lapse", 200) {}

protected:
    bool Calculate() override { return MagistersTerrace::IsGravityLapseActive(bot); }
};

class MgTKaelUnattackableValue : public BoolCalculatedValue
{
public:
    MgTKaelUnattackableValue(PlayerbotAI* botAI) : BoolCalculatedValue(botAI, "mgt kael unattackable", 500) {}

protected:
    bool Calculate() override { return MagistersTerrace::IsKaelUnattackable(bot); }
};

class MgTKaelInterruptTargetValue : public ObjectGuidCalculatedValue
{
public:
    MgTKaelInterruptTargetValue(PlayerbotAI* botAI)
        : ObjectGuidCalculatedValue(botAI, "mgt kael interrupt target", 200)
    {
    }

protected:
    ObjectGuid Calculate() override
    {
        Unit* target = MagistersTerrace::GetKaelInterruptTarget(bot);
        return target ? target->GetGUID() : ObjectGuid::Empty;
    }
};

class MgTMeleePhoenixExclusionsValue : public ObjectGuidListCalculatedValue
{
public:
    MgTMeleePhoenixExclusionsValue(PlayerbotAI* botAI)
        : ObjectGuidListCalculatedValue(botAI, "mgt melee phoenix exclusions", 500)
    {
    }

protected:
    GuidVector Calculate() override
    {
        GuidVector phoenixes;
        MagistersTerrace::CollectMeleePhoenixExclusions(bot, phoenixes);
        return phoenixes;
    }
};

class MgTFocusExclusionsValue : public ObjectGuidListCalculatedValue
{
public:
    MgTFocusExclusionsValue(PlayerbotAI* botAI) : ObjectGuidListCalculatedValue(botAI, "mgt focus exclusions", 200) {}

protected:
    GuidVector Calculate() override
    {
        GuidVector exclusions;
        MagistersTerrace::CollectFocusExclusions(bot, exclusions);
        return exclusions;
    }
};

class TbcDungeonMgTValueContext : public NamedObjectContext<UntypedValue>
{
public:
    TbcDungeonMgTValueContext()
    {
        Register<MgTCrystalTargetValue>("mgt crystal target");
        Register<MgTDampeningEscapeValue>("mgt dampening escape");
        Register<MgTNovaEscapeValue>("mgt nova escape");
        Register<MgTMageGuardTargetValue>("mgt mage guard target");
        Register<MgTEnragedWretchedValue>("mgt enraged wretched");
        Register<MgTInterruptTargetValue>("mgt interrupt target");
        Register<MgTSunbladeFocusTargetValue>("mgt focus target");
        Register<MgTDelrissaInterruptOrderValue>("mgt delrissa interrupt order");
        Register<MgTDelrissaFocusTargetValue>("mgt delrissa focus target");
        Register<MgTDelrissaTremorTotemValue>("mgt delrissa tremor totem");
        Register<MgTDelrissaPetsValue>("mgt delrissa pets");
        Register<MgTFlameStrikeEscapeValue>("mgt flame strike escape");
        Register<MgTPhoenixEscapeValue>("mgt phoenix escape");
        Register<MgTPhoenixRingValue>("mgt phoenix ring");
        Register<MgTKaelFocusTargetValue>("mgt kael focus target");
        Register<MgTKaelInterruptTargetValue>("mgt kael interrupt target");
        Register<MgTKaelUnattackableValue>("mgt kael unattackable");
        Register<MgTGravityLapseValue>("mgt gravity lapse");
        Register<MgTMeleePhoenixExclusionsValue>("mgt melee phoenix exclusions");
        Register<MgTFocusExclusionsValue>("mgt focus exclusions");
    }
};

#endif

/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidEncounter.h"

#include <algorithm>
#include <atomic>
#include <typeinfo>

#include "AttackAction.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "Errors.h"
#include "FollowActions.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "InstanceScript.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "PetsAction.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidInstanceState.h"
#include "ReachTargetActions.h"
#include "Timer.h"
#include "WarlockActions.h"
#include "WarriorActions.h"

namespace Rules = RaidEncounterRules;
namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
    // One bot's trigger checks: opened by the first gate read, closed by the Reset sweep after the
    // checks. Reset isn't guaranteed (a strategy swap rebuilds the list), so the ms stamp also ends it.
    struct GatePass
    {
        PlayerbotAI* botAI = nullptr;
        uint32 atMs = 0;
        uint32 id = 0;
    };

    thread_local GatePass gatePass;  // a bot's whole tick runs on one map thread

    // A repeated id would give a new pass the cached reads of an old one. So the end of a pass must not
    // reset this, and all map threads share it, as a raid can move between them.
    std::atomic<uint32> gatePassCounter = 0;

    uint32 CurrentGatePass(PlayerbotAI* botAI)
    {
        uint32 const now = getMSTime();
        if (!gatePass.id || gatePass.botAI != botAI || gatePass.atMs != now)
        {
            gatePass.botAI = botAI;
            gatePass.atMs = now;

            // 0 means no pass, so skip it on wrap.
            gatePass.id = ++gatePassCounter;
            if (!gatePass.id)
                gatePass.id = ++gatePassCounter;
        }

        return gatePass.id;
    }

    void EndGatePass(PlayerbotAI* botAI)
    {
        if (gatePass.botAI == botAI)
            gatePass = GatePass();
    }

    // Only set while an inner trigger is being checked. See EncounterTriggerPassId.
    struct CheckScope
    {
        PlayerbotAI* botAI = nullptr;
        uint32 passId = 0;
    };

    thread_local CheckScope checkScope;

    struct CheckScopeGuard
    {
        CheckScope saved;

        CheckScopeGuard(PlayerbotAI* botAI, uint32 passId) : saved(checkScope) { checkScope = {botAI, passId}; }
        ~CheckScopeGuard() { checkScope = saved; }
    };

    InstanceScript* InstanceOf(PlayerbotAI* botAI)
    {
        Player* bot = botAI ? botAI->GetBot() : nullptr;
        return bot ? bot->GetInstanceScript() : nullptr;
    }

    Rules::BossStates ReadBossStates(PlayerbotAI* botAI)
    {
        Rules::BossStates states;
        InstanceScript* instance = InstanceOf(botAI);
        if (!instance)
            return states;

        states.inInstance = true;
        states.encounterCount = std::min<uint32>(instance->GetEncounterCount(), Rules::MAX_BOSS_STATES);
        for (uint32 id = 0; id < states.encounterCount; ++id)
        {
            EncounterState const state = instance->GetBossState(id);
            if (state == IN_PROGRESS)
                states.inProgress |= uint64(1) << id;
            else if (state == DONE)
                states.done |= uint64(1) << id;
        }

        return states;
    }

    // A boss state changes only on a pull, a wipe or a kill, so one read serves every gate of the pass.
    Rules::BossStates const& PassBossStates(PlayerbotAI* botAI)
    {
        thread_local uint32 readInPass = 0;
        thread_local Rules::BossStates states;

        uint32 const pass = CurrentGatePass(botAI);
        if (readInPass != pass)
        {
            states = ReadBossStates(botAI);
            readInPass = pass;
        }

        return states;
    }

    bool ItemOpen(PlayerbotAI* botAI, EncounterGate const& gate, uint32 encounterId, bool (*where)(PlayerbotAI*))
    {
        if (gate.open(botAI, encounterId))
            return true;

        return where && gate.betweenPulls && gate.betweenPulls(botAI, encounterId) && where(botAI);
    }

    bool BotHasRole(PlayerbotAI* botAI, Rules::RoleMask role)
    {
        Player* bot = botAI->GetBot();
        switch (role)
        {
            case Role::Tank:
                return PlayerbotAI::IsTank(bot);
            case Role::MainTank:
                return PlayerbotAI::IsMainTank(bot);
            case Role::Heal:
                return PlayerbotAI::IsHeal(bot);
            case Role::Ranged:
                return PlayerbotAI::IsRanged(bot);
            case Role::Melee:
                return PlayerbotAI::IsMelee(bot);
            case Role::NonTank:
                return !PlayerbotAI::IsTank(bot);
            case Role::Dps:
                return PlayerbotAI::IsDps(bot);
            default:
                return false;
        }
    }

    class CaresActionIndex
    {
    public:
        explicit CaresActionIndex(PlayerbotAI* owner) : _owner(owner) {}

        PlayerbotAI* Owner() const { return _owner; }

        std::size_t Of(Action* action)
        {
            if (!_hasLast || action != _lastAction)
            {
                _lastIndex = _index.try_emplace(action, _index.size()).first->second;
                _lastAction = action;
                _hasLast = true;
            }

            return _lastIndex;
        }

    private:
        PlayerbotAI* _owner;
        std::unordered_map<Action*, std::size_t> _index;
        Action* _lastAction = nullptr;
        std::size_t _lastIndex = 0;
        bool _hasLast = false;
    };

    // Which multipliers of one definition care about each action of one bot. Actions live as long as the AI of
    // the bot, and each strategy change rebuilds the multipliers. So an Action* in here is never stale.
    class CaresTable
    {
    public:
        CaresTable(std::vector<Rules::CaresSlot> slots, std::shared_ptr<CaresActionIndex> index)
            : _slots(std::move(slots)), _index(std::move(index))
        {
        }

        std::shared_ptr<CaresActionIndex> const& Index() const { return _index; }

        bool Cares(Action* action, std::size_t slot)
        {
            if (!_hasLast || action != _lastAction)
            {
                std::size_t const index = _index->Of(action);
                if (index >= _bits.size())
                    _bits.resize(index + 1);

                Bits& bits = _bits[index];
                if (!bits.known)
                {
                    Rules::FamilyMask const families = ClassifyAction(_index->Owner()->GetBot(), action);
                    bits.value = Rules::CaresBits(_slots, families, action->getName());
                    bits.known = true;
                }

                _lastAction = action;
                _lastBits = bits.value;
                _hasLast = true;
            }

            return (_lastBits >> slot) & 1;
        }

    private:
        struct Bits
        {
            uint64 value = 0;
            bool known = false;
        };

        std::vector<Rules::CaresSlot> _slots;
        std::shared_ptr<CaresActionIndex> _index;
        std::vector<Bits> _bits;
        Action* _lastAction = nullptr;
        uint64 _lastBits = 0;
        bool _hasLast = false;
    };

    // Bound to its definition's CaresTable by EncounterDefinition::AddMultipliers
    class EncounterMultiplier : public Multiplier
    {
    public:
        using Multiplier::Multiplier;

        virtual Rules::CaresSlot Slot() const = 0;

        void Bind(std::shared_ptr<CaresTable> table, std::size_t slot)
        {
            _table = std::move(table);
            _slot = slot;
        }

        std::shared_ptr<CaresActionIndex> const& ActionIndex() const { return _table->Index(); }

    protected:
        bool Cares(Action* action) { return _table->Cares(action, _slot); }

    private:
        std::shared_ptr<CaresTable> _table;
        std::size_t _slot = 0;
    };

    class EncounterRuleMultiplier : public EncounterMultiplier
    {
    public:
        EncounterRuleMultiplier(PlayerbotAI* botAI, char const* name, std::shared_ptr<Rules::Rule const> rule,
                                Rules::RoleMask roles, EncounterDefinition::Predicate predicate, EncounterGate gate,
                                uint32 encounterId, EncounterDefinition::Predicate where)
            : EncounterMultiplier(botAI, name),
              _rule(std::move(rule)),
              _roles(roles),
              _predicate(predicate),
              _gate(gate),
              _encounterId(encounterId),
              _where(where)
        {
        }

        Rules::CaresSlot Slot() const override { return {_rule.get(), 0}; }

        float GetValue(Action* action) override
        {
            if (!action)
                return 1.0f;

            bool const cares = Cares(action);

            auto const hasRole = [&](Rules::RoleMask role) { return BotHasRole(botAI, role); };
            return Rules::Evaluate(
                cares, [&] { return ItemOpen(botAI, _gate, _encounterId, _where); },
                [&] { return Rules::RoleMatches(_roles, hasRole); }, [&] { return _predicate(botAI); });
        }

    private:
        std::shared_ptr<Rules::Rule const> _rule;
        Rules::RoleMask _roles;
        EncounterDefinition::Predicate _predicate;
        EncounterGate _gate;
        uint32 _encounterId;
        EncounterDefinition::Predicate _where;
    };

    class EncounterGatedMultiplier : public EncounterMultiplier
    {
    public:
        EncounterGatedMultiplier(PlayerbotAI* botAI, Multiplier* inner, Rules::FamilyMask families, EncounterGate gate,
                                 uint32 encounterId, bool live, EncounterDefinition::Predicate where)
            : EncounterMultiplier(botAI, inner->getName()),
              _inner(inner),
              _families(families),
              _gate(gate),
              _encounterId(encounterId),
              _live(live),
              _where(where)
        {
        }

        ~EncounterGatedMultiplier() override { delete _inner; }

        Rules::CaresSlot Slot() const override { return {nullptr, _families}; }

        float GetValue(Action* action) override
        {
            if (!action || !Cares(action) ||
                !(_live ? _gate.live(botAI, _encounterId) : ItemOpen(botAI, _gate, _encounterId, _where)))
                return 1.0f;

            return _inner->GetValue(action);
        }

    private:
        Multiplier* _inner;
        Rules::FamilyMask _families;
        EncounterGate _gate;
        uint32 _encounterId;
        bool _live;
        EncounterDefinition::Predicate _where;
    };
}  // namespace

bool BossStateGateOpen(PlayerbotAI* botAI, uint32 encounterId)
{
    return Rules::FightLive(PassBossStates(botAI), encounterId);
}

bool BossStateGateBetweenPulls(PlayerbotAI* botAI, uint32 encounterId)
{
    return Rules::BetweenPulls(PassBossStates(botAI), encounterId);
}

bool BossStateGateLive(PlayerbotAI* botAI, uint32 encounterId)
{
    InstanceScript* instance = InstanceOf(botAI);
    if (!instance || encounterId >= instance->GetEncounterCount())
        return false;

    return instance->GetBossState(encounterId) == IN_PROGRESS;
}

uint32 EncounterTriggerPassId(PlayerbotAI* botAI)
{
    return botAI && checkScope.botAI == botAI ? checkScope.passId : 0;
}

// The name and the check interval come from the inner trigger. Engine::ProcessTriggers calls needCheck on this
// object, so with the default interval of 1 it would check each throttled trigger on every tick.
EncounterGatedTrigger::EncounterGatedTrigger(PlayerbotAI* botAI, Trigger* inner, EncounterGate gate,
                                             uint32 encounterId, bool (*where)(PlayerbotAI*))
    : Trigger(botAI, inner ? inner->getName() : "trigger", inner ? inner->GetCheckInterval() : 1),
      _inner(inner),
      _gate(gate),
      _encounterId(encounterId),
      _where(where)
{
}

EncounterGatedTrigger::~EncounterGatedTrigger() { delete _inner; }

Event EncounterGatedTrigger::Check()
{
    if (!_inner || !ItemOpen(botAI, _gate, _encounterId, _where))
        return Event();

    CheckScopeGuard const scope(botAI, CurrentGatePass(botAI));
    return _inner->Check();
}

bool EncounterGatedTrigger::IsActive()
{
    return _inner && ItemOpen(botAI, _gate, _encounterId, _where) && _inner->IsActive();
}

bool EncounterGatedTrigger::IsBuffTrigger() { return _inner && _inner->IsBuffTrigger(); }

bool EncounterGatedTrigger::IsDebuffTrigger() { return _inner && _inner->IsDebuffTrigger(); }

std::vector<NextAction> EncounterGatedTrigger::getHandlers()
{
    return _inner ? _inner->getHandlers() : std::vector<NextAction>();
}

void EncounterGatedTrigger::Reset()
{
    EndGatePass(botAI);

    if (_inner)
        _inner->Reset();
}

Unit* EncounterGatedTrigger::GetTarget() { return _inner ? _inner->GetTarget() : Trigger::GetTarget(); }

Value<Unit*>* EncounterGatedTrigger::GetTargetValue()
{
    return _inner ? _inner->GetTargetValue() : Trigger::GetTargetValue();
}

std::string const EncounterGatedTrigger::GetTargetName()
{
    return _inner ? _inner->GetTargetName() : Trigger::GetTargetName();
}

void EncounterGatedTrigger::ExternalEvent(std::string const param, Player* owner)
{
    if (_inner)
        _inner->ExternalEvent(param, owner);
}

void EncounterGatedTrigger::ExternalEvent(WorldPacket& packet, Player* owner)
{
    if (_inner)
        _inner->ExternalEvent(packet, owner);
}

Rules::FamilyMask ClassifyAction(Player* bot, Action* action)
{
    if (!action)
        return 0;

    Rules::FamilyMask mask = Family::AnyAction;

    if (dynamic_cast<MovementAction*>(action))
    {
        mask |= Family::AnyMovement;

        if (typeid(*action) == typeid(CombatFormationMoveAction))
            mask |= Family::CombatFormationMove;
        else if (dynamic_cast<TankFaceAction*>(action))
            mask |= Family::TankFace;
        else if (dynamic_cast<SetBehindTargetAction*>(action))
            mask |= Family::SetBehind;
        else if (dynamic_cast<RearFlankAction*>(action))
            mask |= Family::RearFlank;
        else if (dynamic_cast<ReachPartyMemberToHealAction*>(action))
            mask |= Family::ReachHeal;
        else if (dynamic_cast<ReachTargetAction*>(action))
            mask |= Family::Reach;
        else if (dynamic_cast<FollowAction*>(action))
            mask |= Family::Follow;
        else if (dynamic_cast<FleeAction*>(action))
            mask |= Family::Flee;
        else if (dynamic_cast<RunAwayAction*>(action))
            mask |= Family::RunAway;
        else if (dynamic_cast<MoveRandomAction*>(action))
            mask |= Family::MoveRandom;
        else if (dynamic_cast<MoveOutOfCollisionAction*>(action))
            mask |= Family::MoveOutOfCollision;
        else if (dynamic_cast<MoveOutOfEnemyContactAction*>(action))
            mask |= Family::MoveOutOfEnemyContact;
        else if (dynamic_cast<AvoidAoeAction*>(action))
            mask |= Family::AvoidAoe;
        else if (dynamic_cast<AttackAction*>(action))
        {
            mask |= Family::Attack;

            if (dynamic_cast<MeleeAction*>(action))
                mask |= Family::Melee;
            else if (dynamic_cast<DpsAssistAction*>(action))
                mask |= Family::DpsAssist;
            else if (dynamic_cast<TankAssistAction*>(action))
                mask |= Family::TankAssist;
            else if (dynamic_cast<DpsAoeAction*>(action))
                mask |= Family::DpsAoe;
            else if (dynamic_cast<AggressiveTargetAction*>(action))
                mask |= Family::AggressiveTarget;
            else if (dynamic_cast<AttackAnythingAction*>(action))
                mask |= Family::AttackAnything;
            else if (dynamic_cast<AttackLeastHpTargetAction*>(action))
                mask |= Family::AttackLeastHp;
            else if (dynamic_cast<AttackRtiTargetAction*>(action))
                mask |= Family::AttackRti;
        }

        return mask;
    }

    if (dynamic_cast<CastSpellAction*>(action))
    {
        mask |= Family::Spell;

        if (dynamic_cast<CastReachTargetSpellAction*>(action) || dynamic_cast<DemonChargeAction*>(action))
            mask |= Family::Charge;
        else if (dynamic_cast<CastBlinkBackAction*>(action))
            mask |= Family::Blink;
        else if (dynamic_cast<CastDisengageAction*>(action))
            mask |= Family::Disengage;
        else if (dynamic_cast<CastDebuffSpellOnAttackerAction*>(action))
            mask |= Family::DebuffOnAttacker;
        else if (EncounterHelpers::IsTauntAction(bot, action) || dynamic_cast<CastTauntOnSnareTargetAction*>(action))
            mask |= Family::Taunt;

        return mask;
    }

    if (dynamic_cast<DropTargetAction*>(action))
        mask |= Family::DropTarget;
    else if (dynamic_cast<PetAttackAction*>(action))
        mask |= Family::PetAttack;

    return mask;
}

EncounterDefinition::EncounterDefinition(uint32 encounterId, EncounterGate gate, Define define)
    : _encounterId(encounterId), _gate(gate)
{
    EncounterBuilder builder(*this);
    define(builder);

    std::unordered_map<std::string, Predicate> whereOf;
    for (Row const& row : _rows)
    {
        auto const [found, added] = whereOf.try_emplace(row.trigger, row.where);
        ASSERT(added || found->second == row.where, "Raid boss {} gives the trigger '{}' two BetweenPulls conditions",
               _encounterId, row.trigger);
    }

    std::vector<std::string> movers;
    for (Row const& row : _rows)
        if (row.flag == EncounterRow::Mover)
            movers.push_back(row.action);

    for (std::shared_ptr<Rules::Rule> const& rule : builder._moverRules)
        rule->passNames.insert(rule->passNames.end(), movers.begin(), movers.end());
}

void EncounterDefinition::RegisterTriggers(std::unordered_map<std::string, TriggerCreator>& creators) const
{
    for (Row const& row : _rows)
        ASSERT(!creators.contains(row.trigger), "Two raid bosses declare the trigger '{}'", row.trigger);

    for (Row const& row : _rows)
    {
        TriggerCreator inner = row.makeTrigger;
        EncounterGate const gate = _gate;
        uint32 const encounterId = _encounterId;
        Predicate const where = row.where;
        creators[row.trigger] = [inner, gate, encounterId, where](PlayerbotAI* botAI) -> Trigger*
        { return new EncounterGatedTrigger(botAI, inner(botAI), gate, encounterId, where); };
    }
}

void EncounterDefinition::RegisterActions(std::unordered_map<std::string, ActionCreator>& creators) const
{
    for (Row const& row : _rows)
        ASSERT(!row.makeAction || !creators.contains(row.action), "Two raid bosses register the action '{}'",
               row.action);

    for (Row const& row : _rows)
        if (row.makeAction)
            creators[row.action] = row.makeAction;
}

void EncounterDefinition::AddTriggerNodes(std::vector<TriggerNode*>& triggers) const
{
    // One node per run of rows: ProcessTriggers checks a quiet trigger again for every node that names it.
    for (std::size_t first = 0; first < _rows.size();)
    {
        std::vector<NextAction> actions;
        std::size_t next = first;
        for (; next < _rows.size() && _rows[next].trigger == _rows[first].trigger; ++next)
            actions.push_back(NextAction(_rows[next].action, _rows[next].priority));

        triggers.push_back(new TriggerNode(_rows[first].trigger, std::move(actions)));
        first = next;
    }
}

void EncounterDefinition::AddMultipliers(PlayerbotAI* botAI, std::vector<Multiplier*>& multipliers) const
{
    // AddRule and HandWritten are the only creators, and both build an EncounterMultiplier
    std::vector<EncounterMultiplier*> made;
    made.reserve(_multipliers.size());
    for (MultiplierCreator const& make : _multipliers)
        made.push_back(static_cast<EncounterMultiplier*>(make(botAI)));

    std::shared_ptr<CaresActionIndex> index;
    for (Multiplier* multiplier : multipliers)
    {
        auto* const bound = dynamic_cast<EncounterMultiplier*>(multiplier);
        if (bound && bound->ActionIndex()->Owner() == botAI)
        {
            index = bound->ActionIndex();
            break;
        }
    }

    if (!index)
        index = std::make_shared<CaresActionIndex>(botAI);

    // A table holds one bit per multiplier, so a definition past MAX_CARES_SLOTS gets another one
    for (std::size_t first = 0; first < made.size(); first += Rules::MAX_CARES_SLOTS)
    {
        std::size_t const end = std::min(made.size(), first + Rules::MAX_CARES_SLOTS);
        std::vector<Rules::CaresSlot> slots;
        for (std::size_t i = first; i < end; ++i)
            slots.push_back(made[i]->Slot());

        auto const table = std::make_shared<CaresTable>(std::move(slots), index);
        for (std::size_t i = first; i < end; ++i)
            made[i]->Bind(table, i - first);
    }

    multipliers.insert(multipliers.end(), made.begin(), made.end());
}

void EncounterDefinition::NoteFightEnd(PlayerbotAI* botAI) const
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    uint32 const instanceId = bot ? bot->GetInstanceId() : 0;
    if (!instanceId)
        return;

    if (_gate.live(botAI, _encounterId))
    {
        _wasLive.For(instanceId) = true;
        return;
    }

    if (!_wasLive.Find(instanceId))
        return;

    _wasLive.Reset(instanceId);
    _onFightEnd(botAI);
}

void EncounterDefinition::OnTick(PlayerbotAI* botAI) const
{
    if (_onFightEnd)
        NoteFightEnd(botAI);

    if (_tick && ItemOpen(botAI, _gate, _encounterId, _tickWhere))
        _tick(botAI);
}

void EncounterBuilder::Node(std::string trigger, EncounterDefinition::TriggerCreator makeTrigger, std::string action,
                            EncounterDefinition::ActionCreator makeAction, float priority, EncounterRow flag)
{
    _definition._rows.push_back({std::move(trigger), std::move(makeTrigger), std::move(action), std::move(makeAction),
                                 priority, flag, _where});
}

void EncounterBuilder::OwnMovement(char const* name, RoleMask roles, Predicate predicate, FamilyMask keep,
                                   std::vector<std::string> movers)
{
    bool const moverRows = movers.empty();
    AddRule(name, roles, predicate, Rules::OwnMovement(std::move(movers), keep), moverRows);
}

void EncounterBuilder::OwnTargeting(char const* name, RoleMask roles, Predicate predicate, FamilyMask pickers)
{
    AddRule(name, roles, predicate, Rules::OwnTargeting(pickers), false);
}

void EncounterBuilder::Block(char const* name, RoleMask roles, Predicate predicate, FamilyMask families,
                             std::vector<std::string> names)
{
    AddRule(name, roles, predicate, Rules::Block(families, std::move(names)), false);
}

void EncounterBuilder::Exclusive(char const* name, RoleMask roles, Predicate predicate, FamilyMask keep,
                                 std::vector<std::string> keepNames)
{
    AddRule(name, roles, predicate, Rules::Exclusive(keep, std::move(keepNames)), false);
}

void EncounterBuilder::Tick(EncounterDefinition::TickFn tick)
{
    _definition._tick = tick;
    _definition._tickWhere = _where;
}

void EncounterBuilder::BetweenPulls(Predicate where, EncounterDefinition::Define define)
{
    ASSERT(where && !_where && _definition._gate.betweenPulls,
           "Raid boss {}: BetweenPulls needs a condition and a gate with a between-pulls check, and cannot be nested",
           _definition._encounterId);

    _where = where;
    define(*this);
    _where = nullptr;
}

void EncounterBuilder::OnFightEnd(EncounterDefinition::TickFn reset) { _definition._onFightEnd = reset; }

void EncounterBuilder::AddRule(char const* name, RoleMask roles, Predicate predicate, Rules::Rule rule, bool moverRows)
{
    auto const shared = std::make_shared<Rules::Rule>(std::move(rule));
    if (moverRows)
        _moverRules.push_back(shared);

    EncounterGate const gate = _definition._gate;
    uint32 const encounterId = _definition._encounterId;
    Predicate const where = _where;
    _definition._multipliers.push_back(
        [label = std::string(name), roles, predicate, shared, gate, encounterId,
         where](PlayerbotAI* botAI) -> ::Multiplier*
        {
            return new EncounterRuleMultiplier(botAI, label.c_str(), shared, roles, predicate, gate, encounterId,
                                               where);
        });
}

void EncounterBuilder::HandWritten(FamilyMask families, EncounterDefinition::MultiplierCreator make, bool live)
{
    ASSERT(!live || !_where, "Raid boss {}: a LiveMultiplier inside BetweenPulls never runs between pulls",
           _definition._encounterId);

    EncounterGate const gate = _definition._gate;
    uint32 const encounterId = _definition._encounterId;
    Predicate const where = _where;
    _definition._multipliers.push_back(
        [families, make, gate, encounterId, live, where](PlayerbotAI* botAI) -> ::Multiplier*
        { return new EncounterGatedMultiplier(botAI, make(botAI), families, gate, encounterId, live, where); });
}

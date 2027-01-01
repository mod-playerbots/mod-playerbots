/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SHAREDVALUECONTEXT_H
#define PLAYERBOTS_SHAREDVALUECONTEXT_H

#include "LootValues.h"
#include "NamedObjectContext.h"
#include "PlayerbotAI.h"
#include "PvpValues.h"
#include "QuestValues.h"
#include <sstream>
#include <string>

class SharedValueContext : public NamedObjectContext<UntypedValue>
{
public:
    static SharedValueContext& instance()
    {
        static SharedValueContext instance;

        return instance;
    }

    template <class T>
    Value<T>* getGlobalValue(std::string const name)
    {
        // should never reach here
        SharedNamedObjectContextList<UntypedValue> sValueContexts;
        sValueContexts.Add(this);
        NamedObjectContextList<UntypedValue> valueContexts(sValueContexts);
        PlayerbotAI* botAI = new PlayerbotAI();

        UntypedValue* value = valueContexts.GetContextObject(name, botAI);
        delete botAI;
        return dynamic_cast<Value<T>*>(value);
    }

    template <class T>
    Value<T>* getGlobalValue(std::string const name, std::string const param)
    {
        return getGlobalValue<T>((std::string(name) + "::" + param));
    }

    template <class T>
    Value<T>* getGlobalValue(std::string const name, uint32 param)
    {
        std::ostringstream out;
        out << param;
        return getGlobalValue<T>(name, out.str());
    }

private:
    SharedValueContext() : NamedObjectContext(true)
    {
        Register<BgMastersValue>("bg masters");
        Register<EntryLootListValue>("entry loot list");
    }
    ~SharedValueContext() = default;

    SharedValueContext(SharedValueContext const&) = delete;
    SharedValueContext& operator=(SharedValueContext const&) = delete;

    SharedValueContext(SharedValueContext&&) = delete;
    SharedValueContext& operator=(SharedValueContext&&) = delete;
};

#define sSharedValueContext SharedValueContext::instance()

#endif

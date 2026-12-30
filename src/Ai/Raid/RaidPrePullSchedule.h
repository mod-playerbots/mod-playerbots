/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDPREPULLSCHEDULE_H
#define PLAYERBOTS_RAIDPREPULLSCHEDULE_H

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace RaidPrePullSchedule
{
constexpr std::uint32_t MIN_SECONDS = 3;
constexpr std::uint32_t MAX_SECONDS = 30;

constexpr std::int32_t LAUNCH_AFTER_ZERO_MS = 1000;
constexpr std::int32_t SHORTEST_CAST_LEAD_MS = 300;
constexpr std::int32_t STOP_BEFORE_LAUNCH_MS = 200;
constexpr std::int32_t EXPIRE_AFTER_ZERO_MS = 3000;
constexpr std::int32_t REST_ENDS_MS = 10000;

enum class CommandKind : std::uint8_t
{
    None,
    Start,
    Cancel,
    Malformed
};

struct Command
{
    CommandKind kind = CommandKind::None;
    std::uint32_t seconds = 0;
    bool force = false;
};

inline Command ParseCommand(std::string_view text)
{
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    std::istringstream in(lower);
    std::vector<std::string> words;
    for (std::string word; in >> word;)
        words.push_back(word);

    auto const isDigit = [](unsigned char c) { return std::isdigit(c) != 0; };
    if (words.size() < 2 || words[0] != "pull" || !std::all_of(words[1].begin(), words[1].end(), isDigit))
        return {};

    Command command;
    command.kind = CommandKind::Malformed;
    if (words[1].size() > 3 || words.size() > 3 || (words.size() == 3 && words[2] != "force"))
        return command;

    command.seconds = static_cast<std::uint32_t>(std::stoul(words[1]));
    command.force = words.size() == 3;
    if (!command.seconds)
        command.kind = CommandKind::Cancel;
    else if (command.seconds >= MIN_SECONDS && command.seconds <= MAX_SECONDS)
        command.kind = CommandKind::Start;

    return command;
}

constexpr std::int32_t UntilZeroMs(std::uint32_t now, std::uint32_t zero)
{
    return static_cast<std::int32_t>(zero - now);
}

enum class Step : std::uint8_t
{
    Army,
    Totems,
    TankCare,
    MirrorImage,
    Redirect,
    Potion,
    LongCast,
    OwnBuff
};

constexpr std::uint8_t StepBit(Step step) { return static_cast<std::uint8_t>(1u << static_cast<std::uint8_t>(step)); }

struct Window
{
    std::int32_t openMs;
    std::int32_t closeMs;

    constexpr bool Holds(std::int32_t untilZeroMs) const { return untilZeroMs <= openMs && untilZeroMs >= closeMs; }
};

constexpr std::int32_t POTION_BEFORE_CAST_MS = 700;
constexpr std::int32_t BUFF_BEFORE_CAST_MS = 2300;
constexpr std::int32_t GLOBAL_COOLDOWN_MS = 1500;

constexpr bool StopDue(std::uint32_t now, std::uint32_t launch)
{
    return UntilZeroMs(now, launch) <= STOP_BEFORE_LAUNCH_MS;
}

constexpr std::int32_t CastStartMs(std::uint32_t longCastMs)
{
    return std::max(SHORTEST_CAST_LEAD_MS, static_cast<std::int32_t>(longCastMs) - LAUNCH_AFTER_ZERO_MS);
}

constexpr Window BeforeCast(Window window, std::uint32_t longCastMs)
{
    if (!longCastMs)
        return window;

    std::int32_t const castStart = CastStartMs(longCastMs);
    return {std::max(window.openMs, castStart + BUFF_BEFORE_CAST_MS),
            std::max(window.closeMs, castStart + GLOBAL_COOLDOWN_MS)};
}

constexpr Window WindowOf(Step step, std::uint32_t longCastMs = 0)
{
    switch (step)
    {
        case Step::Army:
            return {10000, 6000};
        case Step::Totems:
            return {6000, 2000};
        case Step::TankCare:
            return {5000, 1000};
        case Step::MirrorImage:
            return BeforeCast({3000, 1000}, longCastMs);
        case Step::Redirect:
            return {3000, 500};
        case Step::Potion:
            return {longCastMs ? std::max(1500, CastStartMs(longCastMs) + POTION_BEFORE_CAST_MS) : 1500, 200};
        case Step::LongCast:
            return longCastMs ? Window{CastStartMs(longCastMs), 0} : Window{-1, 0};
        case Step::OwnBuff:
            break;
    }

    return {-1, 0};
}

inline std::optional<std::uint32_t> DueNumber(std::int32_t untilZeroMs, std::uint32_t said)
{
    constexpr std::array<std::uint32_t, 7> numbers = {0, 1, 2, 3, 4, 5, 10};
    for (std::uint32_t number : numbers)
        if (untilZeroMs <= static_cast<std::int32_t>(number) * 1000)
            return number < said ? std::optional<std::uint32_t>(number) : std::nullopt;

    return std::nullopt;
}

constexpr std::int32_t DepartMs(float distanceYd, float arriveYd, float yardsPerSecond)
{
    if (distanceYd <= arriveYd || yardsPerSecond <= 0.0f)
        return 0;

    return static_cast<std::int32_t>((distanceYd - arriveYd) / yardsPerSecond * 1000.0f);
}
}  // namespace RaidPrePullSchedule

#endif

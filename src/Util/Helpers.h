/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HELPERS_H
#define PLAYERBOTS_HELPERS_H

#include <cstdint>
#include <string>
#include <vector>

#include "Define.h"

/**
 * Wrap-safe "a is before b" comparison of getMSTime() timestamps.
 *
 * getMSTime() is a uint32 of milliseconds since process start and wraps
 * every ~49.7 days, so plain < on two of them inverts across the wrap.
 * The modular difference stays correct while the true gap is under
 * 2^31 ms (~24.8 days); when the stored value is a start time prefer
 * the plain `getMSTime() - start < window` form instead.
 *
 * @param a Timestamp to compare
 * @param b Timestamp to compare
 * @return True when a is strictly before b on the modular clock
 */
inline bool MsBefore(uint32 a, uint32 b) { return static_cast<int32>(a - b) < 0; }

/**
 * Case-insensitive substring search.
 *
 * @param haystack The string to search in
 * @param needle   The substring to search for
 * @return Pointer to the first matching position in haystack, or nullptr if not found.
 */
char* strstri(char const* haystack, char const* needle);

/**
 * Trim whitespace from the left side of a string (in place).
 *
 * @param s The string to trim
 * @return Reference to the modified string
 */
std::string& ltrim(std::string& s);

/**
 * Trim whitespace from the right side of a string (in place).
 *
 * @param s The string to trim
 * @return Reference to the modified string
 */
std::string& rtrim(std::string& s);

/**
 * Trim whitespace from both ends of a string (in place).
 *
 * @param s The string to trim
 * @return Reference to the modified string
 */
std::string& trim(std::string& s);

/**
 * Split a string using a C-string delimiter.
 *
 * @param dest  Vector to store split tokens
 * @param str   String to split
 * @param delim C-string delimiter
 */
void split(std::vector<std::string>& dest, std::string const str, char const* delim);

/**
 * Split a string using a single character delimiter.
 *
 * @param s     String to split
 * @param delim Delimiter character
 * @param elems Vector to store split tokens
 * @return Reference to the vector containing tokens
 */
std::vector<std::string>& split(std::string const s, char delim, std::vector<std::string>& elems);

/**
 * Split a string using a single character delimiter.
 *
 * @param s     String to split
 * @param delim Delimiter character
 * @return Vector containing split tokens
 */
std::vector<std::string> split(std::string const s, char delim);

#endif

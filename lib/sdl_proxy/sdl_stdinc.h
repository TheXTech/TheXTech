/*
 * TheXTech - A platform game engine ported from old source code for VB6
 *
 * Copyright (c) 2009-2011 Andrew Spinks, original VB6 code
 * Copyright (c) 2020-2026 Vitaly Novichkov <admin@wohlnet.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once
#ifndef SDL_SDL_STDINC_H
#define SDL_SDL_STDINC_H

// IWYU pragma: begin_exports
#if !defined(SDLRPOXY_NULL)

#include <SDL2/SDL_stdinc.h>

#ifdef _MSC_VER
// Workaround for MSVC where SDL_sscanf fails to parse a string
// See details: https://github.com/libsdl-org/SDL/issues/8423
#   define XTECH_sscanf sscanf
#else
#   define XTECH_sscanf SDL_sscanf
#endif

#else // USING POSIX FUNCTIONS ONLY

#include "null/sdl_null.h"

#include <cstdint>

#define XTECH_sscanf sscanf

#define SDL_vsnprintf  vsnprintf
#define SDL_snprintf   snprintf

#ifdef SDL_min
#   undef SDL_min
#endif

#ifdef SDL_max
#   undef SDL_max
#endif

#ifdef SDL_SwapLE32
#   undef SDL_SwapLE32
#endif

#ifdef SDL_SwapBE32
#   undef SDL_SwapBE32
#endif

#ifdef THEXTECH_BIG_ENDIAN
// based on SDL formula
inline uint32_t SDL_SwapLE32(uint32_t x)
{
    return static_cast<uint32_t>(((x << 24) | ((x << 8) & 0x00FF0000) |
                                ((x >> 8) & 0x0000FF00) | (x >> 24)));
}
inline uint32_t SDL_SwapBE32(uint32_t x)
{
    return x;
}
#else
inline uint32_t SDL_SwapLE32(uint32_t x)
{
    return x;
}
inline uint32_t SDL_SwapBE32(uint32_t x)
{
    return static_cast<uint32_t>(((x << 24) | ((x << 8) & 0x00FF0000) |
                                ((x >> 8) & 0x0000FF00) | (x >> 24)));
}
#endif


#define SDL_GetError() "<SDL Error API is unavailable>"
#define SDL_ClearError() (void)0
inline void SDL_SetError(const char *fmt, ...) { (void)fmt; /* Do Nothing!*/ }


template<class value_t>
inline value_t SDL_min(value_t x, value_t y)
{
    return x < y ? x : y;
}

template<class value_t>
inline value_t SDL_max(value_t x, value_t y)
{
    return x > y ? x : y;
}

inline double SDL_fmod(double x, double y)
{
    return fmod(x, y);
}

inline int SDL_abs(int i)
{
    return (i < 0) ? -i : i;
}

extern size_t SDL_strlcpy(char *dst, const char *src, size_t dsize);
extern size_t SDL_strlcat(char *dst, const char *src, size_t dsize);

SDL_IMPORT(malloc)
SDL_IMPORT(free)

SDL_IMPORT(memset)
SDL_IMPORT(memcpy)
SDL_IMPORT(memcmp)
SDL_IMPORT(strdup)
SDL_IMPORT(strlen)
SDL_IMPORT(strtol)
SDL_IMPORT(atoi)
SDL_IMPORT(atof)
SDL_IMPORT(sscanf)
SDL_IMPORT(strcmp)
SDL_IMPORT(strncmp)
SDL_IMPORT(strcasecmp)
SDL_IMPORT(strncasecmp)
SDL_IMPORT(getenv)

SDL_IMPORT_MATH(fabs)
SDL_IMPORT_MATH(floor)
SDL_IMPORT_MATH(ceil)
SDL_IMPORT_MATH(round)
SDL_IMPORT_MATH(sqrt)

#endif
// IWYU pragma: end_exports

#endif // #ifndef SDL_SDL_STDINC_H

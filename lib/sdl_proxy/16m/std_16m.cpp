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

#include "../sdl_timer.h"
#include "../sdl_stdinc.h"

#include <nds.h>

#ifndef __CALICO__

uint32_t curTime_ticks = 0u;
bool inited = false;

void s_updateTimer()
{
    if(!inited)
    {
        timerStart(1, ClockDivider_1024, 0, nullptr);
        timerStart(2, (ClockDivider)TIMER_CASCADE, 0, nullptr);
        inited = true;
    }

    curTime_ticks = TIMER_DATA(1) + (TIMER_DATA(2) << 16);
}

uint32_t SDL_GetTicks()
{
    s_updateTimer();

    return (uint64_t)curTime_ticks * 1000 / (BUS_CLOCK>>10);
}

uint64_t SDL_GetMicroTicks()
{
    s_updateTimer();

    return (uint64_t)curTime_ticks * 1000000 / (BUS_CLOCK>>10);
}

void SDL_Delay(int ms)
{
    uint64_t want = SDL_GetMicroTicks() + ms * 1000;

    while(SDL_GetMicroTicks() < want)
        swiDelay(0x126f); // ~120us
}

#endif

#ifdef __CALICO__

uint32_t SDL_GetTicks()
{
    return (uint64_t)tickGetCount() * 1000 / TICK_FREQ;
}

uint64_t SDL_GetMicroTicks()
{
    return (uint64_t)tickGetCount() * 1000000 / TICK_FREQ;
}

void SDL_Delay(int ms)
{
    threadSleep(ms * 1000);
}

#endif


size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen)
{
    size_t srclen = strlen(src);

    if(maxlen > 0)
    {
        size_t len = srclen < maxlen - 1 ? srclen : maxlen - 1;
        memcpy(dst, src, len);
        dst[len] = '\0';
    }

    return srclen;
}

// Copied from https://cvsweb.openbsd.org/checkout/src/lib/libc/string/strlcat.c?rev=1.16&content-type=text/x-cvsweb-markup
/*
 * Appends src to string dst of size dsize (unlike strncat, dsize is the
 * full size of dst, not space left).  At most dsize-1 characters
 * will be copied.  Always NUL terminates (unless dsize <= strlen(dst)).
 * Returns strlen(src) + MIN(dsize, strlen(initial dst)).
 * If retval >= dsize, truncation occurred.
 */
size_t SDL_strlcat(char *dst, const char *src, size_t dsize)
{
    const char *odst = dst;
    const char *osrc = src;
    size_t n = dsize;
    size_t dlen;

    /* Find the end of dst and adjust bytes left but don't go past end. */
    while(n-- != 0 && *dst != '\0')
        dst++;

    dlen = dst - odst;
    n = dsize - dlen;

    if(n-- == 0)
        return(dlen + strlen(src));
    while (*src != '\0')
    {
        if(n != 0)
        {
            *dst++ = *src;
            n--;
        }
        src++;
    }
    *dst = '\0';

    return dlen + (src - osrc);	/* count does not include NUL */
}

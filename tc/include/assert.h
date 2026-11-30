/*
 * UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */
#undef assert
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
void __assert_fail (const char *, const char *, unsigned int, const char *) __attribute__ ((__noreturn__));
#define assert(e) ((void) ((e) ? 0 : (__assert_fail (#e, __FILE__, __LINE__, 0), 0)))
#endif

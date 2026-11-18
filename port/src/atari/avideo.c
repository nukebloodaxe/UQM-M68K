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
/* avideo.c - no FMV on the Atari: video calls report "nothing played" */
#include "libs/vidlib.h"
BOOLEAN InstallVideoResType (void) { return TRUE; }
BOOLEAN InitVideoPlayer (BOOLEAN cd) { (void) cd; return TRUE; }
void UninitVideoPlayer (void) { }
VIDEO_REF LoadVideoFile (const char *p) { (void) p; return 0; }
BOOLEAN DestroyVideo (VIDEO_REF v) { (void) v; return TRUE; }
VIDEO_TYPE VidPlay (VIDEO_REF v) { (void) v; return NO_FMV; }
VIDEO_TYPE VidPlayEx (VIDEO_REF v, MUSIC_REF a, MUSIC_REF s, DWORD l) { (void) v; (void) a; (void) s; (void) l; return NO_FMV; }
void VidStop (void) { }
VIDEO_REF VidPlaying (void) { return 0; }
BOOLEAN VidProcessFrame (void) { return FALSE; }
DWORD VidGetPosition (void) { return 0; }
BOOLEAN VidSeek (DWORD p) { (void) p; return FALSE; }
LEGACY_VIDEO LoadLegacyVideoInstance (RESOURCE r) { (void) r; return 0; }
BOOLEAN DestroyLegacyVideo (LEGACY_VIDEO v) { (void) v; return TRUE; }
LEGACY_VIDEO_REF PlayLegacyVideo (LEGACY_VIDEO v) { (void) v; return 0; }
void StopLegacyVideo (LEGACY_VIDEO_REF r) { (void) r; }
BOOLEAN PlayingLegacyVideo (LEGACY_VIDEO_REF r) { (void) r; return FALSE; }

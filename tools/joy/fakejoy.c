/* UQM-M68K - The Ur-Quan Masters for the Atari STE
 * Copyright (C) 2026 Nuke Bloodaxe
 * This program is free software, under the GNU General Public License,
 * version 2 or (at your option) any later version; see COPYING.
 * (stage 56) tools/hplay.sh JOYSO=...: built by hplay.sh with cc */
/* LD_PRELOAD shim: two fake SDL joysticks for Hatari, state read from a
 * 8-byte file FAKEJOY (default /tmp/fakejoy): per stick
 * [up, down, left, right] in bits 0-3 of byte 0, fire bits 0-1 of byte 1 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
typedef struct _SDL_Joystick SDL_Joystick;
static volatile unsigned char *st;
static void init (void)
{
	if (st) return;
	const char *p = getenv ("FAKEJOY"); if (!p) p = "/tmp/fakejoy";
	int fd = open (p, O_RDWR | O_CREAT, 0666);
	if (ftruncate (fd, 8)) {}
	st = mmap (0, 8, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
}
int SDL_NumJoysticks (void) { init (); return 2; }
SDL_Joystick *SDL_JoystickOpen (int i) { init (); return (SDL_Joystick *) (intptr_t) (0x100 + i); }
void SDL_JoystickClose (SDL_Joystick *j) { (void) j; }
const char *SDL_JoystickName (SDL_Joystick *j) { return ((intptr_t) j & 1) ? "FakeJoy B" : "FakeJoy A"; }
int SDL_JoystickNumAxes (SDL_Joystick *j) { (void) j; return 2; }
int SDL_JoystickNumButtons (SDL_Joystick *j) { (void) j; return 2; }
int16_t SDL_JoystickGetAxis (SDL_Joystick *j, int a)
{
	int i = (intptr_t) j & 1; unsigned char d = st[i * 2];
	if (a == 0) return (d & 4) ? -32767 : (d & 8) ? 32767 : 0;
	if (a == 1) return (d & 1) ? -32767 : (d & 2) ? 32767 : 0;
	return 0;
}
uint8_t SDL_JoystickGetButton (SDL_Joystick *j, int b)
{ int i = (intptr_t) j & 1; return (st[i * 2 + 1] >> b) & 1; }
uint8_t SDL_JoystickGetHat (SDL_Joystick *j, int h) { (void) j; (void) h; return 0; }

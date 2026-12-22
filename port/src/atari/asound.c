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
/* asound.c - UQM sound API on the Atari STE.
 *
 * Stage 1: resources load for real (sound banks -> 8-bit signed PCM in
 * RAM, music -> raw MOD bytes) so the game logic sees valid handles;
 * playback goes through asnd_* hooks that the DMA-sound kernel fills in.
 */
#include "uqm/autoplay.h"
#include <stdlib.h>
#include <string.h>
#include "libs/sndlib.h"
#include "libs/reslib.h"
#include "libs/strlib.h"
#include "libs/strings/strintrn.h"
#include "libs/memlib.h"
#include "libs/log.h"
#include "libs/uio.h"
#include "libs/sound/trackplayer.h"
#include "libs/callback.h"
#include "options.h"
#include "atari/asound.h"

int snddriver, soundflags;
float musicVolumeScale = 1.0f, sfxVolumeScale = 1.0f,
		speechVolumeScale = 1.0f;
int musicVolume = 255;

struct tfb_soundsample
{
	signed char *data;
	unsigned long length;
	unsigned long rate;
	/* music: tune handle in MUSIC.PAK (0 = none: silent) */
	long tune;
	/* effects: for the effects volume (re-read when it changes) */
	struct tfb_soundsample *next;
	char *path;
	short gain;	/* applied, /256 */
	unsigned char from_pack;
	unsigned char bad;	/* (stage 59) reported as changed */
	unsigned char fmt;	/* (stage 59) asnd_fx_fmt () the data is in */
	unsigned long sum;	/* (stage 59) of the data as loaded */
};

/* (stage 59) a quick sum of an effect's data (every 16th byte and the
 * last 64), kept at load and checked at each play: anything writing over
 * effect data shows in the log the moment that effect plays */
static unsigned long
fx_sum (const TFB_SoundSample *s)
{
	unsigned long h = s->length, i;
	const unsigned char *d = (const unsigned char *) s->data;
	if (!d)
		return 0;
	for (i = 0; i < s->length; i += 16)
		h = h * 31 + d[i];
	for (i = s->length > 64 ? s->length - 64 : 0; i < s->length; i++)
		h = h * 31 + d[i];
	return h;
}
static unsigned long fx_bad_n, fx_fallback_n, fx_fmt_n;
extern int asnd_fx_fmt (void);
extern int asnd_fx_convert (signed char **pd, unsigned long *pn, int from);

/* ------------------------------------------------------------ volumes
 * The LMC1992's master volume (2 dB steps) is set to the louder of the
 * two volume options; the quieter one is done in software: music through
 * the kernel's volume table (asnd_music_volume, costs ~4 % of the CPU at
 * 12517 Hz mono), effects scaled when they are loaded (and loaded again
 * when the option changes). Full volume on both = no software scaling. */
static TFB_SoundSample *fx_list;
static int fx_gain = 256, mus_gain = 256;	/* /256 */
static float lvl_mus = -1.0f, lvl_sfx = -1.0f, lvl_spk = -1.0f;
extern void asnd_spk_volume (int v);
#include "uqm/setup.h"	/* usingSpeech */
#include "amath.h"

static void
fx_scale (signed char *d, unsigned long n, int g)
{
	signed char t[69];
	int v;
	if (g >= 256)
		return;
	for (v = 0; v < 69; v++)
	{
		int x = (v - 34) * g;
		t[v] = (signed char) ((x + (x < 0 ? -128 : 128)) / 256 + 34);
	}
	while (n--)
	{
		unsigned char c = (unsigned char) *d;
		*d++ = t[c < 69 ? c : 34];
	}
}

/* an effect sample is ready: volume, kernel preparation, registry */
static TFB_SoundSample *
fx_done (TFB_SoundSample *s, const char *path, int pack)
{
	fx_scale (s->data, s->length, fx_gain);
	asnd_fx_prepare (&s->data, &s->length);
	s->fmt = asnd_fx_fmt ();
	s->gain = fx_gain;
	s->from_pack = pack;
	s->path = strdup (path);
	s->sum = fx_sum (s);
	s->next = fx_list;
	fx_list = s;
	return s;
}

static void
fx_unlink (TFB_SoundSample *s)
{
	TFB_SoundSample **pp;
	for (pp = &fx_list; *pp; pp = &(*pp)->next)
		if (*pp == s)
		{
			*pp = s->next;
			break;
		}
	free (s->path);
}

/* read an effect again from where it came, at fx_gain and in the
 * kernel's current format (its length may change) */
static void
fx_reload (TFB_SoundSample *s)
{
	signed char *d = NULL;
	unsigned long n = 0;
	if (!s->path || !s->path[0] || !s->data)
		return;
	if (s->from_pack)
		d = asnd_fx_load_raw (s->path, &n);
	else
	{
		long size;
		unsigned char *f = auio_load (contentDir, s->path, &size);
		if (f && size >= 12 && !memcmp (f, "ASFX", 4))
		{
			memcpy (&n, f + 8, 4);
			if (n > (unsigned long) size - 12)
				n = size - 12;
			memmove (f, f + 12, n);
			while (n & 3)
				f[n++] = 34;	/* (12 header bytes of room) */
			d = (signed char *) f;
		}
		else
			free (f);
	}
	if (!d)
	{
		log_add (log_Warning, "sound: effect %s could not be read again"
				" (kept as it was)", s->path);
		return;
	}
	fx_scale (d, n, fx_gain);
	asnd_fx_prepare (&d, &n);
	asnd_forget_data (s->data, s->length);
	free (s->data);
	s->data = d;
	s->length = n;
	s->fmt = asnd_fx_fmt ();
	s->gain = fx_gain;
	s->sum = fx_sum (s);
	s->bad = 0;
}

/* (stage 59) after a format change: any effect fx_reload could not read
 * again (no path - converted from a .wav - or a failed read) converted in
 * place; one that cannot be is refused at play (PlayChannel) */
static void
fx_convert_left (void)
{
	TFB_SoundSample *s;
	int f = asnd_fx_fmt ();
	for (s = fx_list; s; s = s->next)
		if (s->data && s->fmt != f)
		{
			asnd_forget_data (s->data, s->length);
			if (asnd_fx_convert (&s->data, &s->length, s->fmt))
			{
				s->fmt = f;
				s->sum = fx_sum (s);
				s->bad = 0;
			}
			else
				log_add (log_Warning, "sound: effect %s left in the old"
						" format (not played)", s->path ? s->path : "?");
		}
}

static void
levels (void)
{
	float m = musicVolumeScale, e = sfxVolumeScale, top, hw;
	int step, g, remode;
	TFB_SoundSample *s;
	remode = asnd_fx_mode (optStereoSFX);	/* (stereo effect format) */
	if (remode)
	{
		for (s = fx_list; s; s = s->next)
			fx_reload (s);
		fx_convert_left ();
	}
	float sp = usingSpeech ? speechVolumeScale : 0.0f;
	if (m == lvl_mus && e == lvl_sfx && sp == lvl_spk)
		return;
	lvl_mus = m;
	lvl_sfx = e;
	lvl_spk = sp;
	top = m > e ? m : e;
	if (sp > top)
		top = sp;
	/* master volume: 0..40 = -80..0 dB in 2 dB steps */
	step = 0;
	hw = 1.0f;
	if (top > 0.0001f)
	{
		float db = 0.0f, x = top;	/* hardware at or above top */
		while (x * 1.2589254f <= 1.0001f && db > -80.0f)
			x *= 1.2589254f, db -= 2.0f;	/* 2 dB */
		step = 40 + (int) (db / 2.0f);
		for (hw = 1.0f, g = 40; g > step; g--)
			hw /= 1.2589254f;
	}
	asnd_master (step);
	mus_gain = top > 0.0001f ? (int) (m / hw * 256.0f + 0.5f) : 0;
	asnd_spk_volume (top > 0.0001f ? (int) (sp / hw * 256.0f + 0.5f) : 0);
	g = top > 0.0001f ? (int) (e / hw * 256.0f + 0.5f) : 0;
	if (mus_gain > 250)	/* (within 0.2 dB: no volume table) */
		mus_gain = 256;
	if (g > 250)
		g = 256;
	log_add (log_Info, "sound: volumes music %d%% effects %d%%: master %d dB,"
			" software music %d/256 effects %d/256", (int) (m * 100 + 0.5f),
			(int) (e * 100 + 0.5f), 2 * (step - 40), mus_gain, g);
	if (g != fx_gain)
	{
		fx_gain = g;
		for (s = fx_list; s; s = s->next)
			if (s->gain != fx_gain)
				fx_reload (s);
	}
}

/* ------------------------------------------------------------ init */
sint32 initAudio (sint32 driver, sint32 flags)
{
	(void) driver; (void) flags;
	asnd_init ();
	return 0;
}
void unInitAudio (void) { asnd_exit (); }
BOOLEAN InitSound (int argc, char *argv[]) { (void) argc; (void) argv; return TRUE; }
void UninitSound (void) { }

/* ------------------------------------------------------------ WAV */
static unsigned long rd32le (const unsigned char *p)
{ return p[0] | (p[1] << 8) | ((unsigned long) p[2] << 16) | ((unsigned long) p[3] << 24); }
static unsigned rd16le (const unsigned char *p) { return p[0] | (p[1] << 8); }

/* Effects come from UQM.PAK already converted (tools/mkpack.py): "ASFX",
 * u32 rate, u32 length, samples at the DMA rate as s + 34, |s| <= 34
 * (see asnd.s for why).
 * A plain WAV (an add-on pack) is converted here, crudely. */
static TFB_SoundSample *
load_wav (const char *path)
{
	long size;
	unsigned char *f, *p, *end;
	TFB_SoundSample *s;
	unsigned bits = 8, chans = 1;
	unsigned long rate = 11025, plen;
	signed char *pd;
	levels ();
	pd = asnd_fx_load_raw (path, &plen);
	if (pd)
	{	/* from the sound pack, at its rate */
		s = calloc (1, sizeof *s);
		s->data = pd;
		s->length = plen;
		s->rate = asnd_get_rate ();
		return fx_done (s, path, 1);
	}
	f = auio_load (contentDir, path, &size);
	if (!f)
	{
		log_add (log_Warning, "sound: can't load %s", path);
		return NULL;
	}
	if (asnd_get_rate () && fx_fallback_n++ < 20)
		log_add (log_Warning, "sound: effect %s not in the sound pack (or no"
				" memory to read it): from UQM.PAK", path);
	s = calloc (1, sizeof *s);
	if (size >= 12 && !memcmp (f, "ASFX", 4))
	{
		unsigned long len;
		memcpy (&rate, f + 4, 4);
		memcpy (&len, f + 8, 4);
		if (len > (unsigned long) size - 12)
			len = size - 12;
		if (!asnd_get_rate ())
			asnd_rate (rate);
		/* in place: the samples move to the start of the block */
		memmove (f, f + 12, len);
		while (len & 3)
			f[len++] = 34;	/* (12 header bytes of room) */
		s->data = (signed char *) f;
		s->length = len;
		s->rate = rate;
		return fx_done (s, path, 0);
	}
	p = f + 12;
	end = f + size;
	while (p + 8 <= end)
	{
		unsigned long len = rd32le (p + 4);
		if (!memcmp (p, "fmt ", 4))
		{
			chans = rd16le (p + 10);
			rate = rd32le (p + 12);
			bits = rd16le (p + 22);
		}
		else if (!memcmp (p, "data", 4))
		{
			unsigned long i, n, out = asnd_get_rate (), m;
			unsigned step = (bits / 8) * chans;
			if (!out)
				asnd_rate (out = 12517);
			if (len > (unsigned long) (end - p - 8))
				len = end - p - 8;
			n = len / step;
			m = (unsigned long) ((unsigned long long) n * out / rate);
			s->data = malloc (m + 4);
			memset (s->data, 34, m + 4);
			for (i = 0; i < m; i++)
			{
				const unsigned char *q = p + 8
						+ (unsigned long) ((unsigned long long) i * rate / out) * step;
				int v = bits == 8 ? (signed char) (q[0] ^ 0x80)
						: (signed char) q[1];
				s->data[i] = (signed char) (v * 34 / 128 + 34);
			}
			s->length = (m + 3) & ~3UL;
			s->rate = out;
			fx_done (s, path, 0);
			s->path[0] = 0;	/* (not read again) */
		}
		p += 8 + len + (len & 1);
	}
	free (f);
	return s;
}

static void *
_GetSoundBankData (uio_Stream *fp, DWORD length)
{
	char line[256], dir[256], name[300];
	TFB_SoundSample *fx[64];
	int n = 0, i;
	STRING_TABLE tab;
	STRING str;
	const char *slash;
	(void) length;

	dir[0] = 0;
	if (_cur_resfile_name && (slash = strrchr (_cur_resfile_name, '/')))
	{
		int l = slash - _cur_resfile_name + 1;
		memcpy (dir, _cur_resfile_name, l);
		dir[l] = 0;
	}
	while (n < 64 && uio_fgets (line, sizeof line, fp))
	{
		char fn[200];
		if (sscanf (line, "%199s", fn) != 1)
			continue;
		snprintf (name, sizeof name, "%s%s", dir, fn);
		fx[n] = load_wav (name);
		if (fx[n])
			n++;
	}
	if (!n)
		return NULL;
	tab = AllocStringTable (n, 0);
	for (i = 0, str = tab->strings; i < n; i++, str++)
	{
		TFB_SoundSample **t = HMalloc (sizeof *t);
		*t = fx[i];
		str->data = (STRINGPTR) t;
		str->length = sizeof (*t);
	}
	return tab;
}

static BOOLEAN
_ReleaseSoundBankData (void *data)
{
	STRING_TABLE tab = data;
	int i;
	if (!tab)
		return FALSE;
	for (i = 0; i < tab->size; i++)
	{
		TFB_SoundSample **t = (TFB_SoundSample **) tab->strings[i].data;
		if (t && *t)
		{
			asnd_forget_data ((*t)->data, (*t)->length);
			fx_unlink (*t);
			free ((*t)->data);
			free (*t);
		}
	}
	FreeStringTable (tab);
	return TRUE;
}

static BOOLEAN
_ReleaseMusicData (void *data)
{
	TFB_SoundSample **h = data;
	if (!h)
		return FALSE;
	if (*h)
	{
		asnd_music_stop_if (*h);
		free (*h);
	}
	HFree (h);
	return TRUE;
}

static void
GetSoundBankFileData (const char *pathname, RESOURCE_DATA *resdata)
{
	resdata->ptr = LoadResourceFromPath (pathname, _GetSoundBankData);
}

/* Music is not loaded: the tune of this content path is streamed from
 * MUSIC.PAK when it plays (pre-rendered from the .mod by tools/mkmusic.py;
 * a path that is not there - an .ogg of the 3DO packs - stays silent). */
static void
GetMusicFileData (const char *pathname, RESOURCE_DATA *resdata)
{
	TFB_SoundSample **h = HMalloc (sizeof *h);
	TFB_SoundSample *s = calloc (1, sizeof *s);
	s->tune = asnd_tune_find (pathname);
	*h = s;
	resdata->ptr = h;
	autoplay_music_loaded (h, pathname);
}

BOOLEAN
InstallAudioResTypes (void)
{
	InstallResTypeVectors ("SNDRES", GetSoundBankFileData,
			_ReleaseSoundBankData, NULL);
	InstallResTypeVectors ("MUSICRES", GetMusicFileData,
			_ReleaseMusicData, NULL);
	return TRUE;
}

SOUND_REF
LoadSoundInstance (RESOURCE res)
{
	void *h = res_GetResource (res);
	if (h)
		res_DetachResource (res);
	return (SOUND_REF) h;
}

MUSIC_REF
LoadMusicInstance (RESOURCE res)
{
	void *h = res_GetResource (res);
	if (h)
		res_DetachResource (res);
	return (MUSIC_REF) h;
}

SOUND_REF LoadSoundFile (const char *p) { (void) p; return NULL; }
/* the slideshows' MUSIC opcode (intro.c: the intro, the endings) loads by
 * content path; the PC's LoadMusicFile tells autoplay nothing either */
MUSIC_REF
LoadMusicFile (const char *p)
{
	TFB_SoundSample **h;
	TFB_SoundSample *s;
	long tune = p ? asnd_tune_find (p) : 0;
	if (!tune)
	{
		log_add (log_Info, "sound: no tune %s in the sound pack", p ? p : "?");
		return NULL;
	}
	h = HMalloc (sizeof *h);
	s = calloc (1, sizeof *s);
	if (!h || !s)
	{
		HFree (h);
		free (s);
		return NULL;
	}
	s->tune = tune;
	*h = s;
	return (MUSIC_REF) h;
}
BOOLEAN DestroySound (SOUND_REF r) { return _ReleaseSoundBankData (r); }
BOOLEAN DestroyMusic (MUSIC_REF r) { return _ReleaseMusicData (r); }

SOUNDPTR
GetSoundAddress (SOUND sound)
{
	STRINGPTR p = GetStringAddress (sound);
	return p;
}

/* ------------------------------------------------------------ playback */
#define NUM_CH 8
static struct { TFB_SoundSample *s; void *pos_obj; unsigned char prio; } ch[NUM_CH];

void
PlayChannel (COUNT channel, SOUND snd, SoundPosition pos,
		void *positional_object, unsigned char priority)
{
	TFB_SoundSample **t;
	if (channel >= NUM_CH)
		return;
	t = GetSoundAddress (snd);
	if (!t || !*t)
		return;
	{	/* (stage 59) FXFLIP.TST: Positional Sound Effects flipped every
		 * 7th effect, with others playing (David's crash in Setup) */
		static signed char flip = -1;
		static unsigned flip_n;
		if (flip < 0)
		{
			extern int atari_test_flag (const char *name);
			flip = atari_test_flag ("FXFLIP.TST") != 0;
		}
		if (flip && ++flip_n % 7 == 0)
		{
			optStereoSFX = !optStereoSFX;
			levels ();
		}
	}
	if ((*t)->fmt != asnd_fx_fmt ())
	{	/* (stage 59) never mix data of the other format */
		if (fx_fmt_n++ < 20)
			log_add (log_Warning, "sound: effect %s not played: its data is"
					" in format %d, the mixer's %d", (*t)->path ? (*t)->path
					: "?", (*t)->fmt, asnd_fx_fmt ());
		return;
	}
	if (!(*t)->bad && (*t)->sum != fx_sum (*t))
	{
		(*t)->bad = 1;
		if (fx_bad_n++ < 20)
			log_add (log_Warning, "sound: effect %s (%lu bytes at %p) changed"
					" in memory since it was loaded", (*t)->path ? (*t)->path
					: "?", (*t)->length, (void *) (*t)->data);
	}
	ch[channel].s = *t;
	ch[channel].pos_obj = positional_object;
	ch[channel].prio = priority;
	asnd_play (channel, (*t)->data, (*t)->length, (*t)->rate);
	if (optStereoSFX && pos.positional)
		asnd_pan (channel, pos.x);
}

void StopChannel (COUNT c, BYTE p) { (void) p; if (c < NUM_CH) { asnd_stop (c); ch[c].s = NULL; } }
/* scripted play (autoplay vtime): effects end at once, as on the oracle
 * (whose audio thread runs on real time) */
BOOLEAN ChannelPlaying (COUNT c) { return !autoplay_vtime && c < NUM_CH && asnd_playing (c); }
void *GetPositionalObject (COUNT c) { return c < NUM_CH ? ch[c].pos_obj : NULL; }
void SetPositionalObject (COUNT c, void *o) { if (c < NUM_CH) ch[c].pos_obj = o; }
void UpdateSoundPosition (COUNT c, SoundPosition p) { asnd_pan (c, p.positional ? p.x : 0); }
void SetChannelVolume (COUNT c, COUNT v, BYTE p) { (void) p; if (c < NUM_CH) asnd_volume (c, v); }
void StopSound (void) { int i; for (i = 0; i < NUM_CH; i++) StopChannel (i, 0); }
BOOLEAN SoundPlaying (void) { int i; if (autoplay_vtime) return FALSE; for (i = 0; i < NUM_CH; i++) if (asnd_playing (i)) return TRUE; return FALSE; }
void WaitForSoundEnd (COUNT c)
{
	extern void atari_pump (void);
	int guard = 0;
	while ((c == TFBSOUND_WAIT_ALL ? SoundPlaying () : ChannelPlaying (c))
			&& guard++ < 2000)
		atari_pump ();
}
void SetSFXVolume (float v) { (void) v; }
void SetSpeechVolume (float v) { (void) v; levels (); }

/* ------------------------------------------------------------ music */
static TFB_SoundSample *cur_music;

void
PLRPlaySong (MUSIC_REF m, BOOLEAN cont, BYTE prio)
{
	(void) prio;
	if (!m || !*m)
		return;
	cur_music = *m;
	asnd_music_play (NULL, (unsigned long) (*m)->tune, cont);
	autoplay_music_play (m, cont);
}
/* (stage 87) m will be played soon: its module read meanwhile */
void
atari_music_ahead (MUSIC_REF m)
{
	extern void asnd_music_ahead (unsigned long);
	if (m && *m)
		asnd_music_ahead ((unsigned long) (*m)->tune);
}
/* (MUSIC_REF)~0 means "whatever is playing" in UQM */
#define ANY_MUSIC(m) (!(m) || (m) == (MUSIC_REF) ~0)
void PLRStop (MUSIC_REF m) { if (ANY_MUSIC (m) || (*m == cur_music)) { asnd_music_stop (); cur_music = NULL; autoplay_music_stop (); } }
BOOLEAN PLRPlaying (MUSIC_REF m) { return cur_music && (ANY_MUSIC (m) || *m == cur_music) && autoplay_music_playing (m, asnd_music_playing ()); }
void PLRSeek (MUSIC_REF m, DWORD pos) { (void) m; (void) pos; }
void PLRPause (MUSIC_REF m) { (void) m; asnd_music_pause (1); }
void PLRResume (MUSIC_REF m) { (void) m; asnd_music_pause (0); }
int afade_on;	/* see FadeMusic */
static int fade_from, fade_to;
static TimeCount fade_start, fade_len;

void
SetMusicVolume (COUNT v)
{
	afade_on = 0;	/* a volume set now ends a fade (afade_poll restores it) */
	/* NORMAL_VOLUME at the option's 100 % is the pack's full level (the
	 * option's own part may be done by the LMC1992, see levels) */
	long g;
	levels ();
	g = (long) v * mus_gain / NORMAL_VOLUME;
	musicVolume = v;
	asnd_music_volume (g > 256 ? 256 : (int) g);
}
/* Music fades as on the PC (libs/sound/sound.c FadeMusic): the volume moves
 * from where it is to end_vol over t, stepped by afade_poll (atari_pump),
 * and the caller gets the same end time to wait for. (Until stage 14 the
 * volume was set at once and "now" returned: every wait for a fade - the
 * comm's 3 s replay window, fades to black - was cut short; the autoplay
 * oracle found it.) */

DWORD
FadeMusic (BYTE end_vol, SIZE t)
{
	extern volatile int QuitPosted;
	if (QuitPosted || t <= 0)
	{
		afade_on = 0;
		SetMusicVolume (end_vol);
		return GetTimeCounter ();
	}
	afade_on = 1;
	fade_from = musicVolume;
	fade_to = end_vol;
	fade_start = GetTimeCounter ();
	fade_len = t;
	return fade_start + t + 1;
}

void
afade_poll (void)
{
	TimeCount e;
	int v;
	if (!afade_on)
		return;
	e = GetTimeCounter () - fade_start;
	if (e >= fade_len)
	{
		afade_on = 0;
		v = fade_to;
	}
	else
		v = fade_from + (fade_to - fade_from) * (long) e / (long) fade_len;
	if (v != musicVolume)
	{
		int keep = afade_on;
		SetMusicVolume (v);
		afade_on = keep;
	}
}
void snd_PlaySpeech (MUSIC_REF r) { (void) r; }
void snd_StopSpeech (void) { }

void asnd_music_stop_if (TFB_SoundSample *s) { if (s == cur_music) PLRStop (NULL); }

/* (stage 18) oscilloscope in comm: the speech kernel's next samples,
 * scaled as stream.c's GraphForegroundStream does (the same AGC, in the
 * 8-bit samples' terms: s = byte << 8). Without speech: no data (the PC
 * would show the music's wave). */
extern int asnd_spk_scope (signed char *out, int n, int step);
extern unsigned long asnd_spk_rate (void);
BOOLEAN GraphForegroundStream (uint8 *data, sint32 width, sint32 height,
		bool wantSpeech)
{
#define DEF_PAGE_MAX    28000
#define AGC_PAGE_COUNT  16
#define AGC_FRAME_COUNT 8
#define VAD_MIN_ENERGY  100
	static int page_sum = DEF_PAGE_MAX * AGC_PAGE_COUNT;
	static int pages[AGC_PAGE_COUNT] =
	{
		DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX,
		DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX,
		DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX,
		DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX, DEF_PAGE_MAX,
	};
	static int page_head, frame_sum, frames, avg_amp = DEF_PAGE_MAX;
	static unsigned char tab[256];
	static int tab_scale, tab_h;
	static unsigned short sq[129];
	signed char buf[128];
	int step, scale, max_a = 0, i, half = height >> 1;
	long energy = 0;
	if (!wantSpeech || width <= 0 || width > (sint32) sizeof buf)
		return FALSE;
	step = (int) (asnd_spk_rate () / 11025);
	if (step < 1)
		step = 1;
	if (!asnd_spk_scope (buf, width, step))
		return FALSE;
	scale = avg_amp / ((height >> 1) >> 1);
	if (scale < 1)
		scale = 1;
	if (scale != tab_scale || height != tab_h)
	{	/* a byte's row for this scale: the AGC moves it every 8 speech
		 * updates at most (was a divide a sample). (stage 77) Not 256
		 * divides either (~60k cycles each time, ~20 times a minute of
		 * speech): b * 256 / scale for b = 1..128 by its quotient and
		 * remainder stepped (256 = dq * scale + dr), and a negative byte
		 * the positive's quotient negated (divs truncates toward zero) -
		 * the same row */
		int b, q = 0, r = 0, dq = 256 / scale, dr = 256 % scale, v;
		tab[0] = half > height - 1 ? height - 1 : half;
		for (b = 1; b <= 128; b++)
		{
			q += dq;
			r += dr;
			if (r >= scale)
			{
				r -= scale;
				q++;
			}
			if (b < 128)
			{
				v = q + half;
				tab[b] = v < 0 ? 0 : v > height - 1 ? height - 1 : v;
			}
			v = half - q;
			tab[(256 - b) & 255] = v < 0 ? 0 : v > height - 1 ? height - 1 : v;
		}
		tab_scale = scale;
		tab_h = height;
	}
	if (!sq[1])
		for (i = 0; i < 128; i++)
			sq[i] = i * i;
	{	/* (stage 77) the samples: their row, energy and peak (the C loop
		 * was ~120 cycles a sample) */
		const signed char *p = buf;
		unsigned char *o = (unsigned char *) data;
		long e = 0;
		short mx = 0, n = (short) width - 1;
		__asm__ volatile (
			"	moveq	#0,%%d0\n"
			"1:	move.b	(%[p])+,%%d0\n"	/* the byte, unsigned */
			"	move.b	0(%[tab],%%d0.w),(%[o])+\n"
			"	move.b	%%d0,%%d1\n"
			"	ext.w	%%d1\n"
			"	bpl.s	2f\n"
			"	neg.w	%%d1\n"		/* |b| (-128: 128) */
			"2:	cmp.w	%[mx],%%d1\n"
			"	ble.s	3f\n"
			"	move.w	%%d1,%[mx]\n"
			"3:	add.w	%%d1,%%d1\n"
			"	moveq	#0,%%d2\n"
			"	move.w	0(%[sq],%%d1.w),%%d2\n"
			"	add.l	%%d2,%[e]\n"
			"	dbf	%[n],1b\n"
			: [p] "+a" (p), [o] "+a" (o), [e] "+d" (e), [mx] "+d" (mx),
			  [n] "+d" (n)
			: [tab] "a" (tab), [sq] "a" (sq)
			: "d0", "d1", "d2", "cc", "memory");
		energy = e;
		max_a = mx;
	}
	max_a <<= 8;
	energy /= width;
	if (energy > VAD_MIN_ENERGY)
	{
		frame_sum += max_a;
		if (++frames == AGC_FRAME_COUNT)
		{
			frame_sum /= AGC_FRAME_COUNT;
			page_sum -= pages[page_head];
			page_sum += frame_sum;
			pages[page_head] = frame_sum;
			page_head = (page_head + 1) % AGC_PAGE_COUNT;
			frame_sum = 0;
			frames = 0;
			avg_amp = page_sum / AGC_PAGE_COUNT;
		}
	}
	return TRUE;
}

/* test (VOLCHK.TST, battle start): effects volume 50 % and back to 100 %
 * must give every loaded effect back byte for byte */
void
asnd_vol_check (void)
{
	TFB_SoundSample *s;
	unsigned long sum0 = 0, sum1 = 0, mid = 0, n = 0, nb = 0;
	float keep = sfxVolumeScale;
	for (s = fx_list; s; s = s->next, n++)
	{
		unsigned long i;
		for (i = 0; i < s->length; i++)
			sum0 = sum0 * 31 + (unsigned char) s->data[i];
		nb += s->length;
	}
	sfxVolumeScale = keep * 0.5f;
	levels ();
	for (s = fx_list; s; s = s->next)
	{
		unsigned long i;
		for (i = 0; i < s->length; i++)
			mid = mid * 31 + (unsigned char) s->data[i];
	}
	sfxVolumeScale = keep;
	levels ();
	for (s = fx_list; s; s = s->next)
	{
		unsigned long i;
		for (i = 0; i < s->length; i++)
			sum1 = sum1 * 31 + (unsigned char) s->data[i];
	}
	log_add (log_Info, "sound: volume check, %lu effects (%lu bytes): %s"
			" (at 50 %%: %s)", n, nb, sum0 == sum1 ? "same" : "DIFFERENT",
			mid != sum0 ? "changed" : "UNCHANGED");
}

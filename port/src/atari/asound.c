/* asound.c - UQM sound API on the Atari STE.
 *
 * Stage 1: resources load for real (sound banks -> 8-bit signed PCM in
 * RAM, music -> raw MOD bytes) so the game logic sees valid handles;
 * playback goes through asnd_* hooks that the DMA-sound kernel fills in.
 */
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
};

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
	unsigned char *f = auio_load (contentDir, path, &size), *p, *end;
	TFB_SoundSample *s;
	unsigned bits = 8, chans = 1;
	unsigned long rate = 11025;
	if (!f)
	{
		log_add (log_Warning, "sound: can't load %s", path);
		return NULL;
	}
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
		return s;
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
MUSIC_REF LoadMusicFile (const char *p) { (void) p; return NULL; }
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
	(void) pos;
	if (channel >= NUM_CH)
		return;
	t = GetSoundAddress (snd);
	if (!t || !*t)
		return;
	ch[channel].s = *t;
	ch[channel].pos_obj = positional_object;
	ch[channel].prio = priority;
	asnd_play (channel, (*t)->data, (*t)->length, (*t)->rate);
}

void StopChannel (COUNT c, BYTE p) { (void) p; if (c < NUM_CH) { asnd_stop (c); ch[c].s = NULL; } }
BOOLEAN ChannelPlaying (COUNT c) { return c < NUM_CH && asnd_playing (c); }
void *GetPositionalObject (COUNT c) { return c < NUM_CH ? ch[c].pos_obj : NULL; }
void SetPositionalObject (COUNT c, void *o) { if (c < NUM_CH) ch[c].pos_obj = o; }
void UpdateSoundPosition (COUNT c, SoundPosition p) { (void) c; (void) p; }
void SetChannelVolume (COUNT c, COUNT v, BYTE p) { (void) p; if (c < NUM_CH) asnd_volume (c, v); }
void StopSound (void) { int i; for (i = 0; i < NUM_CH; i++) StopChannel (i, 0); }
BOOLEAN SoundPlaying (void) { int i; for (i = 0; i < NUM_CH; i++) if (asnd_playing (i)) return TRUE; return FALSE; }
void WaitForSoundEnd (COUNT c)
{
	extern void atari_pump (void);
	int guard = 0;
	while ((c == TFBSOUND_WAIT_ALL ? SoundPlaying () : ChannelPlaying (c))
			&& guard++ < 2000)
		atari_pump ();
}
void SetSFXVolume (float v) { (void) v; }
void SetSpeechVolume (float v) { (void) v; }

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
}
/* (MUSIC_REF)~0 means "whatever is playing" in UQM */
#define ANY_MUSIC(m) (!(m) || (m) == (MUSIC_REF) ~0)
void PLRStop (MUSIC_REF m) { if (ANY_MUSIC (m) || (*m == cur_music)) { asnd_music_stop (); cur_music = NULL; } }
BOOLEAN PLRPlaying (MUSIC_REF m) { return cur_music && (ANY_MUSIC (m) || *m == cur_music) && asnd_music_playing (); }
void PLRSeek (MUSIC_REF m, DWORD pos) { (void) m; (void) pos; }
void PLRPause (MUSIC_REF m) { (void) m; asnd_music_pause (1); }
void PLRResume (MUSIC_REF m) { (void) m; asnd_music_pause (0); }
void
SetMusicVolume (COUNT v)
{
	/* NORMAL_VOLUME at the option's 100 % is the pack's full level */
	long g = (long) v * (long) (musicVolumeScale * 256.0f) / NORMAL_VOLUME;
	musicVolume = v;
	asnd_music_volume (g > 256 ? 256 : (int) g);
}
DWORD FadeMusic (BYTE end_vol, SIZE t) { (void) t; SetMusicVolume (end_vol); return GetTimeCounter (); }
void snd_PlaySpeech (MUSIC_REF r) { (void) r; }
void snd_StopSpeech (void) { }

void asnd_music_stop_if (TFB_SoundSample *s) { if (s == cur_music) PLRStop (NULL); }

/* oscilloscope in comm: no data */
BOOLEAN GraphForegroundStream (uint8 *data, sint32 width, sint32 height,
		bool wantSpeech)
{
	(void) data; (void) width; (void) height; (void) wantSpeech;
	return FALSE;
}

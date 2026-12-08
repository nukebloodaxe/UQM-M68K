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
/* aoptions.inc - Atari versions of the directory set-up in options.c
 * (included from options.c inside #ifdef __ATARI__).
 *
 * Game folder layout:  UQM.PRG  UQM.PAK  UQM.CFG  SAVE\  TEAMS\
 */
#include <mint/osbind.h>

void
prepareContentDir (const char *contentDirName, const char *addonDirName,
		const char *execFile)
{
	(void) contentDirName; (void) addonDirName; (void) execFile;
	if (auio_pack_open ("UQM.PAK") != 0)
	{
		log_add (log_Fatal, "Fatal error: Could not open UQM.PAK.");
		exit (EXIT_FAILURE);
	}
	strcpy (baseContentPath, "UQM.PAK");
	contentDir = uio_openDir (repository, "/", 0);
}

void
prepareConfigDir (const char *configDirName)
{
	(void) configDirName;
	configDir = uio_openDir (repository, "@host", 0);
}

void
prepareSaveDir (void)
{
	/* (stage 55) a missing folder made (an archive tool may drop empty
	 * folders): saves would fail; an existing one gives an error, ignored */
	(void) Dcreate ("SAVE");
	saveDir = uio_openDirRelative (configDir, "save", 0);
}

void
prepareMeleeDir (void)
{
	(void) Dcreate ("TEAMS");	/* (stage 55) as SAVE */
	meleeDir = uio_openDirRelative (configDir, "teams", 0);
}

int
loadIndices (uio_DirHandle *dir)
{
	uio_DirList *indices;
	int numLoaded = 0;
	int i;

	indices = uio_getDirList (dir, "", "\\.[rR][mM][pP]$",
			match_MATCH_REGEX);
	if (indices != NULL)
	{
		for (i = 0; i < indices->numNames; i++)
		{
			log_add (log_Debug, "Loading resource index '%s'",
					indices->names[i]);
			LoadResourceIndex (dir, indices->names[i], NULL);
			numLoaded++;
		}
	}
	uio_DirList_free (indices);
	return numLoaded;
}

/* An addon's small files (.rmp index, texts) are in UQM.PAK under
 * addons/<name>/ (tools/mkpack.py with the addon's zip); what it plays
 * is in a sound pack: 3domusic needs MUSIC3DO.PAK (tools/mkmusic.py).
 * Without that pack the addon is not loaded, so the PC music plays. */
BOOLEAN
loadAddon (const char *addon)
{
	extern int asnd_addon_ok (const char *addon);
	uio_DirHandle *d;
	char path[64];
	int n;
	if (!asnd_addon_ok (addon))
	{
		log_add (log_Info, "addon '%s': not available on the STE (or its"
				" sound pack is missing)", addon);
		return FALSE;
	}
	snprintf (path, sizeof path, "addons/%s", addon);
	d = uio_openDirRelative (contentDir, path, 0);
	if (!d)
	{
		log_add (log_Info, "addon '%s': not in UQM.PAK", addon);
		return FALSE;
	}
	n = loadIndices (d);
	uio_closeDir (d);
	log_add (log_Info, "addon '%s': %d index file(s)", addon, n);
	return n > 0;
}

void
prepareShadowAddons (const char **addons)
{
	(void) addons;
}

void
prepareAddons (const char **addons)
{
	(void) addons;
}

void
unprepareAllDirs (void)
{
	if (saveDir) { uio_closeDir (saveDir); saveDir = 0; }
	if (meleeDir) { uio_closeDir (meleeDir); meleeDir = 0; }
	if (contentDir) { uio_closeDir (contentDir); contentDir = 0; }
	if (configDir) { uio_closeDir (configDir); configDir = 0; }
}

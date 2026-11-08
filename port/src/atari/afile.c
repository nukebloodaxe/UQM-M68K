/* afile.c - libs/file replacements (paths are fixed on TOS) */
#include <string.h>
#include <stdio.h>
#include <mint/osbind.h>
#include "libs/file.h"
#include "libs/uio.h"

int
expandPath (char *dest, size_t len, const char *src, int what)
{
	(void) what;
	strncpy (dest, src, len);
	if (len)
		dest[len - 1] = 0;
	return 0;
}

int mkdirhier (const char *path) { if (path && *path) Dcreate (path); return 0; }

bool
fileExists (const char *name)
{
	FILE *f = fopen (name, "rb");
	if (f)
		fclose (f);
	return f != NULL;
}

bool
fileExists2 (uio_DirHandle *dir, const char *fileName)
{
	struct stat st;
	return uio_stat (dir, fileName, &st) == 0;
}

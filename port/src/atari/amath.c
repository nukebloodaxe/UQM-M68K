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
/* amath.c - small libm for the 68000 build (soft-float doubles).
 * Only used off the hot paths (planet generation, options, gamma). */
#include <math.h>

double fabs (double x) { return x < 0 ? -x : x; }

double
floor (double x)
{
	double t;
	if (x >= 2147483647.0 || x <= -2147483647.0)
		return x;
	t = (double) (long) x;
	return (t > x) ? t - 1.0 : t;
}

double ceil (double x) { double f = floor (x); return f == x ? f : f + 1.0; }

double
fmod (double x, double y)
{
	double q;
	if (y == 0.0)
		return 0.0;
	q = x / y;
	q = q < 0 ? -floor (-q) : floor (q);
	return x - q * y;
}

double
sqrt (double x)
{
	double g;
	int i;
	if (x <= 0.0)
		return 0.0;
	g = x > 1.0 ? x / 2.0 : 1.0;
	for (i = 0; i < 20; i++)
	{
		double n = 0.5 * (g + x / g);
		if (n == g)
			break;
		g = n;
	}
	return g;
}
float sqrtf (float x) { return (float) sqrt (x); }

static double
reduce (double x)
{
	const double twopi = 6.283185307179586;
	x = fmod (x, twopi);
	if (x > M_PI) x -= twopi;
	if (x < -M_PI) x += twopi;
	return x;
}

double
sin (double x)
{
	double x2, t, s;
	int i;
	x = reduce (x);
	x2 = x * x;
	t = x;
	s = x;
	for (i = 1; i < 10; i++)
	{
		t = -t * x2 / ((2 * i) * (2 * i + 1));
		s += t;
	}
	return s;
}

double cos (double x) { return sin (x + 1.5707963267948966); }
void sincos (double x, double *s, double *c) { *s = sin (x); *c = cos (x); }

double
atan (double x)
{
	/* range reduce to |x| <= 0.4142 then series */
	int neg = x < 0, inv = 0, k = 0;
	double r = 0, x2, t, s;
	int i;
	if (neg) x = -x;
	if (x > 1.0) { x = 1.0 / x; inv = 1; }
	while (x > 0.4142 && k < 4)
	{	/* atan(x) = atan(c) + atan((x-c)/(1+xc)), c = 0.5 */
		x = (x - 0.5) / (1.0 + 0.5 * x);
		r += 0.4636476090008061;
		k++;
	}
	x2 = x * x; t = x; s = x;
	for (i = 1; i < 12; i++)
	{
		t = -t * x2;
		s += t / (2 * i + 1);
	}
	r += s;
	if (inv) r = 1.5707963267948966 - r;
	return neg ? -r : r;
}

double
atan2 (double y, double x)
{
	if (x > 0) return atan (y / x);
	if (x < 0) return y >= 0 ? atan (y / x) + M_PI : atan (y / x) - M_PI;
	return y > 0 ? M_PI / 2 : (y < 0 ? -M_PI / 2 : 0);
}

double acos (double x) { return atan2 (sqrt (1.0 - x * x), x); }

double
exp (double x)
{
	double s = 1.0, t = 1.0;
	int i, n = 0;
	while (x > 1.0) { x -= 1.0; n++; }
	while (x < -1.0) { x += 1.0; n--; }
	for (i = 1; i < 20; i++) { t *= x / i; s += t; }
	while (n > 0) { s *= 2.718281828459045; n--; }
	while (n < 0) { s /= 2.718281828459045; n++; }
	return s;
}

double
log (double x)
{
	double y, y2, t, s = 0;
	int i, e = 0;
	if (x <= 0) return -1e300;
	while (x > 2.0) { x /= 2.718281828459045; e++; }
	while (x < 0.5) { x *= 2.718281828459045; e--; }
	y = (x - 1) / (x + 1); y2 = y * y; t = y;
	for (i = 0; i < 30; i++) { s += t / (2 * i + 1); t *= y2; }
	return 2 * s + e;
}

double pow (double x, double y) { return x <= 0 ? 0 : exp (y * log (x)); }

/* strtod without long double (libcmini's goes through strtold) */
#include <ctype.h>
double
strtod (const char *s, char **end)
{
	double v = 0, scale = 1;
	int neg = 0, e = 0, eneg = 0, any = 0;
	const char *p = s;
	while (isspace ((unsigned char) *p)) p++;
	if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
	while (isdigit ((unsigned char) *p)) { v = v * 10 + (*p++ - '0'); any = 1; }
	if (*p == '.')
	{
		p++;
		while (isdigit ((unsigned char) *p)) { scale /= 10; v += (*p++ - '0') * scale; any = 1; }
	}
	if (any && (*p == 'e' || *p == 'E'))
	{
		const char *q = p + 1;
		if (*q == '-') { eneg = 1; q++; } else if (*q == '+') q++;
		if (isdigit ((unsigned char) *q))
		{
			while (isdigit ((unsigned char) *q)) e = e * 10 + (*q++ - '0');
			p = q;
			while (e--) v = eneg ? v / 10 : v * 10;
		}
	}
	if (end) *end = (char *) (any ? p : s);
	return neg ? -v : v;
}
double atof (const char *s) { return strtod (s, 0); }

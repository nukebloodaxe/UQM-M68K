/* fpconv.c - soft-float conversions and 64-bit helpers missing from lb1sf68.S
   (68000, no FPU). Bit-level only: no float operators inside. */
typedef unsigned long u32; typedef long s32;
typedef unsigned long long u64; typedef long long s64;
typedef union { double d; struct { u32 hi, lo; } w; u64 u; } D;
typedef union { float f; u32 u; } F;

double __floatsidf(s32 i) {
  D r; u32 m; int e = 1023 + 31, s = 0;
  if (!i) { r.u = 0; return r.d; }
  if (i < 0) { s = 1; m = (u32)(-(i + 1)) + 1; } else m = i;
  while (!(m & 0x80000000UL)) { m <<= 1; e--; }
  m <<= 1; /* drop implicit bit */
  r.w.hi = ((u32)s << 31) | ((u32)e << 20) | (m >> 12);
  r.w.lo = m << 20;
  return r.d;
}
double __floatunsidf(u32 m) {
  D r; int e = 1023 + 31;
  if (!m) { r.u = 0; return r.d; }
  while (!(m & 0x80000000UL)) { m <<= 1; e--; }
  m <<= 1;
  r.w.hi = ((u32)e << 20) | (m >> 12); r.w.lo = m << 20; return r.d;
}
s32 __fixdfsi(double x) {
  D v; int e, s; u64 m; v.d = x;
  s = v.w.hi >> 31; e = (int)((v.w.hi >> 20) & 0x7ff) - 1023;
  if (e < 0) return 0;
  if (e > 30) return s ? (s32)0x80000000UL : 0x7fffffffL;
  m = (v.u & 0xfffffffffffffULL) | 0x10000000000000ULL;
  m >>= (52 - e);
  return s ? -(s32)m : (s32)m;
}
u32 __fixunsdfsi(double x) {
  D v; int e; u64 m; v.d = x;
  if (v.w.hi >> 31) return 0;
  e = (int)((v.w.hi >> 20) & 0x7ff) - 1023;
  if (e < 0) return 0; if (e > 31) return 0xffffffffUL;
  m = (v.u & 0xfffffffffffffULL) | 0x10000000000000ULL;
  return (u32)(m >> (52 - e));
}
double __extendsfdf2(float f) {
  F a; D r; u32 e, m, s; a.f = f;
  s = a.u >> 31; e = (a.u >> 23) & 0xff; m = a.u & 0x7fffff;
  if (e == 0) { r.u = (u64)s << 63; return r.d; }          /* zero/denormal -> 0 */
  if (e == 255) e = 2047 - 1023 + 127;                       /* inf/nan */
  r.w.hi = (s << 31) | ((e - 127 + 1023) << 20) | (m >> 3);
  r.w.lo = m << 29; return r.d;
}
float __truncdfsf2(double x) {
  D v; F r; s32 e; u32 s, m; v.d = x;
  s = v.w.hi >> 31; e = (s32)((v.w.hi >> 20) & 0x7ff) - 1023 + 127;
  m = ((v.w.hi & 0xfffff) << 3) | (v.w.lo >> 29);
  if (e <= 0) { r.u = s << 31; return r.f; }
  if (e >= 255) { r.u = (s << 31) | 0x7f800000UL; return r.f; }
  r.u = (s << 31) | ((u32)e << 23) | m; return r.f;
}
float __floatsisf(s32 i) { return __truncdfsf2(__floatsidf(i)); }
s32 __fixsfsi(float f) { return __fixdfsi(__extendsfdf2(f)); }

/* 64-bit integer helpers (shift-subtract; not hot) */
u64 __udivmoddi4(u64 n, u64 d, u64 *rem) {
  u64 q = 0; int i;
  if (!d) { if (rem) *rem = 0; return 0; }
  for (i = 63; i >= 0; i--) {
    if ((n >> i) >= d) { n -= d << i; q |= 1ULL << i; }
  }
  if (rem) *rem = n; return q;
}
u64 __udivdi3(u64 n, u64 d) { return __udivmoddi4(n, d, 0); }
u64 __umoddi3(u64 n, u64 d) { u64 r; __udivmoddi4(n, d, &r); return r; }
s64 __divdi3(s64 a, s64 b) { int s = 0; u64 q; if (a < 0) { a = -a; s ^= 1; } if (b < 0) { b = -b; s ^= 1; } q = __udivmoddi4(a, b, 0); return s ? -(s64)q : (s64)q; }
s64 __moddi3(s64 a, s64 b) { int s = a < 0; u64 r; if (a < 0) a = -a; if (b < 0) b = -b; __udivmoddi4(a, b, &r); return s ? -(s64)r : (s64)r; }
float __floatunsisf(u32 i) { return __truncdfsf2(__floatunsidf(i)); }
u32 __fixunssfsi(float f) { return __fixunsdfsi(__extendsfdf2(f)); }
/* long double is never used for real: sscanf's %Lf path only */
long double __extenddfxf2(double d) { long double r; __builtin_memset(&r,0,sizeof r); (void)d; return r; }

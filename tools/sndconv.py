# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""sndconv.py - shared audio conversion for the Atari STE pack tools.

Everything the STE plays is 8-bit signed at the DMA rate (12517 or 6258
Hz), mono or (music only) interleaved stereo, prepared here on the host:
  * music: MODs rendered by libopenmpt at 8x the DMA rate, low-passed and
    decimated (no aliasing: the "tinny" real-time mixer sound is gone),
    peak MUSIC_PEAK, TPDF dither;
  * 3DO music (.ogg): decoded, resampled, same levels as the MODs;
  * effects: WAVs resampled to the DMA rate, peak SFX_PEAK, always mono
    (the stereo kernel places them, see asnd.s).
Mix budget on the STE (port/src/atari/asnd.s): music is signed with
|m| <= 58; an effect is stored unsigned as s + 34, |s| <= 34. Music and two
effects then mix four samples at a time with long adds that cannot carry
from one byte into the next; a third effect is added with saturation.
"""
import ctypes, io, wave
import numpy as np
from scipy import signal

MUSIC_PEAK = 58
SFX_PEAK = 34
OVERSAMPLE = 8

_lib = None


def _openmpt():
    global _lib
    if _lib is None:
        _lib = ctypes.CDLL('libopenmpt.so.0')
        _lib.openmpt_module_create_from_memory2.restype = ctypes.c_void_p
        _lib.openmpt_module_create_from_memory2.argtypes = [
            ctypes.c_void_p, ctypes.c_size_t] + [ctypes.c_void_p] * 9
        _lib.openmpt_module_read_float_mono.argtypes = [
            ctypes.c_void_p, ctypes.c_int32, ctypes.c_size_t, ctypes.c_void_p]
        _lib.openmpt_module_read_float_mono.restype = ctypes.c_size_t
        _lib.openmpt_module_read_interleaved_float_stereo.argtypes = [
            ctypes.c_void_p, ctypes.c_int32, ctypes.c_size_t, ctypes.c_void_p]
        _lib.openmpt_module_read_interleaved_float_stereo.restype = ctypes.c_size_t
        _lib.openmpt_module_set_repeat_count.argtypes = [ctypes.c_void_p, ctypes.c_int32]
        _lib.openmpt_module_destroy.argtypes = [ctypes.c_void_p]
        _lib.openmpt_module_set_render_param.argtypes = [
            ctypes.c_void_p, ctypes.c_int, ctypes.c_int32]
    return _lib


def render_mod(data, hz, repeat, stereo=False, sep=100):
    """float render, shape (n,) or (n, 2); repeat = 0: once through, 1:
    twice; sep = stereo separation in percent (libopenmpt: 100 = the MOD's
    own hard Amiga panning)"""
    lib = _openmpt()
    m = lib.openmpt_module_create_from_memory2(data, len(data), *([None] * 9))
    if not m:
        raise ValueError('libopenmpt cannot load the module')
    lib.openmpt_module_set_repeat_count(m, repeat)
    if stereo:
        lib.openmpt_module_set_render_param(m, 2, sep)  # STEREOSEPARATION
    out = []
    k = 2 if stereo else 1
    buf = (ctypes.c_float * (16384 * k))()
    total = 0
    while True:
        if stereo:
            n = lib.openmpt_module_read_interleaved_float_stereo(m, hz, 16384, buf)
        else:
            n = lib.openmpt_module_read_float_mono(m, hz, 16384, buf)
        if n == 0:
            break
        a = np.frombuffer(buf, dtype=np.float32, count=n * k).copy()
        out.append(a.reshape(n, 2) if stereo else a)
        total += n
        if total > hz * 1800:
            raise ValueError('module does not end')
    lib.openmpt_module_destroy(m)
    if not out:
        return np.zeros((0, 2) if stereo else 0, np.float32)
    return np.concatenate(out)


def mono_of(x):
    return x.mean(axis=1) if x.ndim == 2 else x


def decimate(x, q):
    if len(x) == 0:
        return x
    # linear-phase FIR, pass band to 0.42 fs_out, stop band from 0.5
    taps = signal.firwin(24 * q + 1, 0.92 / q, window=('kaiser', 8.0))
    y = signal.resample_poly(x.astype(np.float64), 1, q, window=taps, axis=0)
    return y


def to_s8(x, peak, seed=1, dither=True):
    """float (already scaled so that 1.0 = peak) -> int8 with TPDF dither"""
    y = x * peak
    if dither:
        rng = np.random.default_rng(seed)
        y = y + (rng.random(y.shape) - rng.random(y.shape)) * 0.5
    return np.clip(np.rint(y), -peak, peak).astype(np.int8)


def soft_norm(x, headroom_db=2.0):
    """scale so the peak sits headroom_db above 1.0, then limit smoothly to
    1.0: a little more level for the 8-bit output, rare peaks rounded"""
    p = float(np.max(np.abs(x))) if len(x) else 0.0
    if p < 1e-6:
        return x * 0.0
    g = 10 ** (headroom_db / 20) / p
    y = x * g
    k = 0.7                      # knee
    a = np.abs(y)
    over = a > k
    y2 = y.copy()
    y2[over] = np.sign(y[over]) * (k + (1 - k) * np.tanh((a[over] - k) / (1 - k)))
    return y2 / max(1e-9, float(np.max(np.abs(y2))))


def music(data, rate, stereo=False, sep=100):
    """MOD bytes -> (int8 samples, loop_start, once_end) in frames; samples
    shape (n,) or (n, 2).
    The stream plays [0, total) and then [loop_start, total) for ever; a
    tune played once stops at once_end."""
    hz = rate * OVERSAMPLE
    one = render_mod(data, hz, 0)
    two_m = render_mod(data, hz, 1)
    two = render_mod(data, hz, 1, True, sep) if stereo else two_m
    n1, n2 = len(one), len(two_m)
    L = n2 - n1                           # second pass (loop body)
    if L <= 0:
        raise ValueError('no second pass')
    # The second pass repeats the first, moved by sh samples (a restart
    # position after the top, or none), except while notes from the end
    # still ring over the wrap. Keep the first pass plus that much of the
    # second, and loop back to where the two agree: [sh + t0, n1 + t0).
    # (Found on the mono render; the stereo one has the same timing.)
    sh = n1 - L
    t0 = None
    if 0 <= sh < n1:
        chk = int(L * 0.9)
        d = np.abs(two_m[n1:n1 + chk] - two_m[sh:sh + chk])
        thr = 2e-3 * max(1e-6, float(np.max(np.abs(two_m))))
        bad = np.nonzero(d > thr)[0]
        last = (int(bad[-1]) + 1 if len(bad) else 0) + hz // 20
        if last < L * 0.5:
            t0 = last
    if t0 is not None:
        two = two[:n1 + t0 + hz // 100]
    y = decimate(two, OVERSAMPLE)
    y = soft_norm(y)
    s = to_s8(y, MUSIC_PEAK, seed=len(data))
    once_end = min(len(s), (n1 + OVERSAMPLE - 1) // OVERSAMPLE)
    if t0 is None:
        loop_start = once_end              # (both passes kept)
        total = len(s)
    else:
        total = min(len(s), (n1 + t0) // OVERSAMPLE)
        loop_start = total - (L + OVERSAMPLE // 2) // OVERSAMPLE
        s = s[:total]
    return s, loop_start, once_end


def ogg_music(data, rate, stereo=False):
    """3DO music (.ogg) -> (int8 samples, 0, len): plays whole and loops
    from the start, as UQM does with these tracks"""
    import soundfile
    x, fr = soundfile.read(io.BytesIO(data), dtype='float64', always_2d=True)
    x = x if stereo else x.mean(axis=1)
    if stereo and x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    y = resample(x, fr, rate)
    y = soft_norm(y)
    s = to_s8(y, MUSIC_PEAK, seed=len(data))
    return s, 0, len(s)


def read_wav(data):
    w = wave.open(io.BytesIO(data))
    n, ch, sw, fr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
    raw = w.readframes(n)
    if sw == 1:
        x = (np.frombuffer(raw, np.uint8).astype(np.float64) - 128) / 128
    elif sw == 2:
        x = np.frombuffer(raw, '<i2').astype(np.float64) / 32768
    else:
        raise ValueError('sample width')
    if ch > 1:
        x = x.reshape(-1, ch).mean(axis=1)
    return x, fr


def resample(x, fr, rate):
    if len(x) == 0 or fr == rate:
        return x
    from fractions import Fraction
    f = Fraction(rate, fr).limit_denominator(1000)
    return signal.resample_poly(x, f.numerator, f.denominator,
                                window=('kaiser', 8.0), axis=0)


def sfx(data, rate):
    """WAV bytes -> bytes at the DMA rate: s + SFX_PEAK, |s| <= SFX_PEAK,
    padded to a multiple of 4 with silence"""
    x, fr = read_wav(data)
    y = resample(x, fr, rate)
    y = np.clip(y, -1, 1)
    s = to_s8(y, SFX_PEAK, dither=False).astype(np.int16) + SFX_PEAK
    s = np.concatenate([s, np.full(-len(s) % 4, SFX_PEAK, np.int16)])
    return s.astype(np.uint8)

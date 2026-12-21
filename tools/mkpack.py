#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
"""mkpack.py OUT.PAK content.uqm [more.uqm ...]

Builds the Atari content pack from UQM's content zips:
  * PNG  -> AIMG (8-bit indices + RGB palette + transparent index)
  * WAV  -> ASFX (8-bit signed mono at the DMA rate, env RATE=12517|6258;
            "ASFX" u32 rate u32 length, samples; see sndconv.py)
  * .mod  are left out: the music is pre-rendered into MUSIC.PAK (mkmusic.py)
  * .ogg (3DO music / speech) and other unplayable files are skipped
  * everything else is copied as is (an addon zip - 3domusic, 3dovoice -
    goes under addons/: its .rmp index, texts and timestamps)
Pack layout (big-endian):
  "UQP2" u32 count u32 namesOff u32 namesSize
  count x {u32 hash, u32 offset, u32 size} sorted by hash
  names (NUL separated, for directory listings)
  data
hash = FNV-1a 32 over the lower-case path (no leading '/').
"""
import os, sys, io, struct, zipfile
from PIL import Image

SKIP_EXT = ('.ogg', '.aif', '.duk', '.frm', '.wav.txt', '.mod')


def fnv(s):
    """the pack hash (auio.c phash; "UQP2"): h = h * 33 ^ c from 5381.
    (The name stays: "UQMP" packs used FNV-1a, ~15k cycles a lookup.)"""
    h = 5381
    for c in s.encode('latin-1'):
        h = ((h * 33) ^ c) & 0xffffffff
    return h


def content_names(zf):
    """(info, content path) for every file of a content zip: the base
    content zip's paths as they are; an addon zip (no base/ inside, e.g.
    uqm-0.8.0-3domusic.uqm) is mounted under addons/ as UQM does"""
    infos = [i for i in zf.infolist() if not i.is_dir()]
    base = any(i.filename.lstrip('/').lower().startswith('base/') for i in infos)
    for i in infos:
        low = i.filename.lstrip('/').lower()
        yield i, low if base else 'addons/' + low


def planar16(idx, w, h):
    """b'PLN0' + the picture as STE planar words (pen = index & 15; per row,
    per 16-pixel group, planes 0-3; the pad pixels of the last group 0):
    agfx.c uses it as the picture's planar version (no c2p at run time)"""
    import numpy as np
    a = np.frombuffer(bytes(idx), np.uint8).reshape(h, w) & 15
    wpl = (w + 15) // 16
    pad = np.zeros((h, wpl * 16), np.uint8)
    pad[:, :w] = a
    g = pad.reshape(h, wpl, 16)
    weights = (1 << np.arange(15, -1, -1)).astype(np.uint32)
    out = np.zeros((h, wpl, 4), np.uint32)
    for k in range(4):
        out[:, :, k] = (((g >> k) & 1).astype(np.uint32) * weights).sum(axis=2)
    return b'PLN0' + out.astype('>u2').tobytes()


_DEF_LUT = None


def def_lut():
    """the default palette's 4096-entry LUT (port/src/atari/alut_def.h,
    made by mklut.py): what agfx.c's pen() gives with that palette"""
    global _DEF_LUT
    if _DEF_LUT is None:
        import re
        h = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                              'port', 'src', 'atari', 'alut_def.h')).read()
        body = h[h.index('def_lut[4096]'):]
        _DEF_LUT = [int(v) for v in re.findall(r'\d+', body[body.index('{'):])][:4096]
        assert len(_DEF_LUT) == 4096
    return _DEF_LUT


# battle graphics get their planar version (default palette) in the pack:
# a ship's ~130 images needed ~0.75 s of c2p at its load (stage 10)
PLANAR_DIRS = ('base/ships/', 'base/battle/')
# (stage 21) .ani bundles also for the lander's and the solar system's
# graphics: entering a star system loaded ~330 files one by one (~2 s)
BUNDLE_DIRS = PLANAR_DIRS + ('base/lander/', 'base/nav/')


# (stage 36) the outfit's and the shipyard's pictures, drawn in their own
# palettes (converted at every visit: ~0.5 s each screen)
PLANAR_PAL = {
    'base/ui/outfit-000.png': 'outfit',
    'base/ui/shipyard-000.png': 'shipyard',
    'base/ui/blueprints-022.png': 'shipyard',
}


def planar_wanted(path):
    """the frames a battle converts at load anyway (init.c load_animation:
    ships' big/med/sml, base/battle/); not icons or captain pictures, whose
    planar versions would only take heap (~40 KB at the melee menu)"""
    import re
    p = path.lstrip('/')
    if p.startswith('base/battle/'):
        return True
    # (stage 33) the "entering orbit" panel (242 x 75, drawn once at
    # every orbit entry in the default palette: its c2p was ~0.15 s)
    if p == 'base/nav/orbitenter-000.png' and not os.environ.get('NOORBPLN'):
        return True
    # (stage 36) the starbase's picture (320 x 240, drawn in the default
    # palette through its colormap, which gives the same pens): loaded and
    # converted at every return to the starbase's screen (~0.35 s each)
    if p == 'base/ui/starbase-000.png' and not os.environ.get('NOSBPLN'):
        return True
    # (stage 36) the save / load screen's two pictures (242 x 227, 242 x 138)
    if p in ('base/ui/playmenu-060.png', 'base/ui/playmenu-063.png') \
            and not os.environ.get('NOSBPLN'):
        return True
    # (stage 83) the setup menu's three backgrounds (320 x 240, drawn in
    # the default palette): loaded and converted at every visit to Setup
    # (c2p ~2.4M cycles, over a quarter of its first page's draw)
    if re.match(r'base/ui/setupmenu-00[0-9]\.png$', p) \
            and not os.environ.get('NOSETPLN'):
        return True
    # (stage 50) the flagship in hyperspace (load_ship at every entry to
    # hyperspace: 32 frames, ~0.5 s of c2p each time); NOHSPLN=1: not
    # and the two weapons whose frames have no size in their names (the
    # Umgah's spritz, the VUX's slime: load_animation converts them too)
    if re.match(r'base/ships/(flagship/hyperspace|umgah/spritz|vux/slime)'
                r'-\d+\.png$', p) and not os.environ.get('NOHSPLN'):
        return True
    return p.startswith('base/ships/') and re.search(r'-(big|med|sml)-\d+\.png$', p) is not None


def _alut_def_array(name, n):
    import re
    h = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                          'port', 'src', 'atari', 'alut_def.h')).read()
    body = h[h.index(name + '['):]
    v = [int(x, 0) for x in re.findall(r'0x[0-9a-fA-F]+|\d+', body[body.index('{'):])][:n]
    assert len(v) == n
    return v


# (stage 36) palettes of their own (agfx.c atari_set_outfit_palette,
# atari_set_shipyard_palette): the default one with these pens changed
SCREEN_PALS = {
    'outfit': {13: (0x00, 0x44, 0x66)},
    'shipyard': {11: (0x00, 0x44, 0x66), 15: (0x00, 0x00, 0x66)},
}
FREE_PENS = (7, 8, 10, 11, 13, 15)
_LUTS = {}


def pal_lut(name):
    """the 4096-entry LUT agfx.c makes for a palette whose changed pens are
    among the six free ones (build_lut_free / atari_lut_fill): the nearest
    of the free pens (3/4/2 weights on 4-bit guns, the first best), then
    the fixed pens' nearest (mklut.py def_lut_fix) if better, or as good
    and lower"""
    if name in _LUTS:
        return _LUTS[name]
    defpal = _alut_def_array('def_lut_pal', 48)
    fix = _alut_def_array('def_lut_fix', 4096)
    pal = [tuple(defpal[i * 3:i * 3 + 3]) for i in range(16)]
    for k, c in SCREEN_PALS[name].items():
        assert k in FREE_PENS
        pal[k] = c
    p4 = [(r & 15, g & 15, b & 15) for r, g, b in pal]
    lut = []
    for n in range(4096):
        r, g, b = n >> 8, (n >> 4) & 15, n & 15
        def d(q):
            pr, pg, pb = p4[q]
            return 3 * (r - pr) ** 2 + 4 * (g - pg) ** 2 + 2 * (b - pb) ** 2
        best, bd = 7, d(7)
        for q in FREE_PENS[1:]:
            if d(q) < bd:
                best, bd = q, d(q)
        f = fix[n]
        if d(f) < bd or (d(f) == bd and f < best):
            best = f
        lut.append(best)
    _LUTS[name] = (lut, pal)
    return _LUTS[name]


def planar_pal(idx, w, h, pal, trans, name):
    """(stage 36) b'PLNP' + the palette (16 x r, g, b) + planes + mask, as
    planar_def with pens from that palette's LUT; agfx.c takes it while
    that palette is set"""
    lut, p16 = pal_lut(name)
    body = planar_def(idx, w, h, pal, trans, lut)
    return b'PLNP' + bytes(v for c in p16 for v in c) + body[4:]


def planar_def(idx, w, h, pal, trans, lut=None):
    """b'PLN1' + planes (as planar16) + mask words (1 = opaque), pens from
    the default palette's LUT; agfx.c takes it as the planar cache while
    the default palette is set (PLNCHK.TST compares it with its c2p)"""
    import numpy as np
    if lut is None:
        lut = def_lut()
    ncol = len(pal) // 3
    pens = np.zeros(256, np.uint8)
    for i in range(min(ncol, 256)):
        r, g, b = pal[i * 3:i * 3 + 3]
        pens[i] = lut[((r & 0xf0) << 4) | (g & 0xf0) | (b >> 4)]
    a = np.frombuffer(bytes(idx), np.uint8).reshape(h, w)
    opq = np.ones((h, w), bool) if trans < 0 else (a != trans)
    pa = np.where(opq, pens[a], 0).astype(np.uint8)
    wpl = (w + 15) // 16
    pad = np.zeros((h, wpl * 16), np.uint8)
    pad[:, :w] = pa
    mpad = np.zeros((h, wpl * 16), np.uint8)
    mpad[:, :w] = opq
    weights = (1 << np.arange(15, -1, -1)).astype(np.uint32)
    g = pad.reshape(h, wpl, 16)
    out = np.zeros((h, wpl, 4), np.uint32)
    for k in range(4):
        out[:, :, k] = (((g >> k) & 1).astype(np.uint32) * weights).sum(axis=2)
    m = (mpad.reshape(h, wpl, 16).astype(np.uint32) * weights).sum(axis=2)
    return b'PLN1' + out.astype('>u2').tobytes() + m.astype('>u2').tobytes()


def aimg(data, path):
    im = Image.open(io.BytesIO(data))
    trans = -1
    if path.lstrip('/') in scrpal.SCREEN_PICS:
        # own 16-colour STE palette, dithered; trans -2 marks it (stage 8)
        w, h = im.size
        if os.environ.get('PICBAND', '8') != '0':
            # stage 12: 16 colours per band of PICBAND lines (Timer B
            # splits); the AIMG palette is band 0's, "BND0" after PLN0 =
            # u16 n, per band u16 first line + 16 x r, g, b
            starts, pals, idx = scrpal.screen_pic_bands(im)
            bnd = b'BND0' + struct.pack('>H', len(starts))
            for y0, pal in zip(starts, pals):
                bnd += struct.pack('>H', y0) + bytes(v for c in pal for v in c)
            return (b'AIMG' + struct.pack('>HHhH', w, h, -2, 16) +
                    bytes(v for c in pals[0] for v in c) + idx +
                    planar16(idx, w, h) + bnd)
        pal, idx = scrpal.screen_pic(im)
        return (b'AIMG' + struct.pack('>HHhH', w, h, -2, 16) +
                bytes(v for c in pal for v in c) + idx + planar16(idx, w, h))
    if im.mode == 'P':
        pal = im.getpalette()[:768]
        ncol = len(pal) // 3
        t = im.info.get('transparency')
        if isinstance(t, int):
            trans = t
        elif isinstance(t, (bytes, bytearray)):
            # first fully transparent entry
            for i, a in enumerate(t):
                if a < 128:
                    trans = i
                    break
        idx = im.tobytes()
        ncol = max(ncol, (max(idx) + 1) if idx else 1)
        pal = (pal + [0] * 768)[:ncol * 3]
    else:
        src_mode = im.mode if '.fon/' not in path and '/fonts/' not in path \
            else 'font'
        if im.mode == 'RGB' and '.fon/' in path:
            # a glyph without alpha (all of slides.fon, one glyph each in
            # kohrah, micro, tiny, urquan): coverage = intensity, as UQM's
            # SDL GetFontCharData does ((2r + 4g + b) / 7); was opaque =
            # a solid box per letter (stage 8)
            a = [(2 * r + 4 * g + b) // 7 for r, g, b in im.getdata()]
            rgba = Image.new('RGBA', im.size)
            rgba.putdata([(255, 255, 255, v) for v in a])
            im = rgba
        elif im.mode in ('L', 'LA') and '/fonts/' in path:
            # font glyphs: intensity (or alpha) is coverage, colour white
            g = im.convert('LA')
            a = [max(l if im.mode == 'L' else 0, aa if im.mode == 'LA' else 0)
                 for l, aa in g.getdata()]
            rgba = Image.new('RGBA', im.size)
            rgba.putdata([(255, 255, 255, v) for v in a])
            im = rgba
        im = im.convert('RGBA')
        alpha = im.getchannel('A')
        rgb = im.convert('RGB')
        colors = rgb.getcolors(1 << 16)
        if colors is not None and len(colors) <= 255:
            palette = [c for _, c in colors]
            lut = {c: i for i, c in enumerate(palette)}
            idx = bytearray(lut[p] for p in rgb.getdata())
        else:
            q = rgb.quantize(255, method=Image.Quantize.MEDIANCUT,
                             dither=Image.Dither.NONE)
            palette = [tuple(q.getpalette()[i * 3:i * 3 + 3]) for i in range(255)]
            idx = bytearray(q.tobytes())
        amask = alpha.tobytes()
        px = list(rgb.getdata())
        black_only = all((a < 128) == (c == (0, 0, 0))
                         for a, c in zip(amask, px)) if any(
                         a < 128 for a in amask) else True
        black0 = black_only and src_mode in ('RGB', 'RGBA')
        if black0:
            # stage 14: exact black is entry 0 (and the transparent one when
            # black is what the PNG's tRNS hides). A true-colour frame whose
            # .ani gives transparent index 0 has RGB(0,0,0) transparent on
            # the PC (gfxload.c process_image: SetTransparentColor black);
            # the STE loader makes entry 0 transparent, so entry 0 must be
            # black and only black. Was: the transparent entry after the
            # colours, and entry 0 the first colour getcolors gave - the
            # battle planets kept their black corners solid and collided
            # early (found by the autoplay oracle, s02_melee).
            if colors is not None and len(colors) <= 255:
                if (0, 0, 0) in palette:
                    j = palette.index((0, 0, 0))
                    palette[0], palette[j] = palette[j], palette[0]
                    sw = {0: j, j: 0}
                    idx = bytearray(sw.get(i, i) for i in idx)
                elif len(palette) < 255:
                    palette.insert(0, (0, 0, 0))
                    idx = bytearray(i + 1 for i in idx)
                else:
                    colors = None
            if colors is None or len(colors) > 255:
                q = rgb.quantize(254, method=Image.Quantize.MEDIANCUT,
                                 dither=Image.Dither.NONE)
                palette = [(0, 0, 0)] + [tuple(q.getpalette()[i * 3:i * 3 + 3])
                                         for i in range(254)]
                idx = bytearray(i + 1 for i in q.tobytes())
                for i, c in enumerate(px):
                    if c == (0, 0, 0):
                        idx[i] = 0
            if any(a < 128 for a in amask):
                trans = 0
        if any(a < 128 for a in amask) and not black0:
            # transparent = the first entry after the colours (black, as
            # the old 256-entry padding was): a short palette is cheaper
            # to intern at load (stage 8; was always index 255 of 256)
            trans = min(len(palette), 255)
            for i, a in enumerate(amask):
                if a < 128:
                    idx[i] = trans
        palette = (palette + [(0, 0, 0)] * 256)[:max(trans + 1, len(palette)) if trans >= 0 else max(1, len(palette))]
        pal = [v for c in palette for v in c]
        ncol = len(pal) // 3
        idx = bytes(idx)
    w, h = im.size
    extra = b''
    if planar_wanted(path) and not os.environ.get('NOPLN1'):
        extra = planar_def(idx, w, h, pal[:ncol * 3], trans)
    elif path.lstrip('/') in PLANAR_PAL and not os.environ.get('NOPLNP'):
        extra = planar_pal(idx, w, h, pal[:ncol * 3], trans,
                           PLANAR_PAL[path.lstrip('/')])
    return (b'AIMG' + struct.pack('>HHhH', w, h, trans, ncol) +
            bytes(pal[:ncol * 3]) + idx + extra)


def _strtok(buf, pos, delims):
    """C strtok on bytes from pos: (token, next pos) or (None, pos)"""
    n = len(buf)
    while pos < n and buf[pos] in delims:
        pos += 1
    if pos >= n:
        return None, n
    e = pos
    while e < n and buf[e] not in delims:
        e += 1
    return buf[pos:e], (e + 1 if e < n else n)


def cvb(txt):
    """(stage 29) getstr.c _GetConversationData's parse of a conversation
    .txt (fgets lines of < 1024 bytes), stored: "CVB1" u16 count, then per
    string u16 name length, u16 text length, u16 clip length (each with its
    NUL; 0 = none) and the three. None if the text does not fit the rules."""
    if b'\0' in txt:
        return None
    lines = []
    p = 0
    while p < len(txt):
        e = txt.find(b'\n', p)
        e = len(txt) if e < 0 else e + 1
        if e - p > 1022:
            return None
        lines.append(txt[p:e])
        p = e
    names, slen, clips = [], [], []
    sd = bytearray()

    def trim():
        while slen[-1] > 1 and sd[-2] in b'\n\r':
            slen[-1] -= 1
            del sd[-2]
    for ln in lines:
        if len(names) >= 2048:
            break
        if ln[:1] == b'#':
            name, q = _strtok(ln, 1, b'()')
            if name:
                if names:
                    trim()
                names.append(name)
                slen.append(0)
                ts, q = _strtok(ln, q, b' \t\r\n)')
                clips.append(ts)
        elif names:
            if slen[-1]:
                slen[-1] -= 1
                del sd[-1]
            sd += ln + b'\0'
            slen[-1] += len(ln) + 1
    if names:
        trim()
    out = bytearray(b'CVB1' + struct.pack('>H', len(names)))
    o = 0
    for i, nm in enumerate(names):
        c = clips[i]
        out += struct.pack('>HHH', len(nm) + 1, slen[i], len(c) + 1 if c else 0)
        out += nm + b'\0' + sd[o:o + slen[i]] + (c + b'\0' if c else b'')
        o += slen[i]
    return bytes(out)


def main():
    out = sys.argv[1]
    global scrpal
    rate = int(os.environ.get('RATE', '12517'))
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import sndconv
    import scrpal
    files = {}
    for z in sys.argv[2:]:
        with zipfile.ZipFile(z) as zf:
            for info, low in content_names(zf):
                name = low
                if low.endswith(SKIP_EXT):
                    continue
                data = zf.read(info)
                if low.endswith('.png'):
                    try:
                        data = aimg(data, '/' + low)
                    except Exception as e:
                        print('skip', name, e)
                        continue
                elif low.endswith('.wav'):
                    try:
                        pcm = sndconv.sfx(data, rate).tobytes()
                        data = b'ASFX' + struct.pack('>II', rate, len(pcm)) + pcm
                    except Exception as e:
                        print('skip', name, e)
                        continue
                files[low] = data
    # comm screens' raster-band fits (stage 12, tools/commfit.py):
    # _comm/<race>, read by agfx.c atari_comm_begin. NOCOMMFIT=1: none.
    if not os.environ.get('NOCOMMFIT'):
        import commfit
        cf = commfit.build(sys.argv[2:])
        files.update(cf)
        print('comm fits:', len(cf), sum(len(v) for v in cf.values()), 'bytes')
    # (stage 28) the orbit sphere's set-up tables (tools/mksphere.py):
    # _sphere/geom, _sphere/tNNN, read by plangen.c. NOSPHERE=1: none.
    if not os.environ.get('NOSPHERE'):
        import mksphere
        files.update(mksphere.build())
    # (stage 49) every world's orbit palette and shade searches
    # (tools/mkorbit.py): _orbt/all, read by plangen.c. NOORBT=1: none.
    if not os.environ.get('NOORBT'):
        import mkorbit
        files.update(mkorbit.build())
    # (stage 30) the publishing sigil (tools/mksigil.py): _sigil/anim,
    # read by atari/asigil.c at start-up. NOSIGIL=1: none.
    if not os.environ.get('NOSIGIL'):
        import mksigil
        gif = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..',
                           'assets', 'SIGIL_SPIN.gif')
        files.update(mksigil.build(sys.argv[2:], gif)[0])
    # (stage 83) the main menu's flash frames (tools/mkmflash.py):
    # _mflash/all, read by agfx.c atari_mflash_frame. NOMFLASH=1: none.
    if not os.environ.get('NOMFLASH'):
        import mkmflash
        mf = mkmflash.build(sys.argv[2:])
        files.update(mf)
        print('menu flash frames:', sum(len(v) for v in mf.values()), 'bytes')
    # (stage 29) conversations parsed: <txt>.cvb next to each comm .txt,
    # read by getstr.c _GetConversationData instead of parsing the text
    # (the same table: STRHASH.TST). NOCVB=1: none.
    if not os.environ.get('NOCVB'):
        ncv = 0
        for n in list(files):
            if n.startswith('base/comm/') and n.endswith('.txt'):
                c = cvb(files[n])
                if c is not None:
                    files[n + '.cvb'] = c
                    ncv += 1
        print('conversations parsed:', ncv)
    # font bundles: every glyph of a .fon directory in one file,
    # _bundle/<dir> = "AFNB" u16 count, then per glyph u16 code, u32 len,
    # the AIMG (padded to even). gfxload.c reads it in one go instead of
    # listing the directory and opening ~200 tiny files (~2 s at start-up).
    import re
    fon = {}
    for n in files:
        d, _, leaf = n.rpartition('/')
        if d.endswith('.fon') and '.' in leaf:
            m = re.match(r'[0-9a-fA-F]{1,8}', leaf)
            if (m and int(m.group(0), 16) <= 0xffff
                    and files[n][:4] == b'AIMG'):    # (2 .xpm in pt13.fon)
                fon.setdefault(d, []).append((leaf, int(m.group(0), 16)))
    for d, glyphs in fon.items():
        b = bytearray(b'AFNB' + struct.pack('>H', len(glyphs)))
        for leaf, code in sorted(glyphs):
            g = files[d + '/' + leaf]
            b += struct.pack('>HI', code, len(g)) + g
            if len(g) & 1:
                b += b'\0'
        files['_bundle/' + d] = bytes(b)
    # .ani bundles (stage 10): the frames of a battle animation in one
    # file, _bundle/<ani path> = "AANB" u16 count (= the .ani's lines),
    # then per line u32 len + the AIMG (padded to even). gfxload.c's
    # _GetCelData takes them in line order instead of looking up and
    # reading ~130 files per ship. Only when every line names a file here
    # and the bundle stays under ANI_BUNDLE_MAX (it is read whole: the
    # heap's largest block is ~160 KB at the melee menu).
    ANI_BUNDLE_MAX = int(os.environ.get('ANI_BUNDLE_MAX', 65536))
    nab = 0
    for n in list(files):
        if not (n.endswith('.ani') and n.startswith(BUNDLE_DIRS)) or os.environ.get('NOANIB'):
            continue
        d = n.rpartition('/')[0]
        txt = files[n]
        lines = txt.split(b'\n')
        if lines and lines[-1] == b'':
            lines.pop()
        b = bytearray(b'AANB' + struct.pack('>H', len(lines)))
        ok = True
        lastpal = None
        for ln in lines:
            tok = ln.split()
            leaf = tok[0].decode('latin-1').lower() if tok else ''
            g = files.get(d + '/' + leaf) if leaf else None
            if g is None or g[:4] != b'AIMG':
                ok = False
                break
            # bit 31 of len: the same palette bytes as the previous image
            # of this bundle (agfx.c skips its 768-byte compare)
            ncol = struct.unpack('>H', g[10:12])[0]
            pal = g[8:12 + ncol * 3]
            same = 0x80000000 if pal == lastpal else 0
            lastpal = pal
            b += struct.pack('>I', len(g) | same) + g
            if len(g) & 1:
                b += b'\0'
        # (stage 29) base/nav's up to 256 KB: the STE reads a bundle over
        # 64 KB frame by frame from the pack (planets.ani, 96 frames)
        # (stage 50) and the ships' (the flagship's hyperspace frames with
        # their planar versions, the Sa-Matra, the Shofixti's destruct, the
        # Umgah's cone: 67-146 KB, a file lookup and read a frame before)
        big = (n.startswith('base/nav/') or (n.startswith('base/ships/')
               and not os.environ.get('NOHSPLN'))) \
            and not os.environ.get('NOBIGANIB')
        if ok and len(b) <= (262144 if big else ANI_BUNDLE_MAX):
            files['_bundle/' + n] = bytes(b)
            nab += 1
        elif ok and os.environ.get('ANIBLOG'):
            print('ani bundle left out (%d bytes): %s' % (len(b), n))
    print('ani bundles:', nab)
    # (stage 33) "AANP" bundles for the aliens (base/comm/*.ani): as AANB,
    # but a frame whose palette is the previous frame's leaves it out (bit
    # 31 of its length; the 50-170 frames of an alien mostly share one 768-byte
    # palette); the STE always reads them frame by frame from the pack
    # (gfxload.c, agfx.c atari_canvas_from_aanp). Plain AIMGs only.
    npb = 0
    for n in list(files):
        if not (n.endswith('.ani') and n.startswith('base/comm/')) or os.environ.get('NOAANP'):
            continue
        d = n.rpartition('/')[0]
        lines = files[n].split(b'\n')
        if lines and lines[-1] == b'':
            lines.pop()
        b = bytearray(b'AANP' + struct.pack('>H', len(lines)))
        ok = True
        lastpal = None
        for ln in lines:
            tok = ln.split()
            leaf = tok[0].decode('latin-1').lower() if tok else ''
            g = files.get(d + '/' + leaf) if leaf else None
            if g is None or g[:4] != b'AIMG':
                ok = False
                break
            w, h, _t, ncol = struct.unpack('>HHhH', g[4:12])
            if ncol > 256 or len(g) != 12 + ncol * 3 + w * h:
                ok = False
                break
            pal = g[12:12 + ncol * 3]
            if pal == lastpal:
                st = g[:12] + g[12 + ncol * 3:]
                b += struct.pack('>I', len(st) | 0x80000000) + st
            else:
                st = g
                b += struct.pack('>I', len(st)) + st
            lastpal = pal
            if len(st) & 1:
                b += b'\0'
        if ok:
            files['_bundle/' + n] = bytes(b)
            npb += 1
    print('alien bundles (AANP):', npb)
    # (stage 48) the aliens' frames already through the comm bands
    # (tools/cbplan.py): _cbpl/<race>, read by agfx.c cb_planar. NOCBPL=1:
    # none.
    if not os.environ.get('NOCBPL') and not os.environ.get('NOCOMMFIT'):
        import cbplan
        files.update(cbplan.build(files))
        # (stage 53) and for the pens kept once a sale's cargo display
        # shows (the commander's, the Melnorme's): _cbps/<race>. NOCBPS=1:
        # none
        if not os.environ.get('NOCBPS'):
            files.update(cbplan.build_sale(files))
    # directory entries: content = NUL-separated child names, size flag bit 31
    dirs = {}
    for n in list(files):
        parts = n.split('/')
        for i in range(len(parts) - 1):
            d = '/'.join(parts[:i + 1])
            dirs.setdefault(d, set()).add(parts[i + 1])
    dirs.setdefault('', set()).update(n.split('/')[0] for n in files)
    dirflag = set()
    for d, kids in dirs.items():
        if d == '':
            continue
        files[d] = b'\0'.join(k.encode('latin-1') for k in sorted(kids)) + b'\0'
        dirflag.add(d)
    names = sorted(n for n in files if n not in dirflag)
    hashes = {}
    for n in names:
        h = fnv(n)
        if h in hashes:
            raise SystemExit(f'hash collision: {n} {hashes[h]}')
        hashes[h] = n
    namesblob = b'\0'.join(n.encode('latin-1') for n in sorted(dirs[''])) + b'\0'
    count = len(names) + len(dirflag)
    hdr = 16
    index_size = count * 12
    names_off = hdr + index_size
    data_off = names_off + len(namesblob)
    data_off = (data_off + 3) & ~3
    entries = []
    blob = bytearray()
    for n in names + sorted(dirflag):
        d = files[n]
        flag = 0x80000000 if n in dirflag else 0
        if n in dirflag:
            h = fnv(n)
            if h in hashes and hashes[h] != n:
                raise SystemExit(f'hash collision: {n} {hashes[h]}')
            hashes[h] = n
        entries.append((fnv(n), data_off + len(blob), len(d) | flag))
        blob += d
        if len(blob) & 1:
            blob += b'\0'
    entries.sort()
    with open(out, 'wb') as f:
        f.write(b'UQP2' + struct.pack('>III', count, names_off, len(namesblob)))
        for e in entries:
            f.write(struct.pack('>III', *e))
        f.write(namesblob)
        f.write(b'\0' * (data_off - names_off - len(namesblob)))
        f.write(blob)
    print(f'{out}: {count} files, {data_off + len(blob)} bytes')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# mkacsi.py - (stage 62) an ACSI hard disk image for Hatari's --acsi, one
# FAT16 partition, with files copied in (stage 61's recipe as a tool).
#
#   python3 -I tools/mkacsi.py OUT.img [options] SRC[=DEST] ...
#     --size MB        the image (default 100)
#     --start SECTOR   the partition's first sector (default 2048)
#     --sector BYTES   logical sector (512 .. 8192, default 512)
#     --atari          an Atari root sector (AHDI: "GEM" / "BGM" entry at
#                      $1C6, hd_siz at $1C2) - what ICD's / AHDI's drivers
#                      read; default a PC partition table (sfdisk, type 6)
#     --frag FILE      FILE (a DEST path) laid in two pieces: a 1 MB file
#                      copied before it is deleted again, so FILE fills its gap
#   SRC=DEST: DEST an Atari path (\SPEECH\URQUAN.SPK); SRC a folder copies
#   the whole folder (recursively) to DEST (default its name in the root).
# Needs mkfs.fat and mtools (apt install dosfstools mtools); sfdisk without
# --atari. The partition is written at --start * 512.
import os, struct, subprocess, sys, tempfile


def run(*a, **k):
    subprocess.run(a, check=True, **k)


def main():
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__ or "usage: mkacsi.py OUT.img [options] SRC[=DEST]...")
    out = a.pop(0)
    size, start, sec, atari, frag, items = 100, 2048, 512, False, [], []
    while a:
        x = a.pop(0)
        if x == "--size":
            size = int(a.pop(0))
        elif x == "--start":
            start = int(a.pop(0))
        elif x == "--sector":
            sec = int(a.pop(0))
        elif x == "--atari":
            atari = True
        elif x == "--frag":
            frag.append(a.pop(0).upper())
        else:
            items.append(x)
    total = size << 20 >> 9                     # 512-byte sectors
    if start < 1 or start >= total - 4096:
        sys.exit("mkacsi: --start out of the image")
    psec = total - start                         # the partition, physical
    tmp = tempfile.mkdtemp()
    part = os.path.join(tmp, "part.img")
    with open(part, "wb") as f:
        f.truncate(psec * 512)
    lsec = psec * 512 // sec
    run("mkfs.fat", "-F", "16", "-S", str(sec), "-s", "2" if sec > 512 else "8",
        "-r", "256", "-n", "UQM", part, str(lsec * sec // 1024),
        stdout=subprocess.DEVNULL)
    env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
    img = "-i", part

    def mm(*c):
        subprocess.run(c[:1] + img + c[1:], check=True, env=env,
                       stdout=subprocess.DEVNULL)
    filler = os.path.join(tmp, "FILLER.BIN")
    with open(filler, "wb") as f:
        f.write(os.urandom(1 << 20))
    made = set()

    def mkdirs(dest):
        parts = [p for p in dest.split("\\") if p][:-1]
        cur = ""
        for p in parts:
            cur += "/" + p
            if cur not in made:
                mm("mmd", "::" + cur)
                made.add(cur)

    def put(src, dest):
        dest = dest.upper()
        mkdirs(dest)
        u = "::" + dest.replace("\\", "/")
        if dest in frag:
            mm("mcopy", filler, "::/GAP.BIN")
            mm("mcopy", filler, "::/GAP2.BIN")
            mm("mdel", "::/GAP.BIN")
        mm("mcopy", "-o", src, u)
    for it in items:
        src, _, dest = it.partition("=")
        if not dest:
            dest = "\\" + os.path.basename(src.rstrip("/"))
        if os.path.isdir(src):
            for root, dirs, files in os.walk(src, followlinks=True):
                dirs.sort()
                rel = os.path.relpath(root, src)
                for fn in sorted(files):
                    d = dest.rstrip("\\") + ("" if rel == "." else "\\"
                         + rel.replace("/", "\\")) + "\\" + fn
                    put(os.path.join(root, fn), d)
                if not files:
                    d = dest.rstrip("\\") + ("" if rel == "." else "\\"
                         + rel.replace("/", "\\")) + "\\X"
                    mkdirs(d)
        else:
            put(os.path.realpath(src), dest)
    with open(out, "wb") as f:
        f.truncate(size << 20)
    if atari:
        # the root sector: hd_siz at $1C2, 4 entries of 12 bytes at $1C6
        # (flag 1 = exists, id "GEM" under 32 MB else "BGM", start, size)
        rs = bytearray(512)
        struct.pack_into(">I", rs, 0x1C2, total)
        pid = b"GEM" if psec * 512 < (32 << 20) else b"BGM"
        rs[0x1C6] = 1
        rs[0x1C7:0x1CA] = pid
        struct.pack_into(">II", rs, 0x1CA, start, psec)
        # (bad sector list: none; checksum left as is - not a boot disk)
        with open(out, "r+b") as f:
            f.write(rs)
    else:
        run("sfdisk", "-q", out, input=f"{start},{psec},6\n".encode(),
            stdout=subprocess.DEVNULL)
    with open(part, "rb") as p, open(out, "r+b") as f:
        f.seek(start * 512)
        while True:
            b = p.read(1 << 20)
            if not b:
                break
            f.write(b)
    if atari:
        # GEMDOS's BPB: the boot sector's 16-bit sector count must hold
        with open(out, "r+b") as f:
            f.seek(start * 512)
            b = bytearray(f.read(512))
            if struct.unpack_from("<H", b, 19)[0] == 0:
                sys.exit("mkacsi: too many logical sectors for GEMDOS -"
                         " a bigger --sector")
    print(f"mkacsi: {out}: {size} MB, partition from sector {start} "
          f"({psec} sectors, {sec}-byte logical, "
          f"{'Atari root sector' if atari else 'PC table'})")


if __name__ == "__main__":
    main()

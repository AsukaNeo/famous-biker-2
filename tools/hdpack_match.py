"""Turns a PS2 (PCSX2) HD texture pack into a texture pack for our ports.

hdpack_match.py DUMP_DIR PACK_DIR OUT_DIR [--report report.csv] [--map texture_maps.txt] [--no-images]

DUMP_DIR   texture_dump\\ written by the game with RECOMP_TEXPACK_DUMP=1:
           <key>_<w>x<h>_<fmt>.png, the console's own pictures.
PACK_DIR   the PCSX2 pack's replacements\\ folder (DDS or PNG, any names); several
           packs with ';' between them are searched together; the first is the
           game's own, and the others must match almost exactly (HD_FOREIGN_MAXD).
OUT_DIR    a folder for texture_packs\\: one PNG per matched dump, named by its key.
--map      appends a line per match to a texture map, which the game reads to
           draw straight from the player's own PCSX2 packs (texture_packs.cpp):
           key, pack file name, colour gains, alpha rule (0 as is, 1 doubled, 2 opaque).
--no-images  writes the map only.

The PS2 pack's names are PS2 hashes, which the Xbox data can't reproduce, so
each picture is matched by sight: both sides are shrunk to 16x16 thumbnails,
normalised for brightness and contrast, and compared. A dump takes a pack
image only when the best match is close, of the same shape, clearly better
than the runner-up, and the dump is not flat (flat or near-blank textures
keep their original). The pack image is written at its own size, with its
colours scaled to the dump's average (the PS2 and Xbox versions differ in
brightness here and there) and alpha taken from the pack, doubled if the pack
kept the PS2's 0-128 range.
"""
import csv, os, sys
import numpy as np
from PIL import Image

T = 16


def thumb(im):
    a = np.asarray(im.convert("RGBA").resize((T, T), Image.BOX), dtype=np.float32) / 255.0
    return a


def norm(a):
    """Each channel's detail on its own (its mean and contrast taken out), so a
    tint alone never makes two pictures alike; with the mean colour and the
    detail's strength, both checked separately."""
    rgb = a[..., :3]
    m = rgb.mean(axis=(0, 1)); sd = rgb.std(axis=(0, 1))
    return ((rgb - m) / (sd + 0.01)).reshape(-1), np.concatenate([m, sd])


def edges(im):
    """The picture's structure at 32x32: its brightness gradients, normalised."""
    a = np.asarray(im.convert("L").resize((32, 32), Image.BOX), dtype=np.float32)
    g = np.concatenate([np.diff(a, axis=1)[:-1].ravel(), np.diff(a, axis=0)[:, :-1].ravel()])
    return (g - g.mean()) / (g.std() + 1e-3)


def load_one(pack):
    """One pack's thumbnails, cached in _hdcache beside this script."""
    import hashlib
    cache = os.path.join(os.path.dirname(os.path.abspath(__file__)), "_hdcache")
    os.makedirs(cache, exist_ok=True)
    files = sorted(f for f in os.listdir(pack) if f.lower().endswith((".dds", ".png")))
    tag = hashlib.sha1((os.path.abspath(pack) + "|%d|%d|v2" % (len(files), T)).encode()).hexdigest()[:16]
    cf = os.path.join(cache, tag + ".npz")
    if os.path.exists(cf):
        z = np.load(cf, allow_pickle=False)
        return [os.path.join(pack, n) for n in z["names"]], z["vecs"], z["shapes"], z["stats"]
    names, vecs, shapes, stats = [], [], [], []
    for i, f in enumerate(files):
        try:
            im = Image.open(os.path.join(pack, f)); im.load()
        except Exception as e:
            print("skip", f, e); continue
        v, st = norm(thumb(im))
        names.append(f); vecs.append(v); shapes.append(im.size[0] / im.size[1]); stats.append(np.concatenate([st, im.size]))
        if i % 500 == 0:
            print(os.path.basename(os.path.dirname(pack)), i, "/", len(files), flush=True)
    np.savez(cf, names=np.array(names), vecs=np.stack(vecs), shapes=np.array(shapes), stats=np.stack(stats))
    return [os.path.join(pack, n) for n in names], np.stack(vecs), np.array(shapes), np.stack(stats)


def load_pack(packs):
    """Several packs (';' between them) searched as one: a level imported from
    another game finds its textures in that game's pack."""
    names, vecs, shapes, stats, home = [], [], [], [], []
    for k, pack in enumerate(packs.split(";")):
        n, v, s, st = load_one(pack)
        names += n; vecs.append(v); shapes.append(s); stats.append(st); home += [k == 0] * len(n)
    return names, np.concatenate(vecs), np.concatenate(shapes), np.concatenate(stats), np.array(home)


def main():
    dump, pack, out = sys.argv[1:4]
    report = sys.argv[sys.argv.index("--report") + 1] if "--report" in sys.argv else None
    mapfile = sys.argv[sys.argv.index("--map") + 1] if "--map" in sys.argv else None
    maprows = [] if mapfile else None
    no_images = "--no-images" in sys.argv
    max_d = float(os.environ.get("HD_MAXD", "0.3"))     # mean squared distance per value, normalised
    ratio = float(os.environ.get("HD_RATIO", "0.7"))     # best must be this much closer than a different runner-up
    os.makedirs(out, exist_ok=True)
    names, P, shapes, pstd, home = load_pack(pack)
    foreign_max = float(os.environ.get("HD_FOREIGN_MAXD", "0.12"))   # the first pack is the game's own; a texture shared with another game matches it almost exactly
    rows, hit = [], 0
    dumps = sorted(f for f in os.listdir(dump) if f.lower().endswith(".png"))
    for f in dumps:
        key = os.path.splitext(f)[0]
        im = Image.open(os.path.join(dump, f)); im.load()
        a = thumb(im)
        v, st = norm(a)
        if st[3:6].mean() < 0.03 or im.size[0] < 8 or im.size[1] < 8:
            rows.append((key, "", "", "flat or tiny")); continue
        shape = im.size[0] / im.size[1]
        ok = np.abs(np.log(shapes / shape)) < 0.01
        # Not flat, of like contrast and colour (the PS2 and Xbox differ a little
        # in brightness), and no smaller than the console's own picture.
        ok &= pstd[:, 3:6].mean(axis=1) >= 0.02
        ok &= np.abs(np.log((pstd[:, 3:6].mean(axis=1) + 0.01) / (st[3:6].mean() + 0.01))) < np.log(2.0)
        ok &= np.abs(pstd[:, 0:3] - st[0:3]).max(axis=1) < 0.25
        # Same hue: each channel's share of the mean colour (brightness aside).
        pc = pstd[:, 0:3] / (pstd[:, 0:3].sum(axis=1, keepdims=True) + 0.03)
        dc = st[0:3] / (st[0:3].sum() + 0.03)
        ok &= np.abs(pc - dc).max(axis=1) < float(os.environ.get("HD_HUE", "0.05"))
        ok &= pstd[:, 6] >= im.size[0]
        if not ok.any():
            rows.append((key, "", "", "no pack image of this shape")); continue
        d = ((P - v) ** 2).mean(axis=1)
        d[~ok] = np.inf
        order = np.argsort(d)
        best = order[0]
        # The runner-up that is a different picture (packs hold near-copies of one texture).
        second = next((j for j in order[1:] if np.isfinite(d[j]) and ((P[j] - P[best]) ** 2).mean() > 0.05), None)
        db = d[best]; ds = d[second] if second is not None else np.inf
        if db > (max_d if home[best] else foreign_max) or db > ratio * ds:
            rows.append((key, os.path.relpath(names[best], os.path.dirname(names[best]) + "/../.."), "%.3f/%.3f" % (db, ds), "not clear")); continue
        hd = Image.open(names[best]).convert("RGBA")
        # Second look, at the structure: thumbnails alike in colour can still be
        # different pictures (a wall and a landscape, water and a lattice).
        ec = float((edges(im) * edges(hd)).mean())
        if ec < float(os.environ.get("HD_EDGES", "0.45")):
            rows.append((key, os.path.relpath(names[best], os.path.dirname(names[best]) + "/../.."), "%.3f/%.3f e%.2f" % (db, ds, ec), "structure differs")); continue
        h = np.asarray(hd, dtype=np.float32)
        src = np.asarray(im.convert("RGBA"), dtype=np.float32)
        gains = [1.0, 1.0, 1.0]
        for c in range(3):
            g = (src[..., c].mean() + 1) / (h[..., c].mean() + 1)
            if 0.5 < g < 2.0:
                h[..., c] *= g
                gains[c] = g
        alpha = 0                            # the map's alpha rule: 0 as is, 1 doubled (PS2 0-128), 2 opaque
        if h[..., 3].max() <= 129 and src[..., 3].max() > 200:
            h[..., 3] *= 255.0 / 128.0
            alpha = 1
        if src[..., 3].min() >= 250:
            h[..., 3] = 255
            alpha = 2
        if maprows is not None:
            maprows.append("%s\t%s\t%.4f %.4f %.4f\t%d" % (key, os.path.basename(names[best]), gains[0], gains[1], gains[2], alpha))
        if not no_images:
            Image.fromarray(np.clip(h, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(out, key + ".png"))
        rows.append((key, os.path.relpath(names[best], os.path.dirname(names[best]) + "/../.."), "%.3f/%.3f" % (db, ds), "matched")); hit += 1
    print("matched", hit, "of", len(dumps))
    if mapfile:
        with open(mapfile, "a", newline="\n") as fh:
            fh.writelines(r + "\n" for r in maprows)
    if report:
        with open(report, "w", newline="") as fh:
            csv.writer(fh).writerows([("key", "pack image", "distance best/second", "result")] + rows)


if __name__ == "__main__":
    main()

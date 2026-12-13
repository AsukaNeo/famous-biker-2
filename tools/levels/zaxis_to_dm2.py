"""zaxis_to_dm2.py -- bring an Aggressive Inline or BMX XXX level into
Famous Biker 2 (Dave Mirra Freestyle BMX 2).

    py -3 tools/levels/zaxis_to_dm2.py <game folder> <level> <mod folder> --as SCENE
    py -3 tools/levels/zaxis_to_dm2.py <game folder> <level> <mod folder> --add "Name"

Reads <game folder>/media/assets/levels/<level>/ from the player's own copy
and writes it, converted, into the mod at media/assets/levels/<game>_<level>/.
With --as it replaces BMX 2's scene SCENE (Level00 to Level09) by a Scene.txt
in the mod, for testing. With --add it gets a scene of its own in the mod's
Scene.txt and a line "Name | folder" in its levels.txt, and the level select
lists it on a page after BMX 2's levels (Freeride; src/recomp_manual.c [lvl]).
Several levels go into one mod: its Scene.txt holds them all.
Nothing from either game is changed; removing the mod folder undoes it.

All three games are Z-Axis's engine, files of chunks (zaxis_port.py, which
documents the formats and does the opposite, BMX 2 to Aggressive Inline).
BMX 2 is the oldest; the later games' records are wider and some of their
chunks are new to it:

  .GEO  MATI 160 -> 156 bytes (texture id at word 1 dropped, stages back to
        BMX 2's form, surfaces renumbered); TIVC/TIVN/TIVU/TIFN -- vertex and
        face streams kept as a table of distinct values (TIDA) and a u8 or
        u16 index per vertex or face (TII8/TII6) -- expanded to BMX 2's flat
        TGVC/TGVN/TGVU/TGFN; TGFE/TGFT records 24/28 -> 8/12 bytes (Aggressive
        Inline only: BMX XXX writes BMX 2's); TGCI collision leaves listed ->
        inline; object type data (TGTD) BMX 2's plain type.
  .INS  TGIH 112 -> 108 bytes; instance type data (TGIT) the plain type;
        BMX XXX's pickups and coins left out.
  .DAT  only BMX 2's five data point kinds; path nodes 80 (AI) or 104 (XXX)
        -> 100 bytes; the environment's fog 72 -> 64; visibility sets (ZPVS)
        dropped; Aggressive Inline's start object becomes BMX 2's PLAYERONE.
  .TXR  textures: XPR (TXPR, all DXT3 in both games) -> DDS (TDDS).
"""
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zaxis_port as zp                     # noqa: E402

PLAIN_TYPE = struct.pack('<I', 0x08A7658E)  # BMX 2's TGTD/TGIT for "no type"
PLAYERONE = zp.name_hash('PLAYERONE')
SDPT_SPAWN, SDPT_PATH, SDPT_ENV = zp.SDPT_SPAWN, zp.SDPT_PATH, zp.SDPT_ENV
DM2_KINDS = {SDPT_SPAWN, 0x037B56C5, SDPT_PATH, 0x0896A120, SDPT_ENV}

# Aggressive Inline surface (MATI word 7) -> BMX 2 (word 6); zaxis_port's
# SURFACE_DM2 the other way. BMX XXX numbers its surfaces as BMX 2 does.
SURFACE_FROM_AI = {0: 0, 1: 2, 2: 1, 3: 3, 4: 5, 5: 6, 0xA: 4, 0xD: 7}
# Face types (TGFT): Aggressive Inline's ground 0xD is BMX 2's 9 (ground).
FACE_FROM_AI = {0: 0, 1: 1, 2: 2, 3: 3, 0xD: 9}


# ---- .GEO ------------------------------------------------------------------

BLEND_MARK = 0x5A584200     # "ZXB" | BMX 2 blend mode, in stage word 2


def stage_back(s):
    """An Aggressive Inline / BMX XXX stage [1 | blend << 16, clamp | w1, w2,
    w3, tex, 1, 1] as BMX 2's [0x1C | clampU << 10 | clampV << 12 | 0x20 if
    blended, w1, mark, w3, tex, 0, 0]. The later games' blend: 0 opaque, 1
    alpha test, 2 constant-alpha glass, 3 additive, 4 subtractive (shadows,
    stains), 5 alpha blend. BMX 2 reads only word 0 (0x20 = alpha blend);
    word 2 carries the blend mode for the game's [blend] hook. Always
    rewritten, texture or not: BMX 2 treats bit 0 of the last word (MATI byte
    0x44) as "has a texture handle at +0xA0" (sub_000A8990)."""
    clamp = s[1] & 3
    x = (s[0] >> 16) & 0xF if (s[0] & 0xFF) == 1 and (s[6] & 3) == 1 else 0
    mode = {2: 1, 3: 2, 4: 3, 5: 1}.get(x, 0)
    w0 = 0x1C | (clamp & 1) << 10 | (clamp >> 1) << 12 | (0x20 if mode else 0)
    return [w0, s[1] & ~0xFF & 0xFFFFFFFF, BLEND_MARK | mode | (0x10 if x == 1 else 0), s[3], s[4], 0, 0]


def mati_back(from_ai):
    def fn(tag, body):
        if tag != b'MATI' or len(body) != 160:
            return None
        w = list(struct.unpack('<40I', body))
        v = [w[0]] + w[2:]                  # 39 words, BMX 2's layout
        if from_ai:
            v[6] = SURFACE_FROM_AI.get(v[6], 0)
        # BMX 2's materials have at most one texture stage and flags in the
        # low nibble only (bits 0x400 and 0x20 are the later games').
        v[0] &= 0xF
        v[10] = min(v[10], 1)
        v[11 + 7:] = [0] * (39 - 18)
        v[11:18] = stage_back(v[11:18]) if v[10] else [0] * 7
        return struct.pack('<39I', *v)
    return fn


STREAMS = {b'TIVC': (b'TGVC', 4), b'TIVN': (b'TGVN', 12), b'TIVU': (b'TGVU', 8), b'TIFN': (b'TGFN', 12)}
STREAMS_WIDTH = {t: w for t, w in STREAMS.values()}
PART_ORDER = [b'TGPH', b'TGVP', b'TGVN', b'TGVC', b'TGVU', b'TGFP', b'TGFN', b'TGFM', b'TGFE', b'TGFT']


def expand(tag, kids):
    out_tag, width = STREAMS[tag]
    table = next(b for t, b in kids if t == b'TIDA')
    idx = next(((t, b) for t, b in kids if t in (b'TII8', b'TII6')), None)
    if idx is None:
        raise ValueError('%s without indices' % tag.decode())
    t, b = idx
    index = list(b) if t == b'TII8' else list(struct.unpack('<%dH' % (len(b) // 2), b))
    n = len(table) // width
    if any(i >= n for i in index):
        raise ValueError('%s index past its %d values' % (tag.decode(), n))
    return out_tag, b''.join(table[i * width:(i + 1) * width] for i in index)


def part_back(kids, number=None):
    """A TGPT's children in BMX 2's terms. TGPH: flags (bit 0: indexed
    streams; BMX 2 has none), faces << 16 | vertices, strips, materials << 16,
    the part's id (see renumber). The index lists are padded to a dword, so
    an expanded stream is cut to its count."""
    have = {}
    head = list(struct.unpack('<5I', next(b for t, b in kids if t == b'TGPH')))
    verts, faces = head[1] & 0xFFFF, head[1] >> 16
    for t, b in kids:
        if t in STREAMS:
            t, b = expand(t, b)
            n = faces if t == b'TGFN' else verts
            b = b[:n * STREAMS_WIDTH[t]]
        have.setdefault(t, b)
    head[0] = 0
    if number is not None:
        head[4] = number
    have[b'TGPH'] = struct.pack('<5I', *head)
    return [(t, have[t]) for t in PART_ORDER if t in have]


def attrs_back(tag, body):
    """Aggressive Inline's 24/28-byte edge and face records as BMX 2's 8/12."""
    if tag not in (b'TGFE', b'TGFT') or len(body) < 8:
        return None
    head, entries = struct.unpack_from('<II', body, 0)
    kind, width, count = head & 0xF, (head >> 4) & 0x3FF, head >> 14
    old_w, new_w = (24, 8) if tag == b'TGFE' else (28, 12)
    if width != old_w:
        return None
    start = 8 + ((2 * entries + 15) & ~15)
    out = bytearray(body[:start])
    struct.pack_into('<I', out, 0, kind | (new_w << 4) | (count << 14))
    for r in range(count):
        w = struct.unpack_from('<%dI' % (old_w // 4), body, start + r * old_w)
        if tag == b'TGFE':
            out += struct.pack('<II', w[0], w[2])
        else:
            out += struct.pack('<IIBBH', w[0], 0, FACE_FROM_AI.get(w[3], 0), 0x32, 0)
    return bytes(out)


def ci_build_inline(tree):
    """A collision tree with BMX 2's inline leaves: node 8 bytes, leaf
    [0, 0, u16 count] and its u16 faces, padded to a dword; children by their
    position in dwords."""
    def size(t):
        if isinstance(t, list):
            return (4 + 2 * len(t) + 3) // 4
        return 2 + size(t[2]) + size(t[3])
    out = bytearray()

    def emit(t, at):
        if isinstance(t, list):
            out.extend(struct.pack('<BBH', 0, 0, len(t)) + struct.pack('<%dH' % len(t), *t))
            while len(out) % 4:
                out.append(0)
            return
        kind, split, a, b = t
        ia = at + 2
        ib = ia + size(a)
        if ib > 0xFFFF:
            raise ValueError('collision tree too big for BMX 2')
        out.extend(struct.pack('<BBhHH', kind, 0, split, ia, ib))
        emit(a, ia)
        emit(b, ib)
    emit(tree, 0)
    return bytes(out)


def tgci_back(tag, body):
    if tag != b'TGCI' or len(body) < 8:
        return None
    ident, size = struct.unpack_from('<II', body, 0)
    tree = ci_build_inline(zp.ci_parse_listed(body[8:8 + size], 0))
    return struct.pack('<II', ident, len(tree)) + tree


def plain_type(tag, body):
    return PLAIN_TYPE if tag in (b'TGTD', b'TGIT') and body != PLAIN_TYPE else None


# Ids: BMX 2 and Aggressive Inline number a level's objects and parts from
# one counter -- an object (TGHD word 6) odd, its parts (TGPH word 4) the even
# numbers after it -- and link them by number: an object's LODs (TGLO word 2:
# the LOD's first part), its parts' collision trees (TGCI word 0) and every
# instance of it (TGIH word 16). BMX XXX
# writes hashes there instead, which BMX 2 follows as numbers (a stall with
# the GPU's command stream wrecked); they are renumbered, links and all.
def renumber(chunks):
    objects, n = {}, 1
    for i, (tag, body) in enumerate(chunks):
        if tag != b'TGEO':
            continue
        parts = {}
        kids = []
        for t, b in body:
            if t == b'TGPT':
                n += 1
                head = list(struct.unpack('<5I', dict(b)[b'TGPH']))
                parts[head[4]] = n
                head[4] = n
                b = [(x, struct.pack('<5I', *head) if x == b'TGPH' else y) for x, y in b]
                n += 1
            kids.append((t, b))
        first = min(parts.values()) if parts else 0
        out = []
        for t, b in kids:
            if t == b'TGHD':
                w = list(struct.unpack('<16I', b))
                objects[w[6]] = obj = (min(parts.values()) - 1) if parts else n
                w[6] = obj
                b = struct.pack('<16I', *w)
            elif t == b'TGLO':
                w = list(struct.unpack('<3I', b))
                w[2] = parts.get(w[2], first)
                b = struct.pack('<3I', *w)
            elif t == b'TGCI' and len(b) >= 4:
                old = struct.unpack_from('<I', b, 0)[0]
                b = struct.pack('<I', parts.get(old, first)) + b[4:]
            out.append((t, b))
        if not parts:
            n += 2
        n += n % 2 == 0
        chunks[i] = (tag, out)
    return objects


def faces_in_range(body, mats, verts):
    """TGFP records are [flags << 8 | material, a, b, c]. Aggressive Inline
    and BMX XXX end some parts' lists with flag-0x33 records that are not
    faces: their material byte runs past the object's TMTB and their indices
    past the part's vertices. BMX 2 takes them as faces -- it looks the
    material up (sub_000C1720, a fault that ends the run) and its loader
    writes past a per-vertex buffer (heap corruption, Mullaly). They become
    degenerate faces on vertex 0, material 0; any other face with a material
    past the table takes material 0."""
    out = bytearray(body)
    for o in range(0, len(out) - 7, 8):
        a, b, c = struct.unpack_from('<3H', out, o + 2)
        if max(a, b, c) >= verts:
            struct.pack_into('<3H', out, o + 2, 0, 0, 0)
            out[o] = 0
        elif out[o] >= mats:
            out[o] = 0
    return bytes(out)


STRIP_MAX = 20     # BMX 2's own strips run 3..21 indices


def strips_short(body, nmats):
    """TGFM: strips of [material << 8, count, indices...], each padded to a
    dword, the first two indices flagged 0x8000; the material is the part's
    own (0 .. TGPH's material count - 1), the strips in its order. Aggressive
    Inline and BMX XXX join a material's triangles into one strip of up to
    ~2000 indices; BMX 2's are at most 21, and a level of long ones runs its
    heap dry while loading (Mullaly). Each is cut into strips of STRIP_MAX
    that overlap by two and start on an even position, so every triangle
    keeps its winding.

    BMX 2 makes a draw batch of each of the part's materials from its
    strips; one with no strip -- the later games' parts have materials only
    their faces use -- is left unset, and drawing it follows a wild pointer
    (sub_000C1720). Such a material gets a strip of one degenerate triangle.
    Returns the new body and its strip count."""
    pieces, o = [], 0
    while o + 4 <= len(body):
        mat, count = struct.unpack_from('<HH', body, o)
        ids = [i & 0x7FFF for i in struct.unpack_from('<%dH' % count, body, o + 4)]
        o += 4 + 2 * count
        o += -o % 4
        p = 0
        while True:
            piece = ids[p:p + STRIP_MAX]
            if len(piece) >= 3:
                pieces.append((mat, piece))
            if p + STRIP_MAX >= len(ids):
                break
            p += STRIP_MAX - 2
    have = {m >> 8 for m, _ in pieces}
    pieces += [(m << 8, [0, 0, 0]) for m in range(nmats) if m not in have]
    pieces.sort(key=lambda x: x[0] >> 8)
    out = bytearray()
    for mat, piece in pieces:
        piece = [piece[0] | 0x8000, piece[1] | 0x8000] + piece[2:]
        out += struct.pack('<HH%dH' % len(piece), mat, len(piece), *piece)
        out += b'\0' * (-len(out) % 4)
    return bytes(out), len(pieces)


def short_part(kids):
    d = dict(kids)
    if b'TGFM' not in d:
        return kids
    head = list(struct.unpack('<5I', d[b'TGPH']))
    fm, n = strips_short(d[b'TGFM'], head[3] >> 16)
    head[2] = n
    return [(t, struct.pack('<5I', *head) if t == b'TGPH' else fm if t == b'TGFM' else b)
            for t, b in kids]


def convert_geo(chunks, from_ai):
    counts = dict(parts=0, mati=0, trees=0, attrs=0)
    for i, (tag, body) in enumerate(chunks):
        if tag != b'TGEO':
            continue
        mats = sum(len(b) for t, b in body if t == b'TMTB')
        kids = []
        for t, b in body:
            if t == b'TGPT':
                counts['parts'] += 1
                b = short_part(part_back(b))
                verts = struct.unpack_from('<H', dict(b)[b'TGPH'], 4)[0]
                b = [(x, faces_in_range(y, mats, verts) if x == b'TGFP' else y) for x, y in b]
            kids.append((t, b))
        chunks[i] = (tag, kids)
    counts['objects'] = None if from_ai else renumber(chunks)
    counts['mati'] = zp.walk(chunks, mati_back(from_ai))
    counts['trees'] = zp.walk(chunks, tgci_back)
    if from_ai:
        counts['attrs'] = zp.walk(chunks, attrs_back)
    zp.walk(chunks, plain_type)
    return [c for c in chunks if c[0] in (b'TGEO', b'ZDYN')], counts


# ---- .INS ------------------------------------------------------------------

def tgih_back(tag, body):
    if tag != b'TGIH' or len(body) != 112:
        return None
    return body[:76] + body[80:]


def relink(objects):
    """An instance's object (TGIH word 16) by its new number."""
    def fn(tag, body):
        if tag != b'TGIH' or len(body) < 68:
            return None
        old = struct.unpack_from('<I', body, 64)[0]
        if old not in objects:
            return None
        body = bytearray(body)
        struct.pack_into('<I', body, 64, objects[old])
        return bytes(body)
    return fn


def find_ai_start(chunks):
    """Aggressive Inline's start: the instance of scriptObj_playerOne
    (TGIH: rotation y x z w at 8, position at 24)."""
    for tag, kids in chunks:
        if tag != b'TGIN':
            continue
        for t, b in kids:
            if t == b'TGIH' and len(b) >= 64 and struct.unpack_from('<I', b, 60)[0] == zp.START_GEO:
                y, x, z, w = struct.unpack_from('<4f', b, 8)
                return struct.unpack_from('<3f', b, 24), (x, y, z, w)
    return None


# ---- .DAT ------------------------------------------------------------------

def sdpt_back(tag, body):
    if tag != b'SDPT' or len(body) < 0x2C:
        return None
    kind = struct.unpack_from('<I', body, 4)[0]
    if kind == SDPT_ENV and len(body) == 72:
        _, near, far, _ = struct.unpack_from('<4f', body, 56)
        return body[:56] + struct.pack('<2f', far, near)
    if kind == SDPT_PATH and len(body) == 80:
        links = list(struct.unpack_from('<6I', body, 56))
        return body[:56] + struct.pack('<11I', *(links + [0] * 5))
    if kind == SDPT_PATH and len(body) == 104:
        return body[:100]
    return None


def spawn_point(pos, rot):
    body = struct.pack('<IIII3fI4fI', 0x2C, SDPT_SPAWN, PLAYERONE, 0, *pos, 0, *rot, 0)
    return (b'SDPT', body)


# ---- .TXR ------------------------------------------------------------------

FOURCC = {0x0C: b'DXT1', 0x0E: b'DXT3', 0x0F: b'DXT5'}


def txpr_to_tdds(body):
    """TXPR: u32 flag, then an XPR0 resource (header size at +8; D3D format at
    +0x18: format byte 1, mip count nibble 4, log2 width 5, log2 height 6)."""
    flag = body[:4]
    xpr = body[4:]
    if xpr[:4] != b'XPR0':
        raise ValueError('not XPR0')
    total, hsize = struct.unpack_from('<II', xpr, 4)
    fmt = struct.unpack_from('<I', xpr, 0x18)[0]
    code, mips = (fmt >> 8) & 0xFF, (fmt >> 16) & 0xF
    w, h = 1 << ((fmt >> 20) & 0xF), 1 << ((fmt >> 24) & 0xF)
    if code not in FOURCC:
        raise ValueError('texture format %02X' % code)
    block = 8 if code == 0x0C else 16
    need, mw, mh = 0, w, h
    for _ in range(max(mips, 1)):
        need += max(1, mw // 4) * max(1, mh // 4) * block
        mw, mh = max(1, mw // 2), max(1, mh // 2)
    data = xpr[hsize:hsize + need]
    if len(data) != need:
        raise ValueError('texture data short')
    top = max(1, w // 4) * max(1, h // 4) * block
    head = struct.pack('<4sIIIIIII44s', b'DDS ', 124, 0x000A1007, h, w, top, 0, max(mips, 1), b'\0' * 44)
    head += struct.pack('<II4s5I', 32, 4, FOURCC[code], 0, 0, 0, 0, 0)
    head += struct.pack('<5I', 0x401008, 0, 0, 0, 0)
    return flag + head + data


def convert_txr(chunks):
    n = 0
    for tag, kids in chunks:
        if tag != b'TXRC':
            continue
        for i, (t, b) in enumerate(kids):
            if t == b'TXPR':
                kids[i] = (b'TDDS', txpr_to_tdds(b))
                n += 1
    return n


# ---- the level -------------------------------------------------------------

def convert_level(src_dir, dst_dir):
    os.makedirs(dst_dir, exist_ok=True)
    names = sorted(os.listdir(src_dir))
    ext_of = {os.path.splitext(n)[1].upper(): n for n in names}
    from_ai = None
    start = None
    objects = None
    if '.INS' in ext_of:
        ins, _, xxx = zp.read_level_form(os.path.join(src_dir, ext_of['.INS']))
        from_ai = not xxx
        if from_ai:
            start = find_ai_start(ins)
    for name in names:
        src = os.path.join(src_dir, name)
        dst = os.path.join(dst_dir, name)
        ext = os.path.splitext(name)[1].upper()
        if ext == '.GEO':
            chunks, tail, xxx = zp.read_level_form(src)
            chunks, c = convert_geo(chunks, not xxx)
            objects = c['objects']
            zp.write_form(dst, chunks)
            print('  %-14s %d parts, %d materials, %d collision trees, %d edge/face tables'
                  % (name, c['parts'], c['mati'], c['trees'], c['attrs']))
        elif ext == '.INS':
            chunks, tail, xxx = zp.read_level_form(src)
            n = zp.walk(chunks, tgih_back)
            if objects:
                zp.walk(chunks, relink(objects))
            zp.walk(chunks, plain_type)
            kept = [c for c in chunks if not zp.is_collectible(c)]
            zp.write_form(dst, kept)
            print('  %-14s %d instances, %d collectibles left out' % (name, n, len(chunks) - len(kept)))
        elif ext == '.DAT':
            chunks, tail, xxx = zp.read_level_form(src)
            n = zp.walk(chunks, sdpt_back)
            kept = [c for c in chunks if c[0] == b'ZLIT' or
                    (c[0] == b'SDPT' and struct.unpack_from('<I', c[1], 4)[0] in DM2_KINDS)]
            has_start = any(t == b'SDPT' and struct.unpack_from('<II', b, 4) == (SDPT_SPAWN, PLAYERONE)
                            for t, b in kept)
            note = ''
            if not has_start and start:
                kept.append(spawn_point(*start))
                note = ', start at (%.1f, %.1f, %.1f)' % start[0]
            elif not has_start:
                note = ', NO START POINT'
            zp.write_form(dst, kept)
            print('  %-14s %d data points re-laid, %d of %d kept%s' % (name, n, len(kept), len(chunks), note))
        elif ext == '.TXR':
            chunks, tail, xxx = zp.read_level_form(src)
            n = convert_txr(chunks)
            zp.write_form(dst, chunks)
            print('  %-14s %d textures to DDS' % (name, n))
        elif ext == '.ZIT':
            shutil.copyfile(src, dst)
    return from_ai


def scene_file(game_media, scene, zit_rel, out_path):
    """The game's Scene.txt with scene `scene` pointed at zit_rel."""
    text = open(os.path.join(game_media, 'Scene.txt'), 'rb').read().decode('latin1')
    key = '"%s"' % scene
    at = text.find(key)
    if at < 0:
        raise ValueError('no scene %s' % scene)
    f = text.find('FILE', at)
    q1 = text.find('"', f)
    q2 = text.find('"', q1 + 1)
    text = text[:q1 + 1] + zit_rel + text[q2:]
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    open(out_path, 'wb').write(text.encode('latin1'))


def add_scene(game_media, scene, zit_rel, out_path):
    """The mod's Scene.txt (the game's, the first time) with a scene `scene`
    for zit_rel added, or pointed there if it is already listed."""
    if not os.path.exists(out_path):
        os.makedirs(os.path.dirname(out_path), exist_ok=True)
        shutil.copyfile(os.path.join(game_media, 'Scene.txt'), out_path)
    text = open(out_path, 'rb').read().decode('latin1')
    if '"%s"' % scene in text:
        at = text.find('"%s"' % scene)
        f = text.find('FILE', at)
        q1 = text.find('"', f)
        q2 = text.find('"', q1 + 1)
        text = text[:q1 + 1] + zit_rel + text[q2:]
    else:
        # before the closing END, where the game stops reading
        body = text.rstrip('\r\n\t \0')
        if body[-3:].upper() == 'END':
            body = body[:-3].rstrip('\r\n\t ')
        text = body + '\r\nSCENE\r\n{\r\n\tNAME\t"%s"\r\n\tFILE\t"%s"\r\n}\r\n\r\nEND\r\n' % (scene, zit_rel)
    open(out_path, 'wb').write(text.encode('latin1'))


def add_listing(mod, name, folder):
    """mod/levels.txt, one "Name | FOLDER" a line, the folder listed once."""
    path = os.path.join(mod, 'levels.txt')
    lines = []
    if os.path.exists(path):
        lines = [l for l in open(path, encoding='latin1').read().splitlines()
                 if l.split('|')[-1].strip().lower() != folder.lower()]
    lines.append('%s | %s' % (name, folder))
    open(path, 'w', encoding='latin1', newline='\r\n').write('\n'.join(lines) + '\n')


def main(argv):
    if len(argv) < 6 or argv[4] not in ('--as', '--add'):
        print(__doc__)
        return 2
    game, level, mod, mode, arg = argv[1:6]
    tag = 'ai' if os.path.exists(os.path.join(game, 'media', 'assets', 'levels', 'MOVIE')) else 'xxx'
    src = os.path.join(game, 'media', 'assets', 'levels', level)
    folder = '%s_%s' % (tag, level.lower())
    dst = os.path.join(mod, 'media', 'assets', 'levels', folder)
    print('%s -> %s' % (src, dst))
    convert_level(src, dst)
    zit = next(n for n in os.listdir(dst) if n.upper().endswith('.ZIT'))
    rel = 'assets\\levels\\%s\\%s' % (folder, zit)
    here = os.path.dirname(os.path.abspath(__file__))
    game_media = os.path.join(here, '..', '..', 'game', 'media')
    if mode == '--as':
        scene_file(game_media, arg, rel, os.path.join(mod, 'media', 'Scene.txt'))
        print('  Scene.txt: %s -> %s' % (arg, rel))
    else:
        add_scene(game_media, folder, rel, os.path.join(mod, 'media', 'Scene.txt'))
        add_listing(mod, arg, folder)
        print('  levels.txt: %s (scene %s)' % (arg, folder))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))

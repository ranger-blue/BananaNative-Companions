#!/usr/bin/env python3
"""Write a companion's number tables from the game's own files, so that nobody has to keep them by hand.

    scripts/game_tables.py mario-kart-8 "Mario Kart 8 Deluxe.nx"            write the header
    scripts/game_tables.py wonder adb:/storage/…/Wonder.nx --check          compare only, from a connected device

Needs the BananaNative checkout next to this one (dm/tools/nx.py) and, for Mario Kart 8, `pip install unicorn`.
"""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

GAMES = Path(__file__).resolve().parents[1] / "packages"
sys.path.insert(0, str(GAMES.parents[1] / "BananaNative/dm/tools"))


# Files

class Game:
    """The files of the newest version in an .nx archive."""

    def __init__(self, path):
        import nx
        self.nx = nx.Nx(remote(path[4:]) if path.startswith("adb:") else path)
        top = [name for name, _ in self.nx.children("")]
        updates = [name for name, _ in self.nx.children(self.nx.find("update"))] if "update" in top else []
        addons = [f"addon/{name}/" for name, _ in self.nx.children(self.nx.find("addon"))] if "addon" in top else []
        self.roots = [f"update/{max(updates, key=int)}/"] * bool(updates) + ["base/"] * ("base" in top) + addons

    def read(self, path):
        for root in self.roots:
            try:
                node = self.nx.find(root + path)
            except (FileNotFoundError, KeyError):
                continue
            with self.nx.open(node) as f:
                return f.read()
        raise FileNotFoundError(path)

    def list(self, path):
        return {name for root in self.roots[:1] for name, _ in self.nx.children(self.nx.find(root + path))}


def remote(path, step=1 << 20):
    """Read an archive on a connected device piece by piece into a sparse temporary file."""
    import nup
    import nx
    size = int(subprocess.check_output(["adb", "shell", f'stat -c %s "{path}"'], stdin=subprocess.DEVNULL))
    copy = tempfile.NamedTemporaryFile(suffix=".nx")
    copy.truncate(size)
    inode, have, local = os.fstat(copy.fileno()).st_ino, set(), nup.pread

    def pread(fd, n, offset):
        if n and os.fstat(fd).st_ino == inode:
            for k in range(offset // step, (min(offset + n, size) - 1) // step + 1):
                if k in have:
                    continue
                data = subprocess.check_output(
                    ["adb", "exec-out", f'dd if="{path}" bs={step} skip={k} count=1 2>/dev/null'], stdin=subprocess.DEVNULL)
                if len(data) != min(step, size - k * step):
                    raise OSError("The device sent an incomplete piece")
                os.pwrite(copy.fileno(), data, k * step)
                have.add(k)
        return local(fd, n, offset)
    nup.pread = nx.pread = pread
    remote.copy = copy   # deleted when the script ends
    return copy.name


def yaz0(d):
    if d[:4] != b"Yaz0":
        return d
    size, out, p = struct.unpack_from(">I", d, 4)[0], bytearray(), 16
    while len(out) < size:
        flags = d[p]
        p += 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if flags >> bit & 1:
                out.append(d[p])
                p += 1
                continue
            back, n = ((d[p] & 15) << 8 | d[p + 1]) + 1, d[p] >> 4
            p += 2
            if n:
                n += 2
            else:
                n = d[p] + 18
                p += 1
            for _ in range(n):
                out.append(out[-back])
    return bytes(out)


def zstd(d):
    return subprocess.run(["zstd", "-dcq"], input=d, stdout=subprocess.PIPE, check=True).stdout


def archive(d):
    """(name, bytes) of every file in a SARC. Some archives leave the names out."""
    head, data = struct.unpack_from("<H", d, 4)[0], struct.unpack_from("<I", d, 12)[0]
    count = struct.unpack_from("<H", d, head + 6)[0]
    names = head + 12 + 16 * count + 8
    for i in range(count):
        _, attr, start, end = struct.unpack_from("<4I", d, head + 12 + 16 * i)
        at = names + 4 * (attr & 0xffffff)
        yield d[at:d.index(b"\0", at)].decode() if attr >> 24 else "", d[data + start:data + end]


def textures(d):
    """Names in a BNTX file, without the mark of the compression used."""
    count, table = struct.unpack_from("<I", d, 0x24)[0], struct.unpack_from("<Q", d, 0x28)[0]
    for i in range(count):
        name = struct.unpack_from("<Q", d, struct.unpack_from("<Q", d, table + 8 * i)[0] + 0x60)[0]
        yield d[name + 2:name + 2 + struct.unpack_from("<H", d, name)[0]].decode().split("^")[0]


def pictures_by_frame(d):
    """The texture each pane shows at each frame of a layout animation: {pane: {frame: texture}}."""
    result, p = {}, struct.unpack_from("<H", d, 6)[0]
    while p + 8 <= len(d):
        kind, size = d[p:p + 4], struct.unpack_from("<I", d, p + 4)[0]
        if kind == b"pai1":
            count, panes, table = struct.unpack_from("<HHI", d, p + 12)
            at = p + 20
            names = [d[at + o:d.index(b"\0", at + o)].decode().split("^")[0] for o in struct.unpack_from(f"<{count}I", d, at)]
            for pane in struct.unpack_from(f"<{panes}I", d, p + table):
                pane += p
                title = d[pane:pane + 28].split(b"\0")[0].decode()
                for tag in struct.unpack_from(f"<{d[pane + 28]}I", d, pane + 32):
                    tag += pane
                    if d[tag:tag + 4] != b"FLTP":
                        continue
                    for entry in struct.unpack_from(f"<{d[tag + 4]}I", d, tag + 8):
                        entry += tag
                        keys, first = struct.unpack_from("<HxxI", d, entry + 4)
                        for k in range(keys):
                            frame, value = struct.unpack_from("<fH", d, entry + first + 8 * k)
                            result.setdefault(title, {})[round(frame)] = names[value]
        p += size
    return result


def messages(d):
    """Label -> text of an MSBT file, without control codes."""
    p, labels, texts = 32, {}, []
    while p + 16 <= len(d):
        kind, size = d[p:p + 4], struct.unpack_from("<I", d, p + 4)[0]
        q = p + 16
        if kind == b"LBL1":
            for i in range(struct.unpack_from("<I", d, q)[0]):
                count, at = struct.unpack_from("<II", d, q + 4 + 8 * i)
                at += q
                for _ in range(count):
                    n = d[at]
                    labels[d[at + 1:at + 1 + n].decode()] = struct.unpack_from("<I", d, at + 1 + n)[0]
                    at += 5 + n
        elif kind == b"TXT2":
            count = struct.unpack_from("<I", d, q)[0]
            at = [*struct.unpack_from(f"<{count}I", d, q + 4), size]
            for a, b in zip(at, at[1:]):
                units, text, i = struct.unpack_from(f"<{(b - a) // 2}H", d, q + a), "", 0
                while i < len(units):
                    if units[i] == 14:
                        i += 4 + units[i + 3] // 2
                        continue
                    if units[i] == 15:
                        i += 3
                        continue
                    text += chr(units[i]) if units[i] else ""
                    i += 1
                texts.append(text)
        p = q + size + 15 & ~15
    return {label: texts[i] for label, i in labels.items()}


def byml(d):
    def at(o):
        return struct.unpack_from("<I", d, o)[0]

    def strings(o):
        n = at(o) >> 8 if o else 0
        return [d[o + at(o + 4 + 4 * i):o + at(o + 8 + 4 * i) - 1].decode() for i in range(n)]
    keys, values = strings(at(4)), strings(at(8))

    def value(kind, v):
        if kind == 0xa0:
            return values[v]
        if kind in (0xc0, 0xc1, 0x20):
            return node(v)
        if kind == 0xd0:
            return bool(v)
        if kind == 0xd1:
            return v - (v >> 31 << 32)
        if kind == 0xd2:
            return struct.unpack("<f", struct.pack("<I", v))[0]
        return v if kind == 0xd3 else None

    def node(o):
        kind, n = d[o], at(o) >> 8
        if kind == 0xc0:
            base = o + 4 + (n + 3 & ~3)
            return [value(d[o + 4 + i], at(base + 4 * i)) for i in range(n)]
        if kind == 0x20:   # keyed by hash, kinds after the pairs
            return {at(o + 4 + 8 * i): value(d[o + 4 + 8 * n + i], at(o + 8 + 8 * i)) for i in range(n)}
        return {keys[at(o + 4 + 8 * i) & 0xffffff]: value(d[o + 7 + 8 * i], at(o + 8 + 8 * i)) for i in range(n)}
    return node(at(12))


def hashed(s, m=0xffffffff):
    """MurmurHash3, 32 bits, as the game names its enum values."""
    d, h = s.encode(), 0

    def mix(k):
        k = k * 0xcc9e2d51 & m
        return (k << 15 | k >> 17) * 0x1b873593 & m
    for i in range(0, len(d) & ~3, 4):
        h ^= mix(int.from_bytes(d[i:i + 4], "little"))
        h = ((h << 13 | h >> 19) & m) * 5 + 0xe6546b64 & m
    h ^= mix(int.from_bytes(d[len(d) & ~3:], "little")) ^ len(d)
    for shift, k in ((16, 0x85ebca6b), (13, 0xc2b2ae35)):
        h = (h ^ h >> shift) * k & m
    return h ^ h >> 16


def lz4(d, size):
    out, i = bytearray(), 0

    def more(n):
        nonlocal i
        while n >= 15 and (n - 15) % 255 == 0:
            n += d[i]
            i += 1
            if d[i - 1] != 255:
                break
        return n
    while i < len(d):
        token = d[i]
        i += 1
        n = more(token >> 4)
        out += d[i:i + n]
        i += n
        if i >= len(d):
            break
        back = d[i] | d[i + 1] << 8
        i += 2
        n, start = more(token & 15) + 4, len(out) - back
        while n:   # an overlapping copy repeats itself
            piece = out[start:start + min(n, back)]
            out += piece
            n -= len(piece)
            start += len(piece)
    if len(out) != size:
        raise ValueError("Damaged program")
    return out


class Program:
    """A game's main program in memory. run() executes one function that only fills in a table."""
    BASE, HEAP, STACK = 0x80000000, 0x200000000, 0x300000000

    def __init__(self, nso):
        flags = struct.unpack_from("<I", nso, 12)[0]
        segments = [struct.unpack_from("<III", nso, 16 + 16 * i) for i in range(3)]
        packed = struct.unpack_from("<III", nso, 0x60)
        self.build = nso[0x40:0x60].hex()
        self.image = image = bytearray(max(at + size for _, at, size in segments))
        for i, (start, at, size) in enumerate(segments):
            piece = nso[start:start + packed[i]]
            image[at:at + size] = lz4(piece, size) if flags >> i & 1 else piece[:size]
        self.plain = bytes(image)
        head, tags = struct.unpack_from("<I", image, 4)[0], {}
        p = head + struct.unpack_from("<i", image, head + 4)[0]
        while True:
            tag, value = struct.unpack_from("<qQ", image, p)
            p += 16
            if not tag:
                break
            tags[tag] = value
        for start, size in ((tags[7], tags[8]), (tags.get(23, 0), tags.get(2, 0))):
            for r in range(start, start + size, 24):
                at, info, add = struct.unpack_from("<QQq", image, r)
                if info & 0xffffffff == 0x403:
                    struct.pack_into("<Q", image, at, self.BASE + add)
                elif info & 0xffffffff in (0x101, 0x401, 0x402):
                    symbol = struct.unpack_from("<Q", image, tags[6] + 24 * (info >> 32) + 8)[0]
                    struct.pack_into("<Q", image, at, self.BASE + symbol + add if symbol else 0)

    def run(self, start):
        import unicorn
        from unicorn import arm64_const as reg
        self.cpu = cpu = unicorn.Uc(unicorn.UC_ARCH_ARM64, unicorn.UC_MODE_ARM)
        size = len(self.image) + 0xfff & ~0xfff
        for at, n in ((self.BASE, size + 0x1000), (self.HEAP, 1 << 24), (self.STACK, 1 << 20)):
            cpu.mem_map(at, n)
        cpu.mem_write(self.BASE, bytes(self.image))
        cpu.reg_write(reg.UC_ARM64_REG_CPACR_EL1, 3 << 20)
        top = self.HEAP

        def memory(n):
            nonlocal top
            top += n + 0x4f & ~15
            return top - (n + 0x4f & ~15)

        def step(cpu, at, _, __):
            word = struct.unpack("<I", cpu.mem_read(at, 4))[0]
            call = word >> 26 == 0x25
            if not call and word & 0xfffffc1f != 0xd63f0000:
                return
            # The builders call only to get memory: operator new(size) or heap->alloc(size, alignment).
            n = cpu.reg_read(reg.UC_ARM64_REG_X0 if call else reg.UC_ARM64_REG_X1)
            cpu.reg_write(reg.UC_ARM64_REG_X0, memory(n if n < 1 << 20 else 64))
            cpu.reg_write(reg.UC_ARM64_REG_PC, at + 4)
        cpu.hook_add(unicorn.UC_HOOK_CODE, step)
        self.object, end = memory(0x4000), self.BASE + size
        cpu.reg_write(reg.UC_ARM64_REG_X0, self.object)
        cpu.reg_write(reg.UC_ARM64_REG_X1, memory(0x1000))
        cpu.reg_write(reg.UC_ARM64_REG_SP, self.STACK + (1 << 19))
        cpu.reg_write(reg.UC_ARM64_REG_X30, end)
        cpu.emu_start(self.BASE + start, end, count=1 << 21)
        if cpu.reg_read(reg.UC_ARM64_REG_PC) != end:
            raise ValueError("A table builder did not finish")
        return self

    def ints(self, at, count):
        return struct.unpack(f"<{count}i", self.cpu.mem_read(at, 4 * count))

    def list(self, offset, text=False):
        """The array the object holds at offset: its length, then a pointer to it."""
        count, _, *at = struct.unpack("<iiQ", self.cpu.mem_read(self.object + offset, 16))
        if not text:
            return self.ints(at[0], count)
        found = []
        for p in struct.unpack(f"<{count}Q", self.cpu.mem_read(at[0], 8 * count)):
            data = bytes(self.cpu.mem_read(p, 64))
            found.append(data[:data.index(b"\0")].decode())
        return found


# Headers

def quoted(s):
    return "NULL" if s is None else json.dumps(s, ensure_ascii=False)


def rows(items):
    return "".join("    {" + ",".join(quoted(x) if x is None or isinstance(x, str) else str(x) for x in item) + "},\n"
                   for item in items)


def mario_kart_8(game):
    main = Program(game.read("exefs/main"))
    if not main.build.startswith("158c0c7399aabd7bf83795c2ef3484c7"):
        sys.exit("The table addresses are for version 4.0.1. This is build " + main.build)

    def shelf(part, name):
        for inner, data in archive(game.read(f"romfs/UI/cmn/{part}.sarc")):
            if inner == name:
                files = [data for _, data in archive(yaz0(data))]
                frames = {}
                for d in files:
                    if d[:4] == b"FLAN":
                        for pane, shown in pictures_by_frame(d).items():
                            if len(shown) > len(frames.get(pane, {})):
                                frames[pane] = shown
                return {t for d in files if d[:4] == b"BNTX" for t in textures(d)}, frames
        raise FileNotFoundError(name)
    text = next(messages(d) for name, d in archive(game.read("romfs/UI/USen/message.sarc")) if name == "Common.msbt")

    def label(number):
        return text[str(number)].replace("'", "’").strip()

    # The first entry of the drivers and parts is a sample. Later IDs in the list are for single colours.
    main.run(0x412b5c)
    faces, _ = shelf("common", "cm_L_CharaIcon_00.szs")
    drivers = []
    for asset, number in list(zip(main.list(0x78, True), main.list(0x88)))[1:]:
        colours = sum(bool(re.fullmatch(rf"tc_MapChara_{asset}\d\d", t)) for t in faces)
        drivers.append((asset if colours or f"tc_MapChara_{asset}" in faces else "", label(number), colours))

    main.run(0x40c5f4)
    files, (small, _) = game.list("romfs/UI/cmn/menu"), shelf("menu", "mn_L_KartParts_00.szs")
    kinds = []
    for kind, names, numbers in (("bodies", 0x88, 0xb8), ("tires", 0x98, 0xc8), ("gliders", 0xa8, 0xd8)):
        parts = []
        for name, number in list(zip(main.list(names, True), main.list(numbers)))[1:]:
            asset = next(a for a in (name, name + "_Mro", name + "_00")
                         if f"tc_KP_{a}^l.bntx" in files or f"tc_KP_{a}" in small)
            parts.append((asset, label(number)))
        kinds.append((kind, parts))

    # 24 cups of 8 slots: course, message of the console prefix or -1, message of the name, flag
    main.run(0x3f96b0)
    slots, named, order = main.ints(main.object, 24 * 32), {}, []
    for cup in range(24):
        order.append([slots[32 * cup + 4 * i] for i in range(4)])
        for i in range(4):
            course, prefix, name = slots[32 * cup + 4 * i:32 * cup + 4 * i + 3]
            named[course] = (label(prefix) + " " if prefix >= 0 else "") + label(name)
    main.run(0x417908)
    pictures = main.list(0x78, True)[1:]
    folders = next(re.finditer(rb"Invalid ,Gu_Menu ,[^\0]*", main.plain))[0].decode().replace(" ", "").split(",")[1:]
    first, last = folders.index("Gu_MarioCircuit"), len(folders) - 1
    by_picture = {pictures[c]: name for c, name in named.items()}   # one course has a folder for each season
    courses = [(folders[c], pictures[c].removesuffix("_00"), by_picture.get(pictures[c])) for c in range(first, last + 1)]

    _, frames = shelf("menu", "mn_L_Trophy_00.szs")   # gold, silver and bronze of each cup from frame 1
    cups = []
    for i, course in enumerate(order):
        name = label(1301 + i if i < 12 else 11601 + i - 12).removesuffix(" Cup")
        trophy = frames["P_TrophyIcon_00"][3 * i + 1].removesuffix("_Gold_00")
        cups.append((trophy, name, "{" + ",".join(map(str, course)) + "}"))

    _, frames = shelf("race", "rc_L_ItemBox_00.szs")
    items = [re.sub(r"^\w\w_Item_|_\d\d$", "", frames["P_Item_00"][f]) for f in main.plain[0xf26ccc:0xf26ccc + 23]]

    out = f"""#pragma once
// Written by scripts/game_tables.py from the game's own tables (build {main.build[:16]}). Do not edit.

typedef struct {{ const char *asset,*label; int looks; }} Driver;
static const Driver drivers[]={{
{rows(drivers)}}};

enum {{ FIRST_COURSE={first}, LAST_COURSE={last}, BABY_PARK={folders.index("Dgc_BabyPark")}, CUPS={len(cups)} }};
typedef struct {{ const char *folder,*picture,*label; }} CourseName;   // battle courses have no label
static const CourseName courses[]={{
{rows(courses)}}};

typedef struct {{ const char *trophy,*label; int courses[4]; }} Cup;
static const Cup cups[CUPS]={{
"""
    out += "".join(f'    {{"{a}","{b}",{c}}},\n' for a, b, c in cups) + "};\n"
    out += "\n// Kart parts by kind and index, as in the save.\ntypedef struct { const char *asset,*label; } PartName;\n"
    for kind, parts in kinds:
        out += f"static const PartName {kind}[]={{\n{rows(parts)}}};\n"
    out += f"\n// The picture of each item number in the item box.\nenum {{ ITEMS={len(items)} }};\nstatic const char *const items[ITEMS]={{\n"
    return "0400152000022000/names.h", out + "    " + ",".join(map(quoted, items)) + "\n};\n"


def wonder(game):
    """Number and icon of each badge on the checklist, matched by its English name."""
    folder = GAMES / "040015100B514001"
    pages = json.loads((folder / "panel.json").read_text())["pages"]
    checklist = [row[0] for page in pages for row in page.get("rows", [])]
    text = next(messages(d) for name, d in archive(zstd(game.read("romfs/Mals/USen.Product.121.sarc.zs")))
                if name == "GameMsg/Name_Badge.msbt")

    def badges(build):
        for name, d in archive(zstd(game.read(f"romfs/Pack/Bootup.{build}.pack.zs"))):
            if "BadgeInfoParam" in name:
                return {text[badge["NameLabel"]]: badge for badge in byml(d)["BadgeInfoTable"]}
    first, second = badges("Nin_NX_NVN"), badges("Nin_Ounce_NVN2")
    ids = {hashed(f"BadgeId{i:02d}"): i for i in range(100)}
    out = """#pragma once
// Written by scripts/game_tables.py from the game's BadgeInfoParam, in the order of the checklist in panel.json. Do not edit.
static const struct { int id; const char *icon; } badges[]={
"""
    for name in checklist:
        badge = (first if name in first else second)[name]
        number = badge["Id"]
        number = int(number[7:]) if isinstance(number, str) else ids[number & 0xffffffff]
        icon = re.search(r"IconBadge(\w+)\.", badge["IconTexturePath"])[1]
        if name in first:
            out += f'    {{{number},"{icon}"}},   // {name}\n'
        else:
            out += f"#ifndef SWITCH_TITLE\n    {{{number},NULL}},   // {name}. Its icon is in the add-on data, which modules cannot read.\n#endif\n"
    return "040015100B514001/badge_ids.h", out + "};\n"


GENERATORS = {"mario-kart-8": mario_kart_8, "wonder": wonder}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("game", choices=GENERATORS)
    parser.add_argument("archive", help="the game as .nx, or adb:<path> on a connected device")
    parser.add_argument("--check", action="store_true", help="compare with the checked-in header instead of writing it")
    args = parser.parse_args()
    name, header = GENERATORS[args.game](Game(args.archive))
    target = GAMES / name
    if args.check:
        old = target.read_text().splitlines() if target.exists() else []
        new = header.splitlines()
        import difflib
        changes = list(difflib.unified_diff(old, new, "checked in", "game", lineterm="", n=0))
        print("\n".join(changes) or f"{name} matches the game")
        sys.exit(bool(changes))
    target.write_text(header)
    print("Wrote", target)


if __name__ == "__main__":
    main()

"""Companion metadata, archive and module gates. No game files or downloaded code required."""
from pathlib import Path
import json
import zipfile
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
DM = ROOT.parent / 'BananaNative/dm'
sys.path.insert(0, str(ROOT / 'scripts'))
import make_companion
from make_companion import build, has_reader, reader
from layouts import SHAPES
from portable import panel


def crosses(a, b):
    """Whether two rectangles share more than a sliver"""
    return min(a[0]+a[2], b[0]+b[2])-max(a[0], b[0]) > 1 and min(a[1]+a[3], b[1]+b[3])-max(a[1], b[1]) > 1


def targets(page):
    """Touch areas by what they do"""
    return {(w["on_tap"], w.get("payload"), w.get("need_bind")): w["rect"] for w in page["widgets"] if "on_tap" in w}


def collisions(page):
    """Pairs of touches that share a spot, with the conditions that show them"""
    spots = sorted(targets(page).items(), key=str)
    return {(a, b) for i, (a, r) in enumerate(spots) for b, s in spots[:i] if a[:2] != b[:2] and crosses(r, s)}


class Companions(unittest.TestCase):
    def check_bar(self, layout, where):
        """Android draws its swipe-up bar over the bottom edge, so nothing to read or tap may be there."""
        for page in layout["pages"]:
            for widget in page["widgets"]:
                if ("on_tap" in widget or widget["type"] in ("label", "value", "button")) and "y_bind" not in widget:
                    x, y, w, h = widget["rect"]
                    self.assertLessEqual(y+h, layout["canvas_h"]*(1-1/30), (where, page["id"], widget))

    def check_layouts(self, manifest, views=()):
        """Every other shape offers the same pages and touches, all inside its canvas and apart from each other."""
        layouts = manifest["layouts"]
        shapes = [round(l["canvas_w"]/l["canvas_h"], 2) for l in layouts]
        self.assertEqual(shapes, [round(a/b, 2) for a, b in SHAPES])
        self.check_bar(manifest, manifest.get("title_id"))
        for layout in layouts:
            wide, high = layout["canvas_w"], layout["canvas_h"]
            self.check_bar(layout, f"{manifest.get('title_id')} {wide}x{high}")
            self.assertEqual([p["id"] for p in layout["pages"]], [p["id"] for p in manifest["pages"]])
            for page, base in zip(layout["pages"], manifest["pages"]):
                where = f"{manifest.get('title_id')} {page['id']} {wide}x{high}"
                self.assertEqual(set(targets(page)), set(targets(base)), where)
                # Views that share a spot on the default canvas take turns, so they may meet elsewhere too.
                def view(spot):
                    return next((v for v in views if (spot[2] or "").startswith(v)), None)
                turns = {frozenset((a[2], b[2])) for a, b in collisions(base) if a[2] != b[2]}
                self.assertEqual({(a, b) for a, b in collisions(page)-collisions(base) if frozenset((a[2], b[2])) not in turns
                                  and not (view(a) and view(b) and view(a) != view(b))}, set(), where)
                for widget in page["widgets"]:
                    x, y, w, h = widget["rect"]
                    self.assertTrue(w > 0 and h > 0, (where, widget))
                    if "on_tap" in widget or (widget["type"] in ("label", "value", "button", "game_view", "map") and "x_bind" not in widget):
                        self.assertTrue(x >= -.5 and y >= -.5 and x+w <= wide+.5 and y+h <= high+.5, (where, widget))
                    if widget["type"] == "game_view":   # the crop keeps its shape
                        left, top, right, bottom = widget["src_rect"]
                        self.assertAlmostEqual(w/h, (right-left)*16/((bottom-top)*9), 1, where)

    def test_catalog(self):
        rows = json.loads((ROOT / "catalog.json").read_text())
        paths = sorted((ROOT / "packages").glob("*/panel.json"))
        self.assertEqual([row["title_id"] for row in rows], [p.parent.name for p in paths])
        for row, path in zip(rows, paths):
            spec = json.loads(path.read_text())
            self.assertEqual(ROOT / row["path"], path.parent)
            self.assertEqual(row["name"], spec["name"])
            self.assertEqual(row["portable"], not spec.get("native_only"))
            plan = reader(path.parent)
            self.assertEqual(row.get("native_build"), plan.get("BUILD"))
            self.assertEqual(row.get("switch_native_build"), plan.get("SWITCH_BUILD"))
            self.assertTrue(row["portable"] or plan)
            self.assertEqual(row.get("switch_title"), spec.get("switch_title"))
            # The pair differs only in the console digit and the program index.
            if "switch_title" in row:
                self.assertEqual(row["switch_title"], "01" + row["title_id"][2:-1] + "0")

    def check_panel(self, manifest):
        self.check_layouts(manifest)
        self.assertLess(len(json.dumps(manifest)), 4 << 20)
        actions = manifest["actions"]
        pages = {p["id"] for p in manifest["pages"]}
        known = {"@flag:" + name for name in manifest["flags"]} | {d["name"] for d in manifest["derived"]}
        known |= {"view_custom:" + w["id"] for p in manifest["pages"] for w in p["widgets"] if w["type"] == "game_view"}
        self.assertLess(len(known), 4096)
        for action in actions.values():
            # A portable panel only turns pages, keeps marks and re-aims its lens. It never presses a button.
            self.assertIn(action["kind"], ("page", "flag", "set_value", "view_reset"))
            if action["kind"] == "page":
                self.assertIn(action["page"], pages)
            elif action["kind"] != "view_reset":
                self.assertIn(action["flag"], manifest["flags"])
        used = set()
        for page in manifest["pages"]:
            for widget in page["widgets"]:
                x, y, w, h = widget["rect"]
                self.assertTrue(w > 0 and h > 0, widget)
                if "on_tap" in widget:
                    self.assertIn(widget["on_tap"], actions)
                    self.assertTrue(0 <= x and x+w <= 1240 and 0 <= y and y+h <= 1080, widget)
                    used.add(widget["on_tap"])
                for key in ("bind", "need_bind", "hide_bind", "text_bind"):
                    if key in widget:
                        self.assertIn(widget[key], known)
                if widget["type"] == "game_view":
                    x, y, right, bottom = widget["src_rect"]
                    self.assertTrue(0 <= x < right <= 1 and 0 <= y < bottom <= 1)
        self.assertEqual(used, set(actions))

    def test_panels(self):
        profiles = list((ROOT / "packages").glob("*/panel.json"))
        self.assertTrue(profiles)
        with tempfile.TemporaryDirectory() as work:
            for profile in profiles:
                title = profile.parent.name
                if json.loads(profile.read_text()).get('native_only'):
                    with self.assertRaisesRegex(ValueError, 'NDK'):
                        build(title, Path(work) / 'invalid.zip')
                    continue
                other = json.loads(profile.read_text()).get("switch_title")
                files = {"package.json", "dualscreen/manifest.json"}
                path = Path(work) / (title + ".dsmod.zip")
                self.assertEqual(build(title, path)["editions"], [title] + [other] * bool(other))
                with zipfile.ZipFile(path) as z:
                    # The Switch 2 version is at the root, the original one is a whole package in its own folder.
                    folder = f"editions/{other}/"
                    self.assertEqual(set(z.namelist()), files | {folder + name for name in files if other})
                    manifest = json.loads(z.read("dualscreen/manifest.json"))
                    twin = json.loads(z.read(folder + "dualscreen/manifest.json")) if other else None
                    self.assertEqual(json.loads(z.read("package.json"))["title_id"], title)
                    if other:
                        self.assertEqual(json.loads(z.read(folder + "package.json"))["title_id"], other)
                self.assertEqual(manifest["title_id"], title)
                if other:
                    path = Path(work) / (other + ".dsmod.zip")
                    build(other, path, only=True)
                    with zipfile.ZipFile(path) as z:
                        self.assertEqual(set(z.namelist()), files)
                        self.assertEqual(json.loads(z.read("dualscreen/manifest.json")), twin)
                    gone = json.loads(profile.read_text()).get("switch_2_only")
                    if gone:
                        names = [{w.get("text") for p in m["pages"] for w in p["widgets"]} for m in (manifest, twin)]
                        self.assertTrue(names[0] >= set(gone))
                        self.assertFalse(names[1] & set(gone))
                        self.check_panel(twin)
                    else:
                        self.assertEqual(twin, dict(manifest, title_id=other))
                    if "SWITCH_BUILD" not in reader(profile.parent):
                        with self.assertRaisesRegex(ValueError, "Switch 2"):
                            build(other, Path(work) / "invalid.zip", ndk=Path(work), only=True)
                self.check_panel(manifest)

    def test_one_edition_reader(self):
        """A reader for the original game only: the Switch 2 version at the root keeps the portable panel."""
        def compiled(profile, ndk, title):
            plan = reader(profile)
            return plan["panel"](switch=True), plan["SWITCH_BUILD"], b"reader"
        title, other = "0400152000022000", "0100152000022000"
        self.assertEqual((has_reader(title), has_reader(other)), (False, True))
        with tempfile.TemporaryDirectory() as work:
            with self.assertRaisesRegex(ValueError, "original"):
                build(title, Path(work) / "invalid.zip", ndk=Path(work), only=True)
            path = Path(work) / "both.zip"
            with mock.patch.object(make_companion, "native_panel", compiled):
                self.assertEqual(build(title, path, ndk=Path(work))["editions"], [title, other])
            with zipfile.ZipFile(path) as z:
                folder = f"editions/{other}/"
                module = f"modules/android-arm64-v8a/{other}.so"
                self.assertEqual(set(z.namelist()), {"package.json", "dualscreen/manifest.json", folder+"package.json",
                                                     folder+"dualscreen/manifest.json", folder+"dualscreen/"+module, "LICENSE-zstd.txt"})
                self.assertNotIn("module", json.loads(z.read("package.json")))
                mine = json.loads(z.read(folder + "package.json"))
                self.assertEqual(mine["module"]["build_ids"], ["158C0C7399AABD7B"])
                self.assertEqual(mine["module"]["libraries"]["android-arm64-v8a"]["path"], module)

    def test_tally(self):
        colors = dict.fromkeys("paper card ink soft line accent on_accent mark on_mark".split(), "#ffffff")
        rows = [["One", "", 2, 1], ["Two", "Note", 1, 5, "5 Moons"]]
        page = dict(tab="List", kind="checklist", rows=rows, unit="left", done="Done")
        made = panel(dict(theme=dict(colors, decor=["dots", "#000000", "#000000"]), pages=[page]))
        left, done = made["derived"]
        self.assertEqual(left["add"], 7)
        self.assertEqual(left["terms"], [["@flag:p0_0_0", -1], ["@flag:p0_0_1", -1], ["@flag:p0_1_0", -5]])
        self.assertEqual((done["cmp"], done["a"], done["b"]), ("eq", left["name"], 0))

    @unittest.skipUnless(shutil.which('cc'), 'C compiler required')
    def test_native_panels(self):
        jobs = []
        for profile in (ROOT / 'packages').glob('*/companion.py'):
            plan = reader(profile.parent)
            self.assertTrue('BUILD' in plan or 'SWITCH_BUILD' in plan)
            if 'BUILD' in plan:
                jobs.append((profile, plan, plan['BUILD'], profile.parent.name, {}, []))
            if 'SWITCH_BUILD' in plan:
                title = json.loads(profile.with_name('panel.json').read_text())['switch_title']
                jobs.append((profile, plan, plan['SWITCH_BUILD'], title, dict(switch=True), [f'-DSWITCH_TITLE=UINT64_C(0x{title})']))
        for profile, plan, main, title, options, defines in jobs:
            self.assertIn(main.lower(), (DM / 'games' / title / 'game.tsv').read_text())
            layout = json.loads(json.dumps(plan['panel'](**options)))
            self.check_layouts(dict(layout, title_id=title), plan.get("VIEWS", ()))
            self.assertLessEqual({a['kind'] for a in layout['actions'].values()}, {'page', 'module', 'view_reset'})
            for page in layout['pages']:
                for widget in page['widgets']:
                    self.assertNotEqual(widget['type'], 'game_view')
                    if 'on_tap' in widget:
                        self.assertIn(widget['on_tap'], layout['actions'])
            with tempfile.TemporaryDirectory() as work:
                exe = Path(work) / 'reader'
                subprocess.run(['cc', '-std=gnu11', '-Wall', '-Werror', '-I', DM / 'host/android', *defines,
                                profile.parent / ('test_' + plan['SOURCE']), '-lm', '-lz', '-o', exe], check=True)
                subprocess.run([exe], check=True)


if __name__ == '__main__':
    unittest.main()

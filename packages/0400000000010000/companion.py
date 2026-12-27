"""Travel brochure for the Odyssey: kingdoms, the map with its Moons, the Crazy Cap stores and Mario's moves."""
import json
from pathlib import Path

from layouts import Book, Flow, Grid, Page, Part

BUILD = "DFC5BB2D13BDDAB19E37F703DC40DFF8"
SWITCH_BUILD = "B424BE150A8E7D78701CBE7A439D9EBF"
SOURCE = "odyssey.c"
PAPER, CARD, SHADE, LINE = "#f4e7cd", "#fffaf0", "#f0dfbd", "#dbc7a4"
INK, SOFT, RED, WHITE = "#27304a", "#75654f", "#d8293a", "#ffffff"
GOLD, MINT, PURPLE, DUST = "#f0a51c", "#23784f", "#8a3fc4", "#e8d2ac"
TABS = [("kingdoms", "Kingdoms"), ("map", "Map"), ("stores", "Crazy Cap"), ("moves", "Moves")]
HERE = Path(__file__).parent
ROWS, CELLS, STORES, GOODS, SCALE = 14, 12, 13, 10, 1000


def panel(switch=False):
    actions = {name: dict(kind="page", page=name) for name, _ in TABS}
    actions |= {name: dict(kind="module", action=name) for name in ("world", "turn", "store", "page", "row", "spot", "names", "missing")}
    out = []
    ready = dict(need_bind="ready")

    def when(key):
        return dict(need_bind=key, hide_bind="ready", hide_eq=0)

    def box(x, y, w, h, bg, **kw):
        out.append(dict(type="rect", rect=[x, y, w, h], bg=bg, **kw))

    def text(x, y, w, h, s, size, color=INK, **kw):
        if s.startswith("$"):
            kw["bind_text"], s = s[1:], ""
        out.append(dict(type="label", rect=[x, y, w, h], text=s, text_scale=size, color=color, **kw))

    def picture(x, y, w, h, src, **kw):
        kw |= dict(src_bind=src[1:]) if src.startswith("$") else dict(src="module:"+src)
        out.append(dict(type="image", rect=[x, y, w, h], **kw))

    def coin(cx, cy, size, src, **kw):
        picture(cx-size*48/114, cy-size/2, size*96/114, size, src, **kw)    # the icon cells are taller than wide

    def card(x, y, w, h, **kw):
        box(x, y, w, h, LINE, **kw)
        box(x+2, y+2, w-4, h-4, CARD, **kw)

    def back(w, h):
        box(0, 0, w, h, PAPER, cover=True)
        for k in range(1, -(-w//124)):
            box(k*124, 0, 2, h, SHADE)
        for k in range(1, -(-h//124)):
            box(0, k*124, w, 2, SHADE)

    def tabs(page):
        def tab(i, x, y, w, h):
            name, label = TABS[i]
            on = name == page
            text(x, y, w, h, label, 4, WHITE if on else INK, bg=RED if on else DUST, pill=True, on_tap=name)
        return Grid((28, 24, 1184, 64), 4, 4, (190, 60), tab, gap=(12, 12), options=[4, 2], tallest=76)

    def waiting(w, h):
        k = min(w/1240, h/1080)
        gone = dict(hide_bind="ready", hide_eq=1)
        coin(w/2, h/2-90*k, 200*k, "icon_33", **gone)
        text((w-900*k)/2, h/2+40*k, 900*k, 70*k, "Waiting for a save file", 5.4*k, **gone)
        text((w-1000*k)/2, h/2+110*k, 1000*k, 50*k, "The board fills in when the game saves for the first time", 3.6*k, SOFT, **gone)

    # Kingdoms
    def totals(x, y, w, h):
        card(x, y, w, h, **ready)
        half = w/2
        picture(x+16, y+h/2-28, 56, 56, "moon_0_1", **ready)
        text(x+84, y+8, half-90, h/2-4, "$moonSum", 4.8, align="left", **ready)
        text(x+84, y+h/2+2, half+130, h/2-12, "$power", 3, SOFT, align="left", **ready)
        text(x+half, y+8, half-86, h/2-4, "$coinSum", 4.2, PURPLE, align="right", **ready)
        coin(x+w-46, y+h/2, 66, "icon_60", **ready)

    def kingdom(i, x, y, w, h):
        k = min(w/386, h/136)
        card(x, y, w, h, on_tap="world", payload=i, **ready)
        box(x, y, w, h, RED, **when(f"chosen{i}"))
        box(x+5, y+5, w-10, h-10, CARD, **when(f"chosen{i}"))
        text(x+18*k, y+10*k, w-(36+56)*k, 40*k, f"$title{i}", 4*k, align="left", **ready)
        coin(x+w-40*k, y+34*k, 48*k, "icon_44", **when(f"here{i}"))
        m = y+72*k
        picture(x+14*k, m-19*k, 38*k, 38*k, f"$moonArt{i}", **ready)
        text(x+58*k, m-20*k, 110*k, 40*k, f"$moons{i}", 3.8*k, align="left", **ready)
        coin(x+w/2+22*k, m, 48*k, f"$coinArt{i}", **when(f"hasCoins{i}"))
        text(x+w/2+50*k, m-20*k, w/2-56*k, 40*k, f"$coins{i}", 3.8*k, PURPLE, align="left", **when(f"hasCoins{i}"))
        bar, n = w-36*k, 20
        box(x+18*k, y+h-26*k, bar, 10*k, SHADE, **ready)
        for j in range(n):
            box(x+18*k+bar*j/n, y+h-26*k, bar/n, 10*k, GOLD, need_bind="ready", hide_bind=f"fill{i}", keep_min=100*(j+1)//n)
        box(x+18*k, y+h-26*k, bar, 10*k, MINT, **when(f"full{i}"))
    kingdoms = Flow(Part((28, 104, 1184, 88), totals, (720, 88), grow=0),
                    Grid((28, 204, 1184, 836), 17, 3, (270, 104), kingdom, gap=(12, 11), options=[2, 3, 4, 5, 6], tallest=170), gap=12, ways="c")

    # Map and Moons
    def heading(x, y, w, h):
        card(x, y, w, h, **ready)
        for n, (left, mark) in enumerate(((x+8, "‹"), (x+w-72, "›"))):
            text(left, y+8, 64, h-16, mark, 7, WHITE, bg=RED, pill=True, on_tap="turn", payload=n, **ready)
        text(x+80, y+6, w-160, h*.52, "$kingdom", 5, **ready)
        text(x+80, y+h*.54, w-160, h*.36, "$region", 3, SOFT, **ready)

    def chart(x, y, w, h):
        box(28, 204, 716, 716, LINE, **ready)
        picture(32, 208, 708, 708, "$mapArt", **ready)
        for d, tone in ((74, RED), (60, WHITE)):
            box(386-d/2, 562-d/2, d, d, tone, pill=True, x_bind="ringX", y_bind="ringY", x_scale=.708, y_scale=.708, **when("ring"))
        picture(386-26, 562-26, 52, 52, "$pickArt", x_bind="ringX", y_bind="ringY", x_scale=.708, y_scale=.708, **when("ring"))
        cell = 708/CELLS
        for i in range(CELLS*CELLS):
            box(32+cell*(i % CELLS), 208+cell*(i//CELLS), cell, cell, "#00000000", on_tap="spot", payload=i, **ready)

    def picked(x, y, w, h):
        card(x, y, w, h, **ready)
        text(x+18, y+8, w-36, h*.48, "$pickName", 4.2, align="left", **when("picked"))
        text(x+18, y+h*.52, w-36, h*.4, "$pickText", 3.2, SOFT, align="left", **when("picked"))
        text(x+18, y, w-36, h, "$pickText", 3.6, SOFT, need_bind="ready", hide_bind="picked", hide_eq=1)

    def counts(x, y, w, h):
        card(x, y, w, h, **ready)
        half = w/2
        picture(x+12, y+10, 44, 44, "$mapMoonArt", **ready)
        text(x+62, y+10, half-66, 44, "$mapMoons", 3.6, align="left", **ready)
        coin(x+half+28, y+32, 52, "$mapCoinArt", **when("mapHasCoins"))
        text(x+half+56, y+10, half-66, 44, "$mapCoins", 3.6, PURPLE, align="left", **when("mapHasCoins"))
        text(x+16, y+58, w-32, h-64, "$mapNote", 2.8, SOFT, align="left", **ready)

    def moon(i, x, y, w, h):
        m = y+h/2
        box(x, y, w, h, CARD, on_tap="row", payload=i, **when(f"row{i}"))
        box(x, y, w, h, "#ffe3a3", **when(f"rowPick{i}"))
        text(x+4, y, 44, h, f"$rowNo{i}", 2.9, SOFT, align="right", **when(f"row{i}"))
        size = min(40, h-6)
        picture(x+56, m-size/2, size, size, f"$rowArt{i}", **when(f"row{i}"))
        text(x+104, y, w-114, h, f"$rowName{i}", 3.3, align="left", **when(f"rowGot{i}"))
        text(x+104, y, w-114, h, f"$rowName{i}", 3.3, SOFT, align="left", **when(f"rowMiss{i}"))

    def pager(x, y, w, h):
        for n, (left, mark) in enumerate(((x, "‹"), (x+140, "›"))):
            text(left, y, 60, h, mark, 6, WHITE, bg=RED, pill=True, on_tap="page", payload=n, **ready)
        text(x+60, y, 80, h, "$pageText", 3.4, **ready)
        # Missing Moons only, and the names of the ones you have not found yet
        wide = (w-220)/2
        for n, (key, label) in enumerate((("missing", "Missing"), ("names", "Names"))):
            left = x+212+n*(wide+8)
            text(left, y, wide, h, label, min(3.2, wide/40), bg=DUST, pill=True, on_tap=key, need_bind="ready", hide_bind=key, hide_eq=1)
            text(left, y, wide, h, label, min(3.2, wide/40), WHITE, bg=INK, pill=True, on_tap=key, **when(key))
    travel = Flow(Flow(Part((28, 104, 716, 88), heading, (440, 84), grow=0),
                       Part((28, 204, 716, 716), chart, (520, 520), fixed=True, limit=3, hero=True),
                       Part((28, 932, 716, 108), picked, (440, 92), grow=0), gap=12, ways="c"),
                  Flow(Part((760, 104, 452, 100), counts, (400, 96), grow=0),
                       Grid((760, 214, 452, 752), ROWS, 1, (400, 44), moon, gap=(12, 6), down=True, options=[1, 2], tallest=72),
                       Part((760, 976, 452, 64), pager, (400, 60), grow=0), gap=10, ways="c"), gap=16)

    # Crazy Cap
    def store(i, x, y, w, h):
        k = min(w/286, h/112)
        card(x, y, w, h, on_tap="store", payload=i, **ready)
        box(x, y, w, h, RED, **when(f"storePick{i}"))
        box(x+5, y+5, w-10, h-10, CARD, **when(f"storePick{i}"))
        coin(x+38*k, y+h/2, 64*k, f"$storeArt{i}", **ready)
        text(x+74*k, y+h/2-42*k, w-84*k, 40*k, f"$store{i}", 2.6*k, align="left", **ready)
        text(x+74*k, y+h/2-2*k, w-84*k, 40*k, f"$storeSum{i}", 3.6*k, SOFT, align="left", need_bind="ready", hide_bind=f"storeFull{i}", hide_eq=1)
        text(x+74*k, y+h/2-2*k, w-84*k, 40*k, "Sold out", 3.4*k, MINT, align="left", **when(f"storeFull{i}"))

    def purse(x, y, w, h):
        card(x, y, w, h, **ready)
        text(x+20, y+8, w-190, h/2, "$storeName", 4.8, align="left", **ready)
        text(x+20, y+h/2+4, w-40, h/2-14, "$storeNote", 3.1, SOFT, align="left", **ready)
        coin(x+w-130, y+34, 60, "$storeCoin", **ready)
        text(x+w-98, y+8, 84, 52, "$purse", 5, PURPLE, align="left", **ready)

    def good(i, x, y, w, h):
        m = y+h/2
        box(x, y, w, h, CARD, **when(f"good{i}"))
        box(x, y, 8, h, MINT, **when(f"goodHave{i}"))
        box(x, y, 8, h, LINE, **when(f"goodOpen{i}"))
        text(x+24, y+4, w-160, h*.52, f"$goodName{i}", 3.7, align="left", **when(f"good{i}"))
        text(x+24, y+h*.54, w-160, h*.36, f"$goodKind{i}", 2.7, SOFT, align="left", **when(f"good{i}"))
        text(x+w-132, y, 116, h, "Yours", 3.4, MINT, align="right", **when(f"goodHave{i}"))
        coin(x+w-88, m, 46, "$storeCoin", **when(f"goodOpen{i}"))
        text(x+w-62, y, 50, h, f"$goodPrice{i}", 4, PURPLE, align="left", **when(f"goodOpen{i}"))

    def shelf(x, y, w, h):
        text(x, y, w, h, "$storeAll", 3.8, align="left", **ready)
    stores = Flow(Flow(Part((28, 104, 590, 52), shelf, (400, 44), grow=0),
                       Grid((28, 164, 590, 876), STORES, 2, (270, 84), store, gap=(12, 10), options=[1, 2, 3, 4, 5], tallest=150), gap=8, ways="c"),
                  Flow(Part((634, 104, 578, 112), purse, (480, 104), grow=0),
                       Grid((634, 226, 578, 814), GOODS, 1, (470, 64), good, gap=(12, 8), down=True, options=[1, 2], tallest=84, centre=False), gap=10, ways="c"), gap=16)

    # Moves
    groups = [c for column in json.loads((HERE/"panel.json").read_text())["pages"][1]["columns"] for c in column]

    def moves(i, x, y, w, h):
        group = groups[i]
        lines = ([group["chain"]] if "chain" in group else [])+group["lines"]
        k = min(w/584, h/460)
        card(x, y, w, h)
        box(x+2, y+2, w-4, 62*k, RED)
        text(x+22*k, y+2, w-44*k, 62*k, group["title"], 4.6*k, WHITE, align="left")
        step = min((h-84*k)/len(lines), 96*k)
        top = y+74*k+(h-84*k-step*len(lines))/2
        for n, line in enumerate(lines):
            ly = top+step*n
            if n:
                box(x+22*k, ly, w-44*k, 2, SHADE)
            if len(line) == 3 and isinstance(line, list):
                part = (w-44*k-2*50*k)/3
                for j, word in enumerate(line):
                    text(x+22*k+j*(part+50*k), ly+10*k, part, step-20*k, word, 3.8*k, bg=DUST, pill=True)
                    if j:
                        text(x+22*k+j*(part+50*k)-50*k, ly, 50*k, step, "›", 5*k, RED)
            elif isinstance(line, list):
                text(x+24*k, ly, w*.5-24*k, step, line[0], 3.7*k, align="left")
                text(x+w*.5, ly, w*.5-24*k, step, line[1], 3.7*k, RED, align="right")
            else:
                text(x+24*k, ly, w-48*k, step, line, 3.6*k, SOFT, align="left")
    guide = Grid((28, 104, 1184, 936), len(groups), 2, (400, 300), moves, gap=(16, 14), options=[1, 2, 4], tallest=520)

    bodies = (kingdoms, travel, stores, guide)
    pages = [Page(name, body, back, (tabs(name),), last=None if name == "moves" else waiting) for (name, _), body in zip(TABS, bodies)]
    book = Book(out, pages)
    return dict(canvas_w=1240, canvas_h=1080, background=PAPER, actions=actions, pages=book.base(), layouts=book.all())

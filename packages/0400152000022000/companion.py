"""Race board, cup shelf and garage. Everything on them comes from race.c."""
from layouts import Book, Flow, Grid, Page, Part

SWITCH_BUILD = "158C0C7399AABD7BF83795C2EF3484C7"   # there is no Switch 2 Edition with this program
SOURCE = "race.c"
PAPER, CHECK, DEEP, WHITE = "#2f6fd6", "#2863c6", "#1c4a9c", "#ffffff"
INK, SOFT, LINE, WELL = "#16305f", "#5d7196", "#b9c8e0", "#e9f0fb"
SUN, GLOW, RED, MINT, PALE = "#ffd21f", "#ffe98a", "#d92f25", "#138a55", "#dbe8ff"
TABS = [("race", "Race"), ("board", "Standings"), ("cups", "Cups"), ("garage", "Garage")]


def panel(switch=True):
    actions = {name: dict(kind="page", page=name) for name, _ in TABS}
    actions |= {name: dict(kind="module", action=name) for name in ("class", "cup", "kind")}
    out = []

    def box(x, y, w, h, bg, **kw):
        out.append(dict(type="rect", rect=[x, y, w, h], bg=bg, **kw))

    def text(x, y, w, h, s, size, color=INK, **kw):
        if s.startswith("$"):
            kw["bind_text"], s = s[1:], ""
        kind = "value" if "bind" in kw else "label"
        out.append(dict(type=kind, rect=[x, y, w, h], text=s, text_scale=size, color=color, **kw))

    def picture(x, y, w, h, src, **kw):
        kw |= dict(src_bind=src[1:]) if src.startswith("$") else dict(src="module:"+src)
        out.append(dict(type="image", rect=[x, y, w, h], **kw))

    def disc(cx, cy, d, bg, **kw):
        box(cx-d/2, cy-d/2, d, d, bg, pill=True, **kw)

    def bubble(cx, cy, d, prefix, n, shown):
        """One item slot. Every slot on the board is drawn here, so they all look the same."""
        disc(cx, cy, d, LINE, need_bind=shown)
        disc(cx, cy, d-max(6, d*.08), WELL, need_bind=shown)
        s = d*.72
        picture(cx-s/2, cy-s/2, s, s, f"${prefix}Art{n}", need_bind=f"{prefix}On{n}")
        text(cx-d/2, cy-d/2, d, d, "?", d/20, SOFT, need_bind=f"{prefix}Roll{n}")

    def back(w, h):
        box(0, 0, w, h, PAPER, cover=True)
        side = 62
        for k in range(-(-w//side)):
            for row in range(-(-h//side)):
                if (k+row) % 2:
                    box(k*side, row*side, min(side, w-k*side), min(side, h-row*side), CHECK)

    def tabs(page):
        def tab(i, x, y, w, h):
            name, label = TABS[i]
            on = name == page
            text(x, y, w, h, label, 4, INK if on else WHITE, bg=SUN if on else DEEP, pill=True, on_tap=name)
        return Grid((28, 24, 1184, 64), 4, 4, (170, 60), tab, gap=(12, 12), options=[4, 2], tallest=76)

    def waiting(w, h):
        k = min(w/1240, h/1080)
        gone = dict(hide_bind="live", hide_eq=1)
        picture((w-1000*k)/2, h/2-250*k, 1000*k, 340*k, "logo", **gone)
        text((w-700*k)/2, h/2+150*k, 700*k, 90*k, "The board opens when a race starts", 4.6*k, WHITE, **gone)

    # Race
    def heading(x, y, w, h):
        picture(x+4, y+(h-80)/2, 62, 80, "$cupArt", need_bind="live", hide_bind="inCup", hide_eq=0)
        text(x+82, y, w*.56-82, h, "$title", 5.4, WHITE, align="left", need_bind="live")
        text(x+w*.57, y, w*.43, h, "$event", 3.6, PALE, align="right", need_bind="live")

    def track(x, y, w, h):
        box(28, 196, 812, 844, DEEP, need_bind="live")
        picture(48, 202, 772, 772, "$track", need_bind="mapped")
        cx, cy = 434, 588
        for j in range(11, -1, -1):
            at = dict(x_bind=f"x{j}", y_bind=f"y{j}", need_bind=f"on{j}", hide_bind="mapped", hide_eq=0)
            mine = dict(at, need_bind=f"me{j}")
            disc(cx, cy, 76, INK, **mine)
            disc(cx, cy, 70, SUN, **mine)
            disc(cx, cy, 52, WELL, **at)
            text(cx-26, cy-26, 52, 52, str(j+1), 3.4, **at)
            picture(cx-26, cy-26, 52, 52, f"$face{j}", x_bind=f"x{j}", y_bind=f"y{j}", need_bind=f"known{j}", hide_bind=f"on{j}", hide_eq=0)
        box(194, 210, 480, 68, RED, pill=True, need_bind="alert")
        picture(208, 216, 56, 56, "$danger", need_bind="alert")
        text(272, 210, 384, 68, "$warning", 4, WHITE, need_bind="alert")
        for i in range(4):
            left, key = 40+198*i, f"lapTime{i}" if i < 3 else "total"
            box(left, 980, 192, 50, INK, pill=True, need_bind="live")
            text(left+16, 980, 60, 50, f"$lapName{i}" if i < 3 else "TOTAL", 2.5, PALE, align="left", need_bind="live")
            text(left+78, 980, 100, 50, "$"+key, 3.2, WHITE, align="right", need_bind="live")
            if i < 3:
                text(left+78, 980, 100, 50, "$"+key, 3.2, SUN, align="right", need_bind=f"lapBest{i}", hide_bind="live", hide_eq=0)

    def place(x, y, w, h):
        box(x, y, w, 232, INK, need_bind="live")
        # One digit and its ending sit in the middle, two digits move over
        text(x-20, y+10, 200, 140, "$place", 15, SUN, align="right", need_bind="live", x_bind="wide", x_scale=34)
        text(x+188, y+80, 110, 60, "$suffix", 6.5, SUN, align="left", need_bind="live", x_bind="wide", x_scale=34)
        box(x+16, y+160, 156, 56, DEEP, pill=True, need_bind="live")
        text(x+32, y+160, 50, 56, "Lap", 3.2, PALE, align="left", need_bind="live")
        text(x+82, y+160, 76, 56, "$myLap", 4.3, WHITE, align="right", need_bind="live")
        box(x+184, y+160, 156, 56, DEEP, pill=True, need_bind="live")
        picture(x+196, y+166, 44, 44, "coin", need_bind="live")
        text(x+248, y+160, 76, 56, "", 4.3, WHITE, align="right", bind="myCoins", need_bind="live")

    def items(x, y, w, h):
        box(x, y, w, 160, WHITE, need_bind="live")
        for n in range(2):
            bubble(x+w/2+(-77, 77)[n], y+80, 132, "my", n, "live")

    def rival(i):
        caption, none, words, color = [("AHEAD", "leading", "You lead", MINT), ("BEHIND", "trailing", "Last place", RED)][i]

        def draw(x, y, w, h):
            here = f"card{i}"
            box(x, y, w, 208, WHITE, need_bind="live")
            box(x, y, 8, 208, color, need_bind="live")
            text(x+24, y+10, 150, 44, caption, 3, SOFT, align="left", need_bind="live")
            # Green means the gap is moving your way.
            for state, tone in enumerate([INK, (MINT, RED)[i], (RED, MINT)[i]]):
                text(x+170, y+10, 170, 48, f"$cardGap{i}", 5, tone, align="right", need_bind=here,
                     hide_bind=f"cardTrend{i}", keep_min=state, keep_max=state)
            disc(x+70, y+130, 96, WELL, need_bind=here)
            picture(x+26, y+86, 88, 88, f"$cardFace{i}", need_bind=f"cardKnown{i}", hide_bind=here, hide_eq=0)
            text(x+134, y+66, 210, 44, f"$cardName{i}", 3.7, align="left", need_bind=here)
            for n in range(2):
                bubble(x+170+84*n, y+156, 72, "card", 2*i+n, here)
            text(x+20, y+60, w-32, 120, words, 5, SOFT, need_bind=none, hide_bind="live", hide_eq=0)
        return Part((856, (612, 832)[i], 356, 208), draw, (330, 193), fixed=True)

    race = Flow(Part((28, 104, 1184, 80), heading, (720, 80), grow=0),
                Flow(Part((28, 196, 812, 844), track, (560, 582), fixed=True, limit=3, hero=True),
                     Flow(Part((856, 196, 356, 232), place, (330, 215), fixed=True),
                          Part((856, 440, 356, 160), items, (330, 148), fixed=True), rival(0), rival(1), gap=12), gap=16), gap=12, ways="c")

    # Standings
    def row(j, x, y, w, h):
        on, m = f"on{j}", y+h/2
        box(x, y, w, h, WHITE, need_bind=on)
        box(x, y, w, h, GLOW, need_bind=f"me{j}")
        box(x, y, 72, h, (SUN, "#c9d3e2", "#e0a36c")[j] if j < 3 else PALE, need_bind=on)
        text(x, y, 72, h, str(j+1), 5, need_bind=on)
        picture(x+84, m-29, 58, 58, f"$face{j}", need_bind=f"known{j}", hide_bind=on, hide_eq=0)
        right = x+w
        text(right-136, y, 74, h, f"$points{j}", 4.4, align="right", need_bind="totals", hide_bind=on, hide_eq=0)
        text(right-56, y, 48, h, "pts", 2.8, SOFT, align="left", need_bind="totals", hide_bind=on, hide_eq=0)
        for n in range(2):
            bubble(right-246+66*n, m, 60, "row", 2*j+n, on)
        text(right-340, y, 48, h, "", 3.8, align="right", bind=f"coins{j}", need_bind=on)
        picture(right-384, m-19, 38, 38, "coin", need_bind=on)
        text(right-462, y, 62, h, f"$lap{j}", 3.6, SOFT, need_bind=on)
        room = w-462-154
        text(x+154, y, room*.55, h, f"$name{j}", 4, align="left", need_bind=on)
        text(x+154+room*.57, y, room*.4, h, f"$gap{j}", 3.6, SOFT, align="right", need_bind=on)
    board = Grid((28, 104, 1184, 936), 12, 1, (900, 64), row, gap=(14, 8), down=True, tallest=92, options=[1, 2])

    # Cups
    saved = dict(need_bind="saved")

    def engine(i, x, y, w, h):
        label = ("50cc", "100cc", "150cc", "200cc", "Mirror")[i]
        text(x, y, w, h, label, 3.7, WHITE, bg=DEEP, pill=True, on_tap="class", payload=i, **saved)
        text(x, y, w, h, label, 3.7, INK, bg=SUN, pill=True, need_bind=f"class{i}", hide_bind="saved", hide_eq=0)

    def cup(i, x, y, w, h):
        k = min(w/189, h/130)
        box(x, y, w, h, WHITE, on_tap="cup", payload=i, **saved)
        box(x, y, w, h, SUN, need_bind=f"cupPick{i}", hide_bind="saved", hide_eq=0)
        box(x+5, y+5, w-10, h-10, WHITE, need_bind=f"cupPick{i}", hide_bind="saved", hide_eq=0)
        left = x+(w-168*k)/2
        picture(left, y+9*k, 65*k, 84*k, f"$cup{i}", need_bind=f"cupStars{i}", hide_bind="saved", hide_eq=0)
        picture(x+(w-65*k)/2, y+9*k, 65*k, 84*k, f"$cup{i}", need_bind="saved", hide_bind=f"cupStars{i}", keep_max=0)
        picture(left+74*k, y+30*k, 94*k, 42*k, f"$cupStar{i}", need_bind=f"cupStars{i}", hide_bind="saved", hide_eq=0)
        text(x+8, y+h-34*k, w-16, 28*k, CUPS[i], 3*k, **saved)

    def summary(x, y, w, h):
        text(x, y, w, h/2, "$cupSum", 3, WHITE, align="right", **saved)
        text(x, y+h/2, w, h/2, "$ghostSum", 2.8, PALE, align="right", **saved)

    def details(x, y, w, h):
        box(x, y, w, h, WHITE, **saved)
        text(x+20, y+8, w*.5-20, 46, "$cupName", 4.6, align="left", **saved)
        text(x+w*.5, y+8, w*.5-20, 46, "$cupState", 3.4, SOFT, align="right", **saved)
        across = 4 if w >= 760 else 2
        cw, ch = (w-24)/across, (h-62)*across/4
        for i in range(4):
            cx, cy = x+12+cw*(i % across+.5), y+58+ch*(i//across)
            high = min(ch-68, (cw-16)*9/16)   # the picture files have a black border
            wide = high*16/9
            box(cx-wide/2-5, cy-5, wide+10, high+10, SUN, need_bind=f"here{i}", hide_bind="saved", hide_eq=0)
            picture(cx-wide/2, cy, wide, high, f"$pict{i}", src_rect=[8/304, 30/256, 296/304, 191/256], **saved)
            text(cx-cw/2+6, cy+high+6, cw-12, 30, f"$course{i}", 3, **saved)
            for won, tone in enumerate((SOFT, MINT)):
                text(cx-cw/2+6, cy+high+35, cw-12, 26, f"$trial{i}", 2.6, tone, need_bind="saved", hide_bind=f"trialWon{i}", hide_eq=1-won)
    shelf = Flow(Flow(Grid((28, 104, 740, 58), 5, 5, (118, 54), engine, gap=(10, 10), options=[5], tallest=64, grow=0),
                      Part((790, 104, 422, 58), summary, (340, 54), grow=0), gap=12),
                 Grid((28, 176, 1184, 584), 24, 6, (150, 104), cup, gap=(10, 10), options=[3, 4, 6, 8], tallest=190),
                 Part((28, 772, 1184, 268), details, (900, 250), (560, 440)), gap=12, ways="c")

    # Garage
    def purse(x, y, w, h):
        box(x, y, w, h, WHITE, **saved)
        picture(x+18, y+h/2-29, 58, 58, "coin", **saved)
        text(x+88, y, 150, h, "$purse", 5.4, align="left", **saved)
        text(x+250, y+8, w-270, h/2-6, "$nextPart", 3.5, align="left", **saved)
        text(x+w-270, y+8, 250, h/2-6, "$partSum", 3.5, SOFT, align="right", **saved)
        bar, n = w-270, 25
        box(x+250, y+h-30, bar, 14, LINE, need_bind="more", hide_bind="saved", hide_eq=0)
        for i in range(n):
            box(x+250+bar*i/n, y+h-30, bar/n, 14, SUN, need_bind="more", hide_bind="filled", keep_min=100*(i+1)//n)

    def kind(i, x, y, w, h):
        text(x, y, w, h, f"$shelfName{i}", 3.7, WHITE, bg=DEEP, pill=True, on_tap="kind", payload=i, **saved)
        text(x, y, w, h, f"$shelfName{i}", 3.7, INK, bg=SUN, pill=True, need_bind=f"shelf{i}", hide_bind="saved", hide_eq=0)

    def part(i, x, y, w, h):
        k = min(w/160, h/120)
        box(x, y, w, h, "#dce6f6", need_bind=f"part{i}", hide_bind="saved", hide_eq=0)
        box(x, y, w, h, WHITE, need_bind=f"partHave{i}", hide_bind="saved", hide_eq=0)
        picture(x+(w-128*k)/2, y+5*k, 128*k, 82*k, f"$partArt{i}", need_bind=f"part{i}", hide_bind="saved", hide_eq=0)
        text(x+6, y+h-32*k, w-12, 28*k, f"$partName{i}", 2.8*k, need_bind=f"part{i}", hide_bind="saved", hide_eq=0)
    garage = Flow(Part((28, 104, 1184, 84), purse, (720, 84), grow=0),
                  Grid((28, 200, 1184, 58), 3, 3, (230, 54), kind, gap=(12, 10), options=[3], tallest=64, grow=0),
                  Grid((28, 270, 1184, 770), 42, 7, (136, 102), part, gap=(10, 10), options=[5, 6, 7, 8, 9, 11, 14], tallest=170), gap=12, ways="c")

    pages = [Page(name, body, back, (tabs(name),), last=waiting if name in ("race", "board") else None)
             for (name, _), body in zip(TABS, (race, board, shelf, garage))]
    book = Book(out, pages)
    return dict(canvas_w=1240, canvas_h=1080, background=PAPER, actions=actions, pages=book.base(), layouts=book.all())


CUPS = ["Mushroom", "Flower", "Star", "Special", "Shell", "Banana", "Leaf", "Lightning", "Egg", "Triforce", "Crossing", "Bell", "Golden Dash",
        "Lucky Cat", "Turnip", "Propeller", "Rock", "Moon", "Fruit", "Boomerang", "Feather", "Cherry", "Acorn", "Spiny"]

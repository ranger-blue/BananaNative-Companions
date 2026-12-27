"""Touch layouts for panels without a native reader.

A panel is data: a theme and a list of pages. Marks last for the session, because the
panel can neither read the game nor keep a file. It never sends controller input.
"""
from layouts import Book, Flow, Grid, Page, Part

W, H = 1240, 1080
LEFT, TOP, RIGHT, BOTTOM = 28, 118, 1212, 1040   # the swipe-up bar is below


class Layout:
    def __init__(self, theme):
        self.theme = {"value": theme["accent"], "on_paper": theme["soft"], **theme}
        self.actions, self.flags, self.derived, self.widgets = {}, {}, [], []
        self.wrap = False

    def add(self, kind, x, y, w, h, **props):
        self.widgets.append(dict(type=kind, rect=[round(v) for v in (x, y, w, h)], **props))

    def text(self, x, y, w, h, value, size=3.8, color="ink", **props):
        self.add("label", x, y, w, h, text=value, text_scale=size, color=self.theme.get(color, color), **props)

    def para(self, x, y, w, h, value, size, color="ink", **props):
        """Text that breaks into two lines where it would shrink. The default canvas keeps single lines."""
        if not self.wrap or wide(value, size)*.88 <= w or " " not in value:
            self.text(x, y, w, h, value, size, color, **props)
            return
        words = value.split(" ")
        cut = min(range(1, len(words)), key=lambda n: max(len(" ".join(words[:n])), len(" ".join(words[n:]))))
        size = min(size, h/19)
        for k, line in enumerate((words[:cut], words[cut:])):
            self.text(x, y+h/2+(k-1)*size*9.4, w, size*9.4, " ".join(line), size, color, **props)

    def shape(self, x, y, w, h, color, pill=False, **props):
        """A filled plate. Soft themes round its corners with four circles."""
        color = self.theme.get(color, color)
        r = 24
        if pill or self.theme.get("corners") == "square" or min(w, h) <= 2*r:
            self.add("rect", x, y, w, h, bg=color, **(dict(pill=True) if pill else {}), **props)
            return
        self.add("rect", x+r, y, w-2*r, h, bg=color, **props)
        self.add("rect", x, y+r, w, h-2*r, bg=color, **props)
        for cx in (x, x+w-2*r):
            for cy in (y, y+h-2*r):
                self.add("rect", cx, cy, 2*r, 2*r, bg=color, pill=True, **props)

    def circle(self, cx, cy, r, color, **props):
        self.shape(cx-r, cy-r, 2*r, 2*r, color, True, **props)

    def flag(self, name, toggle=True):
        self.flags[name] = 0
        if toggle:
            self.actions[name] = dict(kind="flag", flag=name)
        return "@flag:"+name

    def derive(self, name, **rule):
        self.derived.append(dict(name=name, **rule))
        return name

    def tally(self, key, marks, unit, done):
        """Count down to nothing. marks holds pairs of a flag and what it is worth."""
        left = self.derive(key, add=sum(w for _, w in marks), terms=[[flag, -worth] for flag, worth in marks])
        none = self.derive(key+"_done", cmp="eq", a=left, b=0)

        def draw(x, y, w, h):
            self.add("value", x, y, w, h, bind=left, suffix=" "+unit, text_scale=4.2, align="center",
                     color=self.theme["on_paper"], hide_bind=none, hide_eq=1)
            self.text(x, y, w, h, done, 4.2, "on_paper", align="center", need_bind=none)
        return draw


def wide(text, size):
    """About how much room a line of text needs"""
    return len(text)*size*4.9


def broken(text, size):
    """The room it needs in two lines"""
    return max(max(map(len, text.split(" "))), len(text)/2+4)*size*4.9


def backdrop(ui, w=W, h=H):
    """Shapes behind every page, in the manner of each game's own menus."""
    t = ui.theme
    a, b = t["decor"][1:]
    kind = t["decor"][0]
    # Other canvases may sit in a slightly longer screen. Their patterns run on past the edge.
    pad = 0 if (w, h) == (W, H) else 3
    sx, sy = w/W, h/H
    if kind == "dots":
        for row in range(-pad, round(h/108)+pad):
            for col in range(-pad, round(w/104)+pad):
                ui.circle(50+col*104+(row % 2)*52, 60+row*108, 9, a if (row+col) % 3 else b)
    elif kind == "postmark":
        for cx, cy, r in ((w-110, 150, 190), (70, h-70, 210)):
            for k, color in enumerate((a, t["paper"], a, t["paper"])):
                ui.circle(cx, cy, r-(0, 12, 34, 42)[k], color)
        for k in range(5):
            ui.shape(w-520, 60+k*34, 330, 10, b, True)
    elif kind == "flowers":
        for cx, cy, r, color in ((w-110, h-120, 74, a), (90, 230, 60, b), (w-50, 420, 44, a)):
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                ui.circle(cx+dx*r*.8, cy+dy*r*.8, r*.72, color)
            ui.circle(cx, cy, r*.5, t["paper"])
    elif kind == "checker":
        for k in range(-2*pad, round(w/40+.5)+2*pad):
            for row in range(2+pad):
                if (k+row) % 2:
                    ui.add("rect", k*40, h-80+row*40, 40, 40, bg=a)
                    ui.add("rect", k*40, (row-pad)*40, 40, 40, bg=a)
    elif kind == "grid":
        for k in range(1-pad, round(w/104)+pad):
            ui.add("rect", k*104, -pad*104, 2, h+2*pad*104, bg=a)
        for k in range(1-pad, round((h+64)/104)+pad):
            ui.add("rect", -pad*104, k*104, w+2*pad*104, 2, bg=a)
        for x, y in ((8, 8), (w-68, 8), (8, h-12), (w-68, h-12)):
            ui.add("rect", x, y, 60, 4, bg=b)
        for x, y in ((8, 8), (w-12, 8), (8, h-68), (w-12, h-68)):
            ui.add("rect", x, y, 4, 60, bg=b)
    elif kind == "clouds":
        for cx, r in ((60, 130), (240, 170), (470, 140), (690, 180), (930, 150), (1150, 190)):
            ui.circle(cx*sx, h, r*max(sx, .8), a)
        for cx, cy, r in ((w-200, 60, 46), (w-140, 44, 62), (w-72, 62, 44), (130, h*.5185, 40), (186, h*.5185-12, 56), (246, h*.5185+2, 38)):
            ui.circle(cx, cy, r, b)
    elif kind == "rings":
        k = min(sx, sy)
        for cx, color in ((w/2-190*k, a), (w/2+190*k, b)):
            ui.circle(cx, h*620/H, 420*k, color)
            ui.circle(cx, h*620/H, 384*k, t["paper"])
    elif kind == "moon":
        ui.circle(w-160, 170, 210, a)
        ui.circle(w-230, 130, 200, t["paper"])
        for k in range(3):
            ui.add("rect", -pad*104, h-50+k*16, w+2*pad*104, 3, bg=b)
        for x, y in ((90, 180), (250, 90), (520, 60), (700, 230), (60, 520), (1180, 560), (860, 90), (1160, 820)):
            ui.circle(x*sx, y*sy, 4, b)
    elif kind == "seal":
        for k, r in enumerate((400, 380, 300, 288, 180, 164)):
            ui.circle(w-110, h-100, r, t["paper"] if k % 2 else a)
        for k in range(int((h-150)/116)):
            ui.add("rect", 0, 150+k*116, 6, 70, bg=b)
    else:
        raise ValueError("Unknown backdrop "+kind)


def tabs(ui, spec, number):
    pages = spec["pages"]

    def draw(i, x, y, w, h):
        on = i == number
        tap = {} if on else dict(on_tap=f"tab{i}")
        ui.shape(x, y, w, h, "accent" if on else "card", ui.theme.get("corners") != "square", **tap)
        ui.text(x+14, y, w-28, h, pages[i]["tab"], 4.6, "on_accent" if on else "ink", **tap)
    least = min(260, max(wide(p["tab"], 4.6) for p in pages)+40)
    return Grid((LEFT, 18, RIGHT-LEFT, 84), len(pages), len(pages), (least, 84), draw, gap=12, options=[len(pages)], tallest=84)


def checklist(ui, key, page):
    """Rows of [title, note, marks, worth]. A row with several marks gets a circle for each."""
    rows, columns = page["rows"], page.get("columns", 1)
    count = -(-len(rows) // columns)
    heads = page.get("heads", [])
    head, foot = 52 if heads else 0, 62 if "unit" in page else 0
    width = (RIGHT-LEFT+16) / columns - 16
    step = min(150, (BOTTOM-foot-TOP-head) / count)
    if step < 90:
        raise ValueError(f"Too many rows on {page['tab']}")
    names = [[f"{key}_{i}_{k}" for k in range(row[2])] for i, row in enumerate(rows)]
    flags = [[ui.flag(n) for n in group] for group in names]
    low = step-10

    def needs(row, note_width=wide):
        title, note, number, worth, *value = row
        size, small = min(4.8, low/23), min(3.7, low/30)
        return 130+max(wide(title, size), note_width(note, small))+(190 if value else 0)+(number*70 if number > 1 else 0)
    least = min(width, max(map(needs, rows)))
    slim = min(least, max(needs(row, broken) for row in rows))

    def item(i, x, y, w, h):
        title, note, number, worth, *value = rows[i]
        single = dict(on_tap=names[i][0]) if number == 1 else {}
        ui.shape(x, y, w, h, "card", h < 90 and ui.theme.get("corners") != "square", **single)
        r = min(24, h/2-12)
        gap = 2*r+22
        first = x+24+r if number == 1 else x+w-24-r-(number-1)*gap
        for k, (name, flag) in enumerate(zip(names[i], flags[i])):
            cx = first+k*gap
            ui.circle(cx, y+h/2, r, "line", **single)
            ui.circle(cx, y+h/2, r-5, "card", **single)
            ui.circle(cx, y+h/2, r-9, "mark", need_bind=flag)
            if number > 1:
                ui.add("rect", cx-gap/2, y, gap, h, on_tap=name)
        tx = x+(24+2*r+20 if number == 1 else 30)
        tw = w-(tx-x)-(24 if number < 2 else number*gap+20)-(190 if value else 0)
        if ui.wrap and h > 118 and wide(note, 3.7)*.88 > tw:
            ui.text(tx, y+6, tw, 52, title, 4.8, align="left")
            ui.para(tx, y+58, tw, h-66, note, 3.7, "soft", align="left")
        else:
            ui.text(tx, y+(4 if note else 0), tw, h*.55 if note else h, title, min(4.8, h/23), align="left")
            if note:
                ui.text(tx, y+h*.52, tw, h*.4, note, min(3.7, h/30), "soft", align="left")
        if value:
            ui.text(x+w-210, y, 186, h, value[0], 4.2, "value", align="right")

    cell = dict(gap=(16, 10), down=True, tallest=150, narrow=(slim, 136))
    if heads:   # every column is a list of its own
        lists = []
        for c, title in enumerate(heads):
            x, some = LEFT+c*(width+16), len(rows[c*count:(c+1)*count])
            lists.append(Flow(
                Part((x+8, TOP, width-16, head-6), lambda *r, title=title: ui.text(*r, title, 4.4, "on_paper", align="left"), (300, head-6), grow=0),
                Grid((x, TOP+head, width, some*step-10), some, 1, (least, low), lambda i, *r, c=c: item(c*count+i, *r), centre=False, **cell),
                gap=6, ways="c"))
        body = Flow(*lists, gap=16)
    else:
        body = Grid((LEFT, TOP, RIGHT-LEFT, count*step-10), len(rows), columns, (least, low), item, **cell)
    if not foot:
        return body
    marks = [(flag, row[3]) for row, group in zip(rows, flags) for flag in group]
    total = Part((LEFT, BOTTOM-foot+4, RIGHT-LEFT, foot-4), ui.tally(key+"_left", marks, page["unit"], page["done"]), (420, foot-4), grow=0)
    return Flow(body, total, gap=8, ways="c")


def picker(ui, key, page):
    """A grid of names. The chosen one shows its details below or beside them."""
    items, columns = page["items"], page.get("columns", 4)
    pick = ui.flag(key, False)
    ui.actions[key] = dict(kind="set_value", flag=key)
    rows = -(-len(items) // columns)
    high = page.get("height", 72)
    soft = ui.theme.get("corners") != "square"
    mark = page.get("mark")
    inset = 52 if mark else 14
    chosen = [ui.derive(f"{key}_is{i}", cmp="eq", a=pick, b=i) for i in range(len(items))]
    got = [ui.flag(f"{key}_got{i}") for i in range(len(items))] if mark else []
    both = [ui.derive(f"{key}_both{i}", all_nonzero=[sel, flag]) for i, (sel, flag) in enumerate(zip(chosen, got))]

    def name(i, x, y, w, h):
        sel, tap = chosen[i], dict(on_tap=key, payload=i)
        ui.shape(x, y, w, h, "card", soft, **tap)
        ui.shape(x, y, w, h, "accent", soft, need_bind=sel)
        side = dict(align="left" if mark else "center")
        ui.text(x+inset, y, w-inset-14, h, items[i]["name"], 3.8, hide_bind=sel, hide_eq=1, **side)
        ui.text(x+inset, y, w-inset-14, h, items[i]["name"], 3.8, "on_accent", need_bind=sel, **side)
        if mark:
            ui.circle(x+30, y+h/2, 11, "line")
            ui.circle(x+30, y+h/2, 11, "mark", need_bind=got[i])

    def each(field):
        return {str(i): field(item) for i, item in enumerate(items) if field(item)}

    def part(n, k):
        return lambda i: (i["lines"][k] if isinstance(i["lines"][k], list) else [i["lines"][k], ""])[n] if k < len(i["lines"]) else ""

    lines = max(len(i["lines"]) for i in items)
    pairs = [(each(part(0, k)), each(part(1, k))) for k in range(lines)]
    many = lines > page.get("rows", 5)
    bound = dict(text_bind=pick)

    def details(x, y, w, h):
        ui.shape(x, y, w, h, "card")
        ui.text(x+32, y+16, w-(374 if mark else 64), 66, "", 5.6, align="left", text_map=each(lambda i: i.get("title", i["name"])), **bound)
        ui.text(x+32, y+80, w-(374 if mark else 64), 46, "", 3.7, "soft", align="left", text_map=each(lambda i: i.get("sub")), **bound)
        twin = many and w > 1000
        deep = -(-lines // 2) if twin else lines
        step = min(76, (h-150) / deep)
        size = min(4.6, step/12.5)
        lw = (w-104)/2 if twin else w-64
        for k, (left, right) in enumerate(pairs):
            lx, ly = x+32+(k//deep)*(lw+40), y+136+k % deep*step
            ui.text(lx, ly, lw-(230 if right else 0), step, "", size, align="left", text_map=left, **bound)
            if right:
                ui.text(lx+lw-224, ly, 224, step, "", size, "value", align="right", text_map=right, **bound)
        if mark:
            for i, sel in enumerate(chosen):
                tap = dict(on_tap=f"{key}_got{i}")
                ui.shape(x+w-290, y+22, 262, 76, "line", soft, need_bind=sel, **tap)
                ui.shape(x+w-290, y+22, 262, 76, "mark", soft, need_bind=both[i])
                ui.text(x+w-280, y+22, 242, 76, mark, 4, need_bind=sel, **tap)
                ui.text(x+w-280, y+22, 242, 76, mark, 4, "on_mark", bg=ui.theme["mark"], need_bind=both[i], **tap)

    foot = 58 if mark else 0
    top = TOP+rows*high+6
    home = (LEFT, top, RIGHT-LEFT, BOTTOM-foot-top)
    step = min(56, (home[3]-150) / (-(-lines // 2) if many else lines))
    line = max(wide(a, step/12.5) for left, right in pairs for a in left.values())
    slim = max(660 if mark else 520, min(1120, line+64+(230 if any(right for _, right in pairs) else 0)))
    sizes = [(max(slim, 1010), 150+step*-(-lines // 2))] if many else []
    names = Grid((LEFT, TOP, RIGHT-LEFT, rows*high-10), len(items), columns,
                 (max(210, min(288, max(wide(i["name"], 3.8) for i in items)+inset+14)), high-10), name, gap=10, tallest=96, grow=.4)
    body = Flow(names, Part(home, details, *sizes, (slim, 150+step*lines)), gap=16)
    if not mark:
        return body
    totals = page.get("totals", [["left", 1]])
    draws = [ui.tally(f"{key}_sum{n}", [(flag, item["cost"][n] if "cost" in item else worth) for flag, item in zip(got, items)],
                      unit, page["done"] if not n else "") for n, (unit, worth) in enumerate(totals)]

    def sums(x, y, w, h):
        for n, draw in enumerate(draws):
            draw(x+n*w/len(draws), y, w/len(draws), h)
    return Flow(body, Part((LEFT, BOTTOM-foot+4, RIGHT-LEFT, foot-4), sums, (320*len(draws), foot-4), grow=0), gap=8, ways="c")


def cards(ui, key, page):
    """Notes, in as many columns as there is room for. A chain draws a row of linked steps."""
    columns = page["columns"]
    width = (RIGHT-LEFT+16) / len(columns) - 16
    parts = []

    def chained(card):
        return 96 if "chain" in card else 0

    def draw(card, x, y, w, h):
        lines, side = card["lines"], card.get("side", 210)
        pitch = min(94 if ui.wrap else 84, (h-98-chained(card)) / len(lines))
        size = min(4.3, pitch/12)
        ui.shape(x, y, w, h, "card")
        ui.shape(x+24, y+28, 10, 36, "accent")
        ui.text(x+50, y+14, w-74, 64, card["title"], 4.8, align="left")
        top = y+86
        if "chain" in card:
            steps = card["chain"]
            sw = (w-48+34) / len(steps)
            for k, step in enumerate(steps):
                last = k == len(steps)-1
                ui.shape(x+24+k*sw, top, sw-34, 74, "accent" if last else "line", True)
                ui.text(x+30+k*sw, top, sw-46, 74, step, 4, "on_accent" if last else "ink")
                if not last:
                    ui.text(x+24+k*sw+sw-34, top, 34, 74, "›", 5, "soft")
            top += 96
        for k, line in enumerate(lines):
            left, right = line if isinstance(line, list) else (line, "")
            if right:
                ui.add("rect", x+30, top+k*pitch, w-60, 2, bg=ui.theme["line"])
            ui.para(x+30, top+k*pitch, w-60-(side+18 if right else 0), pitch, left, size, align="left")
            if right:
                ui.text(x+w-30-side, top+k*pitch, side, pitch, right, size, "value", align="right")

    for c, column in enumerate(columns):
        used = sum(98+chained(card) for card in column)+16*(len(column)-1)
        pitch = min(84, (BOTTOM-TOP-used) / sum(len(card["lines"]) for card in column))
        if pitch < 42:
            raise ValueError(f"Too much text on {page['tab']}")
        y = TOP
        for card in column:
            h = 98+chained(card)+pitch*len(card["lines"])
            low = min(pitch, 58)

            def need(room, size, card=card):
                rows = [line if isinstance(line, list) else (line, "") for line in card["lines"]]
                return min(width, max([wide(card["title"], 4.8)+74, 170*len(card.get("chain", []))]
                                      + [room(a, size)+60+(card.get("side", 210)+18 if b else 0) for a, b in rows]))
            base = 98+chained(card)
            parts.append(Part((LEFT+c*(width+16), y, width, h), lambda *r, card=card: draw(card, *r),
                              (need(wide, low/12), base+low*len(card["lines"])), (need(broken, 4.1), base+78*len(card["lines"]))))
            y += h+16
    return Flow(*parts, gap=16)


def lens(ui, key, page):
    """Enlarged parts of the main picture. They can be dragged and pinched, for a moved or resized game HUD."""
    parts = []
    for n, (label, box, region) in enumerate(page["tiles"]):
        rx, ry, rw, rh = region
        if not (0 <= rx < rx+rw <= 1920 and 0 <= ry < ry+rh <= 1080):
            raise ValueError("Crop outside the game picture")
        view, custom = f"{key}_view{n}", f"view_custom:{key}_view{n}"
        ui.actions["reset"] = dict(kind="view_reset")

        def tile(x, y, w, h, label=label, box=tuple(box), rw=rw, rh=rh, view=view, custom=custom,
                 crop=[rx/1920, ry/1080, (rx+rw)/1920, (ry+rh)/1080]):
            if (x, y, w, h) != box:   # keep the shape of the crop
                k = min((w-24)/rw, (h-68)/rh)
                x, y, w, h = x+(w-24-rw*k)/2, y+(h-68-rh*k)/2, rw*k+24, rh*k+68
            ui.shape(x, y, w, h, "card")
            ui.text(x+28, y+4, w*.4, 52, label, 3.8, "soft", align="left")
            ui.text(x+w*.45, y+4, w*.55-28, 52, "Drag or pinch to adjust", 3.4, "soft", align="right", hide_bind=custom, hide_eq=1)
            ui.shape(x+w-218, y+5, 190, 46, "accent", True, on_tap="reset", need_bind=custom)
            ui.text(x+w-208, y+5, 170, 46, "Reset", 3.6, "on_accent", on_tap="reset", need_bind=custom)
            ui.add("game_view", x+12, y+56, w-24, h-68, id=view, pan=True, src_rect=crop)
        parts.append(Part(tuple(box), tile, (min(560, box[2]), min(560, box[2])*rh/rw+68), hero=not n))
    if not page.get("note"):
        return Flow(*parts, gap=16)
    note = Part((LEFT, BOTTOM-52, RIGHT-LEFT, 48), lambda *r: ui.text(*r, page["note"], 3.6, "soft"), (700, 48), grow=0)
    return Flow(Flow(*parts, gap=16), note, gap=8, ways="c")


KINDS = dict(checklist=checklist, picker=picker, cards=cards, lens=lens)


def panel(spec):
    ui = Layout(spec["theme"])
    pages = []
    for i, page in enumerate(spec["pages"]):
        if len(spec["pages"]) > 1:
            ui.actions[f"tab{i}"] = dict(kind="page", page=f"page{i}")
        pages.append(Page(f"page{i}", KINDS[page["kind"]](ui, f"p{i}", page), top=(tabs(ui, spec, i),)))
    book = Book(ui.widgets, pages, strip_gap=16, margin=24, back=lambda w, h: backdrop(ui, w, h))
    base, ui.wrap = book.base(), True
    return dict(canvas_w=W, canvas_h=H, background=spec["theme"]["paper"], actions=ui.actions,
                flags=ui.flags, derived=ui.derived, pages=base, layouts=book.all())

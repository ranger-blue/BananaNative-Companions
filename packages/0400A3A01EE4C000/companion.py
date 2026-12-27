"""Touch layout for Pokopia's field journal."""
from layouts import Book, Flow, Grid, Over, Page, Part

BUILD = "24B7F2793553D9D274609FDD0DB4B90F"
SOURCE = "journal.c"
INK, MINT, CREAM, LEAF = "#473955", "#614989", "#413951", "#fffdf9"
CHOICE, SELECTED = "#e8dafa", "#ffe795"
TABS = ("Map", "Inventory", "Habitats", "Residents")
EXTRA = ("Storage", "Recipes", "Plan", "Today")
TASKS = ("Challenges at the PC", "Claim the stamp", "Pokémon requests",
         "Water and harvest", "Check the shop", "Dream Island")


def panel():
    actions = {t: dict(kind="page", page=t) for t in TABS + EXTRA}
    actions["waypoint"] = dict(kind="module", action="waypoint", view_reset=True)
    actions["reset"] = dict(kind="view_reset")
    actions["pin"] = dict(kind="module", action="pin", view_reset=True, show_page="Map")
    for action in ("focus", "homes", "area"):
        actions[action] = dict(kind="module", action=action, view_reset=action != "homes")
    for act in ("letter", "all", "recipe", "check", "task", "timer", "batch", "locate", "dex"):
        actions[act] = dict(kind="module", action=act)
    actions["less"] = dict(kind="module", action="batch", argument=-1)
    actions["build"] = dict(kind="module", action="build", show_page="Plan")
    rows = []

    def rect(x, y, w, h, bg, **opts):
        rows.append(dict(type="rect", rect=[x, y, w, h], bg=bg, **opts))

    def image(x, y, w, h, **opts):
        rows.append(dict(type="image", rect=[x, y, w, h], **opts))

    def label(x, y, w, h, text, size, color=CREAM, **opts):
        if text.startswith("$"):
            opts["bind_text"] = text[1:]
            text = ""
        if opts.get("bg") == LEAF and not opts.get("pill"):
            opts["pill"] = True
            rect(x-2, y-2, w+4, h+6, "#c9b9de", pill=True,
                 **{k: v for k, v in opts.items() if k in ("need_bind", "hide_bind", "hide_eq")})
        rows.append(dict(type="label", rect=[x, y, w, h], text=text, text_scale=size, color=color, **opts))

    def button(x, y, w, text, action, **opts):
        label(x, y, w, 80, text, 4.3, INK, bg=CHOICE, pill=True, on_tap=action, **opts)

    def back(w, h):
        image(0, 0, w, h, src="module:paper", cover=True)

    def head(tab):
        def draw(x, y, w, h):
            y += (h-94)/2
            image(x, y, 92, 92, src="module:icon_poke_0132_00_00_00")
            label(x+106, y+8, w-106, 86, "Field journal" if tab == "Map" else tab, 6.7, align="left")
        return Part((27, 8, 509, 94), draw, (440, 94), grow=0)

    def links(tab):
        """The right end of the heading: related pages or the state of this one"""
        def draw(x, y, w, h):
            y += (h-80)/2
            if tab in ("Inventory", "Storage", "Recipes"):
                step = (w+8)/3
                for i, t in enumerate(("Inventory", "Storage", "Recipes")):
                    label(x+step*i, y, step-8, 75, t, 3.8, INK, bg=SELECTED if t == tab else CHOICE, pill=True, on_tap=t)
            elif tab == "Habitats":
                button(x, y, (w-20)*330/680, "$dex", "dex")
                button(x+(w-20)*330/680+20, y, (w-20)*350/680, "Pinned plan", "Plan")
            elif tab in ("Plan", "Residents"):
                wide = min(350, w)
                button(x+w-wide, y, wide, "Habitat Dex" if tab == "Plan" else "$mode", "Habitats" if tab == "Plan" else "locate")
            elif tab == "Today":
                label(x, y, w, 75, "Session reminders", 4, MINT, align="right")
            else:
                label(x, y+2, w, 76, "$status" + tab, 4, MINT, align="right")
        home = {"Habitats": (506, 20, 700, 80), "Plan": (856, 20, 350, 80), "Residents": (856, 20, 350, 80),
                "Today": (554, 20, 652, 80), "Map": (640, 20, 558, 80)}.get(tab, (548, 20, 658, 80))
        return Part(home, draw, (600, 80))

    def bar(tab):
        active = {"Today": "Map", "Storage": "Inventory", "Recipes": "Inventory", "Plan": "Habitats"}.get(tab, tab)

        def draw(x, y, w, h):
            y += (h-112)/2
            rect(x, y, w, 112, "#b6a1cb", pill=True)
            step = (w-16)/4
            for i, t in enumerate(TABS):
                label(x+12+i*step, y+12, step-10, 88, t, 4.5, INK if t == active else CREAM,
                      bg=SELECTED if t == active else LEAF, pill=True, on_tap=t)
        return Part((20, 932, 1200, 112), draw, (740, 112))

    def status(tab):
        return Part((32, 105, 1176, 44), lambda x, y, w, h: label(x, y, w, h, "$status"+tab, 3.4, MINT), (600, 44), grow=0)

    def pager(tab):
        for delta in (-1, 1):
            actions[tab+str(delta)] = dict(kind="module", action=tab, argument=delta)

        def draw(x, y, w, h):
            y, side = y+(h-80)/2, min(250, w*.27)
            button(x, y, side, "‹   Prev", tab+"-1")
            button(x+w-side, y, side, "Next   ›", tab+"1")
            label(x+side+20, y, w-2*side-40, 80, "$page"+tab, 4.3)
        return Part((32, 840, 1176, 80), draw, (580, 80), grow=0)

    def items(tab, home, count, columns, cell, end, tap=None):
        opts = dict(on_tap=tap) if tap else {}

        def draw(i, x, y, w, h):
            key = tab + str(i)
            show = dict(need_bind=key + "on")
            label(x, y, w, h, "", 1, bg=LEAF, **(dict(opts, payload=i) if tap else {}), **show)
            image(x+14, y+(h-72)//2, 72, 72, src_bind=key+"icon", **show)
            label(x+102, y, w-(580-end)-102, h, "$"+key, 4, align="left", **show)
            label(x+w-(580-end), y, 562-end, h, "$"+key+"detail", 3.7, MINT, align="right", **show)

        def empty(x, y, w, h):
            label(x, y+h/2-50, w, 100, "$empty"+tab, 4)
        return Overlaid(home, count, columns, cell, draw, empty)

    class Overlaid(Grid):
        """A table with a message for when it is empty"""
        def __init__(self, home, count, columns, cell, draw, empty, **kw):
            super().__init__(home, count, columns, cell, draw, down=True, **dict(dict(gap=(16, 9), tallest=130), **kw))
            self.empty = empty

        def fill(self, columns, x, y, w, h):
            super().fill(columns, x, y, w, h)
            self.empty(x, y, w, h)

    def field(x, y, w, h):
        rect(x, y, w, h, "#ac90c1")
        x, y, w, h = x+7, y+7, w-14, h-14
        label(x, y, w, h, "$notice", 4.8, bg="#fffaf1")
        # The map scales by width. Show the same stretch of ground along the shorter side.
        rows.append(dict(type="map", rect=[x, y, w, h], id="field", area="field",
                         marker_x_bind="mx", marker_y_bind="my", marker_src="module:pin",
                         follow_window=round(136*w/min(w, h), 2), min_zoom=.34, max_zoom=6, pan_zoom=True,
                         groups={}, need_bind="ready", map_payload=True, on_tap="waypoint"))

    def focus(x, y, w, h):
        y += (h-216)/2
        label(x, y, w, 60, "FOCUS", 3.6, MINT)
        label(x, y+68, w, 78, "$target", 5.2)
        label(x, y+156, w, 60, "$coords", 4)

    def command(i, x, y, w, h):
        y += (h-80)/2
        if i == 3:
            button(x, y, w, "$area", "area", need_bind="multiple")
            label(x, y, w, 80, "$area", 4, MINT, hide_bind="multiple", hide_eq=1)
        else:
            button(x, y, w, ("$focus", "$homes", "Recenter", "", "$today")[i], ("focus", "homes", "reset", "", "Today")[i])

    def hint(x, y, w, h):
        label(x, y, w, h, "Drag or pinch", 3.8, MINT)

    def heading(home, text):
        return Part(home, lambda x, y, w, h: label(x, y, w, h, text, 4.3, MINT), (560, home[3]), grow=0)

    def clock(i, x, y, w, h):
        if w > 1000:
            y += (h-86)/2
            label(x, y, w-768, 86, "$clock"+str(i), 5, bg=LEAF)
            at, top, step = x+w-750, y+3, 190
        else:   # the buttons below the time
            y += (h-184)/2
            label(x, y, w, 86, "$clock"+str(i), 5, bg=LEAF)
            at, top, step = x, y+98, (w+12)/4
        for k, caption in enumerate(("Clear", "15 min", "1 hour", "5:00 AM")):
            button(at+k*step, top, step-12, caption, "timer", payload=i*4+k)

    class Clocks(Grid):
        """Three timers, each on one line or two"""
        def __init__(self):
            super().__init__((32, 184, 1176, 294), 3, 1, (1010, 86), clock, gap=18, options=[1], tallest=110, centre=False)
            self.sizes = [type(self.sizes[0])(620, 588, 1), type(self.sizes[0])(1010, 294, 1)]

        def place(self, out, size, x, y, w, h):
            self.tallest = 110 if w > 1000 else 200
            self.fill(1, x, y, w, h)

    def task(i, x, y, w, h):
        label(x, y, w, h, "", 1, bg=LEAF, on_tap="task", payload=i)
        mid = y+h/2
        label(x+24, mid-26, 52, 52, "", 1, bg=CHOICE, pill=True)
        label(x+32, mid-18, 36, 36, "", 1, bg=MINT, pill=True, need_bind="task"+str(i))
        label(x+98, y, w-118, h, TASKS[i], 4.3, align="left")

    def plan(x, y, w, h):
        label(x, y, w, 90, "$planName", 5.6, bg=LEAF)
        label(x, y+93, w, 62, "$planHint", 4.1, MINT)
        step = min(130, (h-251)/6)
        name = w*500/1176
        for i in range(6):
            t, high, on = y+161+i*step, step-12, dict(need_bind="showPart"+str(i))
            label(x, t, w, high, "", 1, bg=LEAF, on_tap="check", payload=i, **on)
            label(x+30, t, name, high, "$part"+str(i), 4.6, align="left", **on)
            own = dict(x=x+name+34, w=w-name-236)
            label(own["x"], t, own["w"], high, "$own"+str(i), 3.8, "#9b4d3f", hide_bind="enough"+str(i), hide_eq=1, **on)
            label(own["x"], t, own["w"], high, "$own"+str(i), 3.8, "#3f7550", need_bind="enough"+str(i))
            label(x+w-188, t, 158, high, "$count"+str(i), 4.8, MINT, align="right", **on)
        label(x, y+161+6*step+10, w, 80, "$remaining", 5, MINT)

    def habitat(i, x, y, w, h):
        key = "Habitats" + str(i)
        show = dict(need_bind=key + "on")
        label(x, y, w, h, "", 1, bg=LEAF, on_tap="build", payload=i, **show)
        y += (h-164)/2
        label(x+71, y+5, w-356, 62, "$"+key, 4.9, align="left", **show)
        label(x+w-260, y+5, 228, 62, "$"+key+"detail", 4, MINT, align="right", **show)
        for line in range(2):
            label(x+71, y+63+42*line, w-152, 42, "$"+key+str(line), 3.8, "#635d73", align="left", **show)

    def search(x, y, w, h):
        label(x, y, w*580/1176, h, "$query", 4.3, align="left")
        label(x+w*588/1176, y, w*588/1176, h, "$statusStorage", 3.8, MINT, align="right")

    def key(i, x, y, w, h):
        label(x, y, w, h, "ABCDEFGHIJKLMNOPQRSTUVWXYZ‹×"[i], 4.4, INK, bg=CHOICE, on_tap="letter", payload=i, pill=True)

    def craft(x, y, w, h):
        label(x, y, w, 76, "$statusRecipes", 3.8, MINT)
        label(x, y+96, w, 78, "$craftName", 4.6, bg=LEAF)
        button(x, y+183, 90, "−", "less")
        label(x+92, y+183, w-186, 80, "$quantity", 3.6)
        button(x+w-90, y+183, 90, "+", "batch", payload=1)
        for i in range(6):
            label(x, y+275+60*i, w, 56, "$ingredient"+str(i), 4, bg=LEAF, need_bind="showIngredient"+str(i))
        label(x, y+636, w, 70, "$missing", 4.6, MINT)

    body = {
        "Map": Flow(Part((28, 107, 816, 816), field, (580, 580), hero=True),
                    Over(Flow(Part((864, 127, 344, 216), focus, (300, 216), grow=0),
                              Flow(Grid((864, 382, 344, 478), 5, 1, (280, 80), command, gap=19.5, tallest=100),
                                   Part((864, 867, 344, 48), hint, (200, 40), grow=0), gap=8, ways="c")),
                         inset=6, back=lambda x, y, w, h: rect(x, y, w, h, "#ddfffdf9"), home=(858, 112, 356, 812), grow=0), gap=11),
        "Today": Flow(Flow(heading((32, 114, 1176, 62), "Building timers"), Clocks(), gap=8, ways="c"),
                      Flow(heading((32, 506, 1176, 62), "Every day   /   Starts again at 5:00 AM"),
                           Grid((32, 580, 1172, 316), 6, 2, (460, 88), task, gap=(16, 14), tallest=120, centre=False), gap=12, ways="c"), gap=20),
        "Plan": Part((32, 115, 1176, 803), plan, (740, 763)),
        "Habitats": Flow(Overlaid((32, 116, 1176, 698), 4, 1, (760, 164), habitat,
                                  lambda x, y, w, h: label(x, y+314, w, 100, "$emptyHabitats", 4), gap=14, tallest=200), pager("Habitats"), ways="c"),
        "Storage": Flow(Part((32, 112, 1176, 68), search, (600, 68), grow=0),
                        Grid((32, 182, 1168, 151), 28, 14, (64, 70), key, gap=(8, 7), options=[7, 10, 14], tallest=84, grow=.4),
                        items("Storage", (32, 352, 1176, 467), 8, 2, (500, 100), 370), pager("Storage"), ways="c"),
        "Recipes": Flow(Flow(Part((32, 115, 580, 80), lambda x, y, w, h: button(x, y, w, "$all", "all"), (500, 80), grow=0),
                             items("Recipes", (32, 212, 580, 609), 6, 1, (500, 94), 463, "recipe"), pager("Recipes"), ways="c"),
                        Part((628, 116, 580, 706), craft, (500, 706), grow=.5), gap=16),
    }
    for tab in ("Inventory", "Residents"):
        body[tab] = Flow(status(tab), items(tab, (32, 158, 1176, 657), 12, 2, (500, 94), 463, "pin" if tab == "Residents" else None),
                         pager(tab), gap=9, ways="c")
    book = Book(rows, [Page(t, body[t], back, (head(t), links(t)), (bar(t),)) for t in TABS + EXTRA], margin=24)
    markers = dict(count=64, kind="home{i}", x="hx{i}", y="hy{i}", size=48,
                   icon_by_kind={str(i+1): str(i) for i in range(65)}, hide_when_kind=0)
    area = dict(min=[0, -2048], max=[2048, 0], image="module:terrain",
                image_bind="terrain", dynamic_markers=[markers])
    world = dict(atlas="module:atlas", cell=48, icons={str(i): dict(c=i%9, r=i//9) for i in range(65)}, areas=dict(field=area))
    return dict(canvas_w=1240, canvas_h=1080, background="#fff5df", actions=actions, pages=book.base(), map=world, layouts=book.all())

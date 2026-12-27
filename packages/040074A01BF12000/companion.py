"""Bananza terrain map, banana list and layer progress."""
from layouts import Book, Flow, Grid, Page, Part

BUILD = "E25C90C1C136638885659FD55BF8A03B"
SOURCE = "trail.c"
INK, SAND, GOLD, SKY, ROW = "#17141c", "#fff8ea", "#ffd21a", "#ffdf8a", "#2a2230"
SPAN = 1843.2 / 2
KINDS, ABOVE = 12, 16


def panel():
    widgets = []
    actions = {a: dict(kind="module", action=a) for a in
               ("target", "next", "show", "hints", "mark", "drop", "up", "down", "cut", "prev", "more")}
    # Moving to another area starts from a clean view of it.
    for a in ("center", "row", "layer", "home"):
        actions[a] = dict(kind="module", action=a, view_reset=True)
    for a in ("row", "layer", "home"):
        actions[a]["show_page"] = "map"
    actions.update({p: dict(kind="page", page=p) for p in ("map", "bananas", "layers")})

    def add(kind, x, y, w, h, **opts):
        widgets.append(dict(type=kind, rect=[x, y, w, h], **opts))

    def label(x, y, w, h, value, size=4.4, color=SAND, **opts):
        if value.startswith("$"):
            opts["bind_text"], value = value[1:], ""
        add("label", x, y, w, h, text=value, text_scale=size, color=color, **opts)

    def button(x, y, w, value, action, bg=SAND, h=82, **opts):
        extra = {k: opts.pop(k) for k in ("payload",) if k in opts}
        add("image", x, y, w, h, src="module:slab", color=GOLD if bg == GOLD else "#ffffff", **opts)
        label(x+8, y, w-16, h-6, value, 4, INK, on_tap=action, **extra, **opts)

    # The module draws the frame of the default canvas. Other shapes get plain rock and drawn panels.
    def back(art):
        return lambda w, h: add("image", 0, 0, w, h, src_bind=art)

    def rock(w, h):
        add("image", 0, 0, w, h, src_bind="rock", cover=True)

    def title(name):
        def draw(x, y, w, h):
            y += (h-92)/2
            add("image", x, y, 92, 92, src="module:kong")
            label(x+106, y+3, w-110, 86, "$title" if name != "layers" else "The underground", 6, GOLD, align="left")
        return Part((16, 4, 650, 92), draw, (560, 92), grow=0)

    def totals(x, y, w, h):
        y += (h-78)/2
        add("image", x, y+7, 62, 62, src="module:mark-1")
        label(x+70, y, 170, 78, "$bananas", 4.8, align="left")
        add("image", x+262, y+7, 62, 62, src="module:fossil")
        label(x+332, y, 190, 78, "$fossils", 4.8, align="left")

    def tabs(name):
        def draw(x, y, w, h):
            k, y = (w-20)/536, y+(h-82)/2
            for key, caption, wide in (("map", "Map", 150), ("bananas", "Bananas", 206), ("layers", "Layers", 180)):
                button(x, y, wide*k, caption, key, GOLD if key == name else SAND)
                x += wide*k+10
        return Part((32, 962, 556, 82), draw, (540, 82), grow=.6)

    summary = Part((690, 11, 522, 78), totals, (500, 78), grow=0)

    def framed(x, y, w, h):
        """The gold rim that the frame picture has on the default canvas"""
        if (x, y, w, h) != (32, 115, 816, 813):
            label(x-8, y-8, w+16, h+16, "", bg=GOLD)

    def ground(x, y, w, h):
        framed(x, y, w, h)
        label(x, y, w, h, "", bg="#13121e")
        # The map scales by width. Show the same stretch of ground along the shorter side.
        add("map", x, y, w, h, id="mine", area="mine", marker_x_bind="mx", marker_y_bind="my",
            marker_src="module:blank", follow_window=round(300*w/min(w, h*816/813), 2), min_zoom=.25, max_zoom=5, pan_zoom=True,
            groups={}, map_payload=True, on_tap="target")
        label(x+16, y+15, min(470, w-170), 56, "$status", 3.5, SAND, bg="#d917141c", on_tap="cut")
        button(x+w-134, y+15, 118, "Up", "up", need_bind="floors", h=74)
        button(x+w-134, y+97, 118, "Down", "down", need_bind="floors", h=74)

    def panel_back(x, y, w, h):
        if (x, y) != (875, 128):
            label(x-6, y-6, w+12, h+12, "", bg="#e017141c")

    def compass(x, y, w, h):
        panel_back(x, y, w, h)
        if w < 480:   # the arrow above the words
            y, cx = y+(h-492)/2, x+w/2
            add("image", cx-77, y, 154, 154, src_bind="arrow", need_bind="has")
            tx, ty, tw = cx-162, y+164, 324
        else:
            y += (h-328)/2
            add("image", x+16, y+80, 154, 154, src_bind="arrow", need_bind="has")
            tx, ty, tw = x+182, y, w-194
        label(tx, ty, tw, 76, "$range", 6, GOLD, need_bind="has")
        label(tx, ty+74, tw, 50, "$height", 3.9, SKY, need_bind="has")
        add("label", tx+tw/2-138, ty+140, 276, 4, text="", bg="#4b3f50")
        label(tx, ty+160, tw, 58, "$name1", 4.5)
        label(tx, ty+216, tw, 58, "$name2", 4.5)
        label(tx, ty+280, tw, 48, "$note", 3.5, SKY)

    def act(i, x, y, w, h):
        y += (h-82)/2
        if i == 0:
            button(x, y, w, "Next nearest", "next", GOLD, need_bind="canNext")
        elif i == 1:
            button(x, y, w, "Got it", "mark", need_bind="loose")
            button(x, y, w, "Clear pin", "mark", need_bind="pinned")
        else:
            button(x, y, w, "Back to DK", "home", need_bind="away")
            button(x, y, w, "Pin this spot", "drop", need_bind="live")

    def filters(x, y, w, h):
        y += (h-82)/2
        button(x, y, (w-10)*330/580, "$show", "show")
        button(x+(w-10)*330/580+10, y, (w-10)*250/580, "Center on DK", "center")

    def banana(i, x, y, w, h):
        on = dict(need_bind=f"itemon{i}")
        label(x, y, w, h, "", bg=ROW, on_tap="row", payload=i, **on)
        add("image", x+14, y+(h-62)/2, 62, 62, src_bind=f"itemicon{i}", **on)
        side = min(300, w*.36)
        label(x+98, y, w-side-134, h, f"$item{i}", 4.6, align="left", **on)
        label(x+w-side-22, y, side, h, f"$itemat{i}", 4, SKY, align="right", **on)

    def turn(x, y, w, h):
        y += (h-82)/2
        button(x, y, w-372, "$spoilers", "hints")
        label(x+w-362, y, 190, 76, "$pageno", 3.2, SAND)
        button(x+w-164, y, 76, "<", "prev", need_bind="canPrev")
        button(x+w-76, y, 76, ">", "more", GOLD, need_bind="canMore")

    def layer_total(x, y, w, h):
        label(x, y, w, h, "$worldBananas", 4.8, align="right")

    def layer(i, x, y, w, h):
        label(x, y, w, h, "", bg=ROW, on_tap="layer", payload=i)
        label(x, y, 8, h, "", bg=GOLD, need_bind=f"layon{i}")
        y, half = y+(h-80)/2, w-308
        label(x+22, y+2, w-160, 46, f"$layer{i}", 3.9, align="left")
        label(x+22, y+44, half, 32, f"$laybone{i}", 2.8, "#c9bccb", align="left")
        label(x+w-276, y+2, 258, 44, f"$laysum{i}", 3.9, GOLD, align="right")
        add("image", x+w-276, y+50, 258, 20, src_bind=f"laybar{i}")

    def purse(x, y, w, h):
        y += (h-78)/2
        label(x, y, w, 38, "$worldFossils", 3.5, SKY, align="right")
        label(x, y+40, w, 38, "$purse", 3.5, SAND, align="right")

    # Three rows of icons: at DK's height, above and below.
    icons = {str(k + ABOVE*r): dict(c=k-1, r=r) for r in range(3) for k in range(1, KINDS+1)}

    def markers(key, count, size):
        return dict(count=count, kind=key+"{i}", x=key+"x{i}", y=key+"y{i}", size=size,
                    icon_by_kind={k: k for k in icons}, hide_when_kind=0)

    area = dict(min=[-SPAN, -SPAN], max=[SPAN, SPAN], image="", image_bind="terrain",
                dynamic_markers=[markers("trail", 200, 13), markers("site", 110, 50),
                                 markers("goal", 1, 62), markers("ring", 1, 92), markers("kong", 1, 74)])
    world = dict(atlas="module:sites", cell=64, icons=icons, areas=dict(mine=area))

    def pages(art):
        return [
            Page("map", Flow(Part((32, 115, 816, 813), ground, (560, 560), hero=True),
                             Flow(Part((875, 128, 326, 492), compass, (326, 492), (520, 328), grow=0),
                                  Grid((875, 646, 326, 274), 3, 1, (250, 82), act, tallest=110, grow=0)), gap=26),
                 art("frame"), top=(title("map"), summary),
                 bottom=(tabs("map"), Part((618, 962, 590, 82), filters, (520, 82)))),
            Page("bananas", Grid((48, 122, 1144, 792), 9, 1, (720, 80), banana, gap=9, tallest=110, options=[1]),
                 art("sheet"), top=(title("bananas"), summary),
                 bottom=(tabs("bananas"), Part((600, 962, 608, 82), turn, (580, 82)))),
            Page("layers", Grid((48, 122, 1142, 792), 18, 2, (500, 80), layer, gap=(10, 9), tallest=110),
                 art("sheet"), top=(title("layers"), Part((690, 11, 520, 78), layer_total, (500, 78), grow=0)),
                 bottom=(tabs("layers"), Part((600, 962, 606, 78), purse, (520, 78)))),
        ]
    base = Book(widgets, pages(back)).base()
    more = Book(widgets, pages(lambda art: rock), margin=24).all()
    return dict(canvas_w=1240, canvas_h=1080, background=INK, actions=actions, pages=base, map=world, layouts=more)

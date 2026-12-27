"""Grand Prix board. All coordinates and statistics come from race.c."""
from layouts import Book, Flow, Grid, Page, Part

BUILD = "F5D2AABBE31E639E38132F8D23AA5E3D"
SOURCE = "race.c"
NAVY, SKY, SUN = "#091832", "#a9e4ff", "#ffdf53"
MINT, CORAL, WHITE, BLUE = "#5bffce", "#ff8f78", "#ffffff", "#58b7ff"
LIVE, WAITING = dict(hide_bind="live", hide_eq=0), dict(hide_bind="live", hide_eq=1)


def panel():
    actions = {
        "map": dict(kind="page", page="map"),
        "board": dict(kind="page", page="board"),
        "follow": dict(kind="module", action="follow", show_page="map"),
        "leader": dict(kind="module", action="leader"),
        "zoom": dict(kind="module", action="zoom"),
    }
    widgets = []

    def box(x, y, w, h, bg, **kw):
        widgets.append(dict(type="rect", rect=[x, y, w, h], bg=bg, **kw))

    def text(x, y, w, h, s, size, color=WHITE, **kw):
        if s.startswith("$"):
            kw["bind_text"], s = s[1:], ""
        kind = "value" if "bind" in kw else "label"
        widgets.append(dict(type=kind, rect=[x, y, w, h], text=s, text_scale=size, color=color, **kw))

    def picture(x, y, w, h, **kw):
        widgets.append(dict(type="image", rect=[x, y, w, h], **kw))

    def back(w, h):
        picture(0, -80, 1240, 1240, src="module:loading", cover=True)
        box(0, 0, w, h, "#d206152d", need_bind="live", cover=True)

    def waiting(w, h):
        k = min(w/1240, h/1080)
        picture((w-1000*k)/2, h*224/1080, 1000*k, 475*k, src="module:logo", **WAITING)
        text((w-600*k)/2, h*808/1080, 600*k, 102*k, "Start a Grand Prix race", 5.2*k, NAVY, bg=SUN, pill=True, **WAITING)

    def heading(page):
        def draw(x, y, w, h):
            y += (h-103)/2
            picture(x, y, 216, 103, src="module:logo", need_bind="live")
            text(x+240, y+10, w-560, 84, "$title", 5.4, align="left", need_bind="live")
            text(x+w-296, y+9, 296, 84, "Standings" if page == "map" else "Race map",
                 4.7, NAVY, bg=SUN, pill=True, on_tap="board" if page == "map" else "map", need_bind="live")
        return Part((28, 12, 1176, 103), draw, (820, 103))

    def driver(j, x, y, w, h):
        box(x, y, w, h, "#e614305a" if j % 2 else "#e61b3d6d", need_bind="live", on_tap="follow", payload=j)
        box(x, y, w, h, "#1b6d66", need_bind=f"me{j}", **LIVE)
        box(x, y, w, h, "#2b5fa8", need_bind=f"pick{j}", **LIVE)
        box(x, y, 8, h, [SUN, "#dce9ff", "#ffae85"][j] if j < 3 else "#45759a", need_bind="live")
        text(x+14, y, 62, h, str(j+1), 4.7, SKY, need_bind="live")
        y += (h-105)/2
        picture(x+78, y+11, 82, 82, src_bind=f"face{j}", need_bind=f"named{j}", **LIVE)
        text(x+170, y+9, w-178, 50, f"$row{j}", 3.9, align="left", need_bind="live")
        text(x+170, y+56, w-178, 40, f"$gap{j}", 3.2, SKY, align="left", need_bind="live")

    def hint(x, y, w, h):
        text(x, y, w, 28, "Tap a driver to follow them on the map", 2.7, SKY, need_bind="live")

    def track(framed):
        return Part((36, 136, 900, 908), lambda *r: race_map(box, text, picture, framed), (600, 605), fixed=True, limit=3, hero=True)

    side = Flow(Part((952, 136, 252, 214), lambda *r: place(box, text), (240, 204), fixed=True),
                *(Part((952, y, 252, 222), lambda *r, i=i: rival(i, box, text, picture), (240, 211), fixed=True)
                  for i, y in enumerate((362, 592, 822))), gap=8)
    board = Flow(Grid((36, 136, 1168, 866), 24, 3, (330, 96), driver, gap=(14, 10), down=True, tallest=120, options=[2, 3, 4, 6]),
                 Part((36, 1010, 1168, 28), hint, (500, 28), grow=0), gap=4, ways="c")

    def pages(framed):
        return [Page("map", Flow(track(framed), side, gap=16), back, (heading("map"),), last=waiting),
                Page("board", board, back, (heading("board"),), last=waiting)]
    base = Book(widgets, pages(False)).base()
    more = Book(widgets, pages(True)).all()
    return dict(canvas_w=1240, canvas_h=1080, background=NAVY, actions=actions, pages=base, layouts=more)


def race_map(box, text, picture, framed):
    box(36, 136, 900, 908, "#b0143354", need_bind="live")
    # The close-up runs past the frame. Loaders that know layouts clip it. On the default canvas the backdrop is laid over it again.
    clip = dict(clip=[36, 136, 900, 908]) if framed else {}
    picture(86, 190, 800, 800, src_bind="course", need_bind="mapped", **LIVE)
    picture(-514, -410, 2000, 2000, src_bind="course", need_bind="close", x_bind="mapX", y_bind="mapY", **LIVE, **clip)
    if not framed:
        for x, y, w, h in [(0, 0, 1240, 136), (0, 1044, 1240, 36), (0, 136, 36, 908), (936, 136, 304, 908)]:
            picture(x, y, w, h, src="module:loading", need_bind="close", **LIVE,
                    src_rect=[x/1240, (y+80)/1240, (x+w)/1240, (y+80+h)/1240])
            box(x, y, w, h, "#d206152d", need_bind="close", **LIVE)

    def kart(cx, cy, size, ring, face, label, named, shown, tap=None, payload=0, **at):
        for grow, color in [(4 if size > 50 else 2, NAVY), (0, ring)]:
            d = size+2*grow
            box(cx-d//2, cy-d//2, d, d, color, pill=True, need_bind=shown, **LIVE, **at)
        inner = size-8
        text(cx-inner//2, cy-inner//2, inner, inner, label, 3, NAVY, need_bind=shown, hide_bind=named, hide_eq=1, **at)
        picture(cx-inner//2, cy-inner//2, inner, inner, src_bind=face, need_bind=named, hide_bind=shown, hide_eq=0, **at)
        if tap:
            box(cx-34, cy-34, 68, 68, "#00000000", need_bind=shown, on_tap=tap, payload=payload, **LIVE, **at)

    for j in range(23, -1, -1):
        kart(486, 590, 42, "#dfebff", f"face{j}", str(j+1), f"named{j}", f"on{j}", "follow", j,
             x_bind=f"x{j}", y_bind=f"y{j}")
    kart(486, 590, 56, BLUE, "cardFace2", "1", "cardKnown2", "rivalOn", "leader", x_bind="rivalX", y_bind="rivalY")
    kart(486, 590, 66, MINT, "myFace", "Y", "myNamed", "live", x_bind="myX", y_bind="myY")

    for x, key, art, width in [(54, "coinVisible", "module:coin", 60), (722, "hasItem", "$firstItem", 96),
                               (828, "reserve", "$secondItem", 76)]:
        src = dict(src_bind=art[1:]) if art.startswith("$") else dict(src=art)
        picture(x, 196-width//2, width, width, need_bind=key, **src, **LIVE)
    text(116, 163, 82, 66, "", 4.9, SUN, bind="coins", need_bind="coinVisible", **LIVE)
    box(790, 962, 132, 68, NAVY, pill=True, need_bind="canZoom", on_tap="zoom", **LIVE)
    text(790, 962, 132, 68, "Zoom", 3.6, SUN, need_bind="mapped", **LIVE)
    text(790, 962, 132, 68, "Whole", 3.6, SUN, need_bind="close", **LIVE)
    box(300, 150, 372, 92, "#c4283f", pill=True, need_bind="warning", **LIVE)
    picture(312, 156, 80, 80, src_bind="danger", need_bind="warning", **LIVE)
    text(396, 150, 262, 92, "Incoming!", 5, need_bind="warning", **LIVE)
    for i, (caption, key) in enumerate([("LAP", "elapsed"), ("LAST", "lastTime"), ("BEST", "bestTime")]):
        x, shown = 54+243*i, dict(need_bind="timed" if i == 0 else "completed", **LIVE)
        box(x, 962, 233, 68, NAVY, pill=True, **shown)
        text(x+14, 962, 72, 68, caption, 2.9, SKY, **shown)
        text(x+90, 962, 128, 68, "$"+key, 4, **shown)


def place(box, text):
    x, w = 952, 252
    box(x, 136, w, 214, "#e61b3d6d", need_bind="live")
    text(x, 146, w, 128, "", 13, MINT, bind="position", need_bind="live")
    text(x+14, 278, 112, 40, "$lap", 3.6, SKY, align="left", need_bind="live")
    text(x+138, 278, 100, 40, "$progress", 3.6, align="right", need_bind="live")
    box(x+16, 324, 220, 12, "#0c1f3f", pill=True, need_bind="live")
    for part in range(20):
        box(x+16+part*11, 324, 11, 12, MINT, need_bind="live", hide_bind="filled", keep_min=part*5+1)


def rival(i, box, text, picture):
    x, w, y = 952, 252, (362, 592, 822)[i]
    caption, none, words = [("AHEAD", "leading", "You lead"), ("BEHIND", "trailing", "Last place"), ("$watch", "mine2", "That’s you!")][i]
    here = dict(need_bind=f"card{i}", **LIVE)
    tap = dict(on_tap="leader") if i == 2 else {}
    box(x, y, w, 222, "#e614305a", need_bind="live", **tap)
    box(x, y, 8, 222, [MINT, CORAL, BLUE][i], need_bind="live")
    text(x+20, y+10, 216, 36, caption, 3.2, SKY, align="left", need_bind="live")
    picture(x+18, y+50, 104, 104, src_bind=f"cardFace{i}", need_bind=f"cardKnown{i}", hide_bind=f"card{i}", hide_eq=0)
    # Mint means the gap is moving your way.
    for state, color in [(0, WHITE), (1, [MINT, CORAL][i % 2]), (2, [CORAL, MINT][i % 2])] if i < 2 else [(0, WHITE)]:
        text(x+126, y+62, 116, 76, f"$cardGap{i}", 5.4, color, need_bind=f"card{i}",
             **(dict(hide_bind=f"cardTrend{i}", keep_min=state, keep_max=state) if i < 2 else LIVE))
    text(x+18, y+162, 224, 46, f"$cardName{i}", 3.7, align="left", **here)
    text(x+12, y+62, 232, 90, words, 4.5, SKY, need_bind=none, **LIVE)

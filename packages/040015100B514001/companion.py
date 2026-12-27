"""Touch-screen course notebook and badge collection for both editions."""
import json
from pathlib import Path

from layouts import Book, Flow, Grid, Over, Page, Part

BUILD = "EC47E6F8846D2A7B6892E2682845C725"
SWITCH_BUILD = "FF773E90972D544EB79406EAA65396D5"
SOURCE = "wonder.c"
VIEWS = [("coins",), ("plan", "target"), ("row",), ("shelf",)]   # the values that show each view, of which one is open

# What the boost badges do. The checklist has no room for it.
EFFECTS = {
    "Coin Reward": "Earn coins for every enemy you defeat",
    "Add ! Blocks": "Extra ! Blocks appear in courses",
    "Auto Super Mushroom": "Start each course with a Super Mushroom",
    "Rhythm Jump": "Jump to the beat to earn coins",
    "Safety Bounce": "Bounce out of pits, lava and poison once per fall",
    "Sensor": "Points out nearby Wonder Flowers and 10-flower coins",
    "Coin Magnet": "Pulls in nearby coins and flower coins",
    "Sound Off?": "Strange voices join in",
}


def badge_rows(switch):
    """Name, effect and place of every badge, in the order of the table in badges.h."""
    rows = []
    spec = json.loads(Path(__file__).with_name("panel.json").read_text())
    for page in spec["pages"]:
        for name, note, *_ in page["rows"]:
            effect, _, place = note.rpartition("  /  ")
            if name.startswith("All "):
                effect = f"Every power-up turns into {name[4:-6]} form"
            if not (switch and name in spec["switch_2_only"]):
                rows.append((name, effect or EFFECTS[name], f"{page['tab']} badge   ·   {place}"))
    return rows


def panel(switch=False):
    ink, sea, cream, gold, green = "#173757", "#067c89", "#fffbed", "#ffd548", "#b8ec68"
    widgets, actions = [], {}

    def add(kind, x, y, w, h, tap=None, **kw):
        if tap:
            actions[tap] = dict(kind="module", action=tap)
            kw["on_tap"] = tap
        widgets.append(dict(type=kind, rect=[x, y, w, h], **kw))

    def text(x, y, w, h, s, size, color=ink, **kw):
        if s.startswith("$"):
            kw["bind_text"], s = s[1:], ""
        add("label", x, y, w, h, text=s, text_scale=size, color=color, **kw)

    def button(x, y, w, s, key, bg=cream, **kw):
        for dy, shade in [(9, ink), (0, bg)]:
            text(x, y+dy, w, 94, "", 1, bg=shade, pill=True, tap=key, **kw)
        text(x+12, y, w-24, 94, s, 5.3, tap=key, **kw)

    # Coins still to collect are outlines, as on the map.
    def coin(x, y, d, i, tap, **kw):
        kw["tap"] = tap
        text(x, y, d, d, "", 1, bg="#4d3384", pill=True, **kw)
        text(x+9, y+9, d-18, d-18, "10", d/27, "#4d3384", bg=cream, pill=True, hide_bind=f"got{i}", hide_eq=1, **kw)
        add("image", x+7, y+7, d-14, d-14, src="module:coin", hide_bind=f"missing{i}", hide_eq=1, **kw)

    card, plan, active = dict(need_bind="card"), dict(need_bind="plan"), dict(need_bind="interactive")
    shelf, worlds = dict(need_bind="shelf"), dict(need_bind="worlds")
    badges = badge_rows(switch)

    def head(x, y, w, h):
        y += (h-130)/2
        button(x, y+10, 128, "‹", "left", **worlds)
        button(x+w-128, y+10, 128, "›", "right", **worlds)
        text(x+144, y, w-288, 72, "$world", 6.4, "#ffffff")
        text(x+155, y+71, w-310, 49, "$summary", 3.9, cream)

    def paper(x, y, w, h):
        text(x, y, w, h, "", 1, bg=cream)

    def title(x, y, w, h):
        text(x, y+(h-88)/2, w, 88, "$title", 6.1, **card)

    def photo(x, y, w, h):
        text(x, y, 704, 396, "$placeholder", 4, bg="#cae9dd", **card)
        add("image", x, y, 704, 396, src_bind="preview", need_bind="photo")
        text(x, y+413, 704, 66, "$rating", 4.4, sea, **card)

    def info(x, y, w, h):
        text(x+9, y, 386, 78, "$status", 4.6, "#ffffff", bg=sea, pill=True, **card)
        text(x+6, y+107, 390, 58, "10-flower coins", 4.5, **card)
        for i in range(3):
            coin(x+13+i*127, y+171, 117, i, f"coin{i}", need_bind="coins")
        text(x+7, y+177, 390, 98, "None here", 4.2, sea, need_bind="noCoins")
        text(x, y+287, 402, 58, "$collected", 4.1, sea, **card)
        add("image", x+37, y+364, 97, 97, src="module:seed", need_bind="seeds")
        text(x+138, y+358, 256, 50, "Wonder Seeds", 3.9, **card)
        text(x+135, y+408, 262, 63, "$target", 4.9, **card)

    def plan_title(x, y, w, h):
        text(x, y+(h-76)/2, w, 76, "$title", 5.6, **plan)

    def picture(x, y, w, h):
        add("image", x, y, w, h, src_bind="plan_image", **plan)
        text(x, y, w, h, "This coin has no fixed place", 4.6, bg="#cae9dd", need_bind="unplaced")

    def choice(i, x, y, w, h):
        tap = f"coin{i}"
        text(x, y, w, h, "", 1, bg="#e0f2e7", pill=True, tap=tap, **plan)
        text(x, y, w, h, "", 1, bg=gold, pill=True, tap=tap, need_bind=f"target{i}")
        y += (h-124)/2
        text(x+13, y+13, 98, 98, "", 1, bg="#4d3384", pill=True, tap=tap, **plan)
        for flag, bg, color in [(f"missing{i}", cream, "#4d3384"), (f"got{i}", "#8b5be0", "#ffffff")]:
            text(x+21, y+21, 82, 82, str(i+1), 5.6, color, bg=bg, pill=True, tap=tap, hide_bind=flag, hide_eq=0, **plan)
        text(x+121, y+9, w-136, 56, f"$coin{i}", 4.4, align="left", tap=tap, **plan)
        text(x+121, y+58, w-136, 50, f"$where{i}", 3.7, sea, align="left", tap=tap, **plan)

    def course(i, x, y, w, h):
        row = dict(need_bind=f"row{i}", tap=f"pick{i}")
        text(x, y, w, h, "", 1, bg="#e0f2e7" if i%2 else "#fff0bc", pill=True, **row)
        text(x+35, y, w-334, h, f"$name{i}", 4.7, align="left", **row)
        text(x+w-285, y, 248, h, f"$state{i}", 4.2, sea, **row)

    def badge(i, x, y, w, h):
        tap = dict(tap="badge", payload=i)
        d = min(w, h)
        x, y = x+(w-d)/2, y+(h-d)/2
        text(x, y, d, d, "", 1, bg=gold, pill=True, need_bind=f"at{i}")
        add("image", x+6, y+6, d-12, d-12, src_bind=f"icon{i}", **tap, **shelf)

    def about(x, y, w, h):
        def line(field, dy, high, size, color=ink, right=0):
            text(x+8, y+dy, w-16-right, high, "", size, color, align="left", text_bind="badge",
                 text_map={str(i): row[field] for i, row in enumerate(badges)}, **shelf)
        line(0, 0, 66, 6.1, right=270)
        line(1, 66, 50, 4.5)
        line(2, 116, 46, 4.1, sea)
        for flag, bg, color, s in [("has", sea, "#ffffff", "Collected"), ("lacks", "#e0f2e7", ink, "Missing")]:
            text(x+w-250, y+4, 250, 62, s, 4.2, color, bg=bg, pill=True, need_bind=flag)

    def empty(x, y, w, h):
        text(x, y, w, h, "$empty", 5.2, need_bind="emptyState")

    def turn(x, y, w, h):
        y += (h-103)/2
        side = w*272/1172
        middle = w-2*side-48
        button(x, y, side, "‹  Prev", "prev", **active)
        button(x+side+24, y, middle, "$middle", "middle", gold, need_bind="toggle")
        text(x+side+24, y, middle, 94, "$middle", 5.3, need_bind="pageInfo")
        button(x+w-side, y, side, "Next  ›", "next", **active)

    def find(x, y, w, h):
        y += (h-103)/2
        third = (w-32)/3
        button(x, y, third, "$index", "index", green, **active)
        button(x+third+16, y, third, "$badges", "badges", green, **active)
        button(x+2*(third+16), y, third, "$find", "find", **active)

    views = Over(
        Flow(Part((54, 177, 1132, 88), title, (560, 88), grow=0),
             Flow(Part((58, 285, 704, 479), photo, fixed=True), Part((783, 290, 402, 471), info, fixed=True)), ways="c"),
        Flow(Part((58, 171, 1124, 76), plan_title, (560, 76), grow=0),
             Flow(Part((58, 251, 1124, 384), picture, (702, 240), fixed=True, limit=2, hero=True),
                  Grid((58, 651, 1124, 124), 3, 3, (330, 124), choice, gap=19, tallest=150, grow=0)), ways="c"),
        Grid((54, 186, 1132, 569), 5, 1, (700, 101), course, gap=16, tallest=130),
        Flow(Grid((54, 183, 1132, 414), len(badges), 9, (84, 84), badge, gap=6, tallest=170),
             Part((54, 611, 1132, 164), about, (640, 164), grow=0), ways="c"),
        Part((65, 320, 1110, 180), empty, (500, 180)),
        inset=22, back=paper, home=(32, 163, 1176, 627))
    body = Flow(views, Flow(Part((34, 808, 1172, 103), turn, (740, 103), grow=0),
                            Part((34, 937, 1172, 103), find, (740, 103), grow=0), gap=30), gap=24)
    book = Book(widgets, [Page("notebook", body, lambda w, h: add("image", 0, 0, 1240, 1080, src="module:sky", cover=True, cover_y=0),
                               top=(Part((36, 17, 1168, 130), head, (740, 130)),))])
    return dict(canvas_w=1240, canvas_h=1080, background=sea, actions=actions, pages=book.base(), layouts=book.all())

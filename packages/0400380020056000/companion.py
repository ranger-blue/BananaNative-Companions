"""Raid briefing, workshop planner and material shelf."""
from layouts import Book, Flow, Grid, Over, Page, Part

BUILD = "663C2E087A083F05307F229DFC4042D5"
SOURCE = "raids.c"
INK, LIME, ORANGE, WHITE = "#15151f", "#daff48", "#ff7355", "#fff9e9"
GRAPE, CARD, LILAC = "#b3a5dc", "#f0302d43", "#cfc4f2"


def panel():
    actions = {a: dict(kind="module", action=a) for a in
               ("prev", "next", "goal", "guide", "foe", "plan", "earlier", "later", "item")}
    actions |= {a: dict(kind="module", action=a, show_page="raids") for a in ("find", "hunt")}
    tabs = [("raids", "Raids"), ("workshop", "Workshop"), ("shelf", "Collection")]
    actions |= {"to_"+page: dict(kind="page", page=page) for page, _ in tabs}
    widgets = []

    def text(x, y, w, h, s, size, color=WHITE, **kw):
        if s.startswith("$"):
            kw["bind_text"], s = s[1:], ""
        widgets.append(dict(type="label", rect=[x, y, w, h], text=s, color=color, text_scale=size, **kw))

    def box(x, y, w, h, bg, **kw):
        widgets.append(dict(type="rect", rect=[x, y, w, h], bg=bg, **kw))

    def picture(x, y, w, h, src, **kw):
        key = {"src_bind": src[1:]} if src.startswith("$") else {"src": "module:"+src}
        widgets.append(dict(type="image", rect=[x, y, w, h], **key, **kw))

    def button(x, y, w, s, action, bg=LIME, size=4.4, **kw):
        box(x, y, w, 80, bg, pill=True, on_tap=action, **kw)
        text(x+18, y, w-36, 80, s, size, INK, on_tap=action, **kw)

    def top(page):
        def tab(i, x, y, w, h):
            name, label = tabs[i]
            button(x, y, w, label, "to_"+name, LIME if name == page else GRAPE, 4.8)

        def stat(i, x, y, w, h):
            text(x, y, w, h, f"$stat{i}", 4, LIME if i == 0 else WHITE)
        return (Grid((28, 16, 1184, 80), 3, 3, (232, 80), tab, gap=10, options=[3], tallest=80),
                Grid((28, 104, 1184, 52), 4, 4, (170, 52), stat, gap=8, options=[4], tallest=80))

    parts = dict(raids=raids, workshop=workshop, shelf=shelf)
    pages = [Page(name, parts[name](text, box, picture, button), lambda w, h: picture(0, 0, w, h, "ink", cover=True), top=top(name))
             for name, _ in tabs]
    book = Book(widgets, pages, strip_gap=12)
    return dict(canvas_w=1240, canvas_h=1080, background=INK, actions=actions, pages=book.base(), layouts=book.all())


def raids(text, box, picture, button):
    def banner(x, y, w, h):
        high = h-52
        # The art is 1184 by 270. Trim its sides or its height to fill another shape.
        across, down = min(1, w/high/(1184/270)), min(1, high/w*(1184/270))
        trim = {} if across > .999 and down > .999 else dict(
            src_rect=[round(v, 4) for v in ((1-across)/2, (1-down)/2, (1+across)/2, (1+down)/2)])
        picture(x, y, w, high, "$banner", need_bind="art", **trim)
        picture(x-16, y-22, 214, 72, "tape", color=LIME, need_bind="art")
        picture(x+w-200, y+high-40, 216, 74, "tape", color=ORANGE, flip_y=True, need_bind="art")
        box(x, y+high-86, w, 86, "#c815151f", need_bind="art")
        side = min(366, w*.36)
        text(x+24, y+high-86, w-side-58, 86, "$title", 6, align="left")
        text(x+w-side-24, y+high-86, side, 86, "$level", 5, LIME, align="right", hide_bind="danger", hide_eq=2)
        text(x+w-side-24, y+high-86, side, 86, "$level", 5, ORANGE, align="right", need_bind="danger", hide_bind="danger", hide_eq=1)
        text(x, y+high+8, 480, 44, "$status", 3.7, LILAC, align="left")
        text(x+492, y+high+8, 200, 44, "$where", 3.7, LILAC)

    def foe(i, x, y, w, h):
        on = dict(need_bind=f"foe{i}")
        box(x, y, w, h, CARD, on_tap="foe", payload=i, **on)
        box(x, y, w, h, "#5a4b8c", need_bind=f"foeon{i}")
        art = h-46
        picture(x+(w-art)/2, y+6, art, art, f"$foeart{i}", **on)
        text(x+8, y+h-40, w-16, 36, f"$foename{i}", 3.1, **on)

    def tips(x, y, w, h):
        box(x, y, w, h, CARD)
        text(x+24, y+10, w-336, 50, "$foe", 4.3, LIME, align="left")
        text(x+w-312, y+10, 288, 50, "$moretip", 3.4, LILAC, align="right")
        row = (h-120)/4
        for i in range(4):
            text(x+24, y+62+i*row, w-48, row, f"$tip{i}", 3.7*min(1.3, row/42), align="left")
        end = y+h-48
        text(x+24, end, 90, 42, "Drops", 3.4, LILAC, align="left", need_bind="drop")
        picture(x+122, end-8, 54, 54, "$dropart", need_bind="drop")
        have = min(398, w*.33)
        text(x+186, end, w-have-226, 42, "$dropname", 3.7, align="left", need_bind="drop")
        text(x+w-have-24, end, have, 42, "$drophave", 3.7, LIME, align="right", need_bind="drop")

    def controls(x, y, w, h):
        y += (h-80)/2
        side = 132*min(1, w/1000)
        room = w-2*side-36
        button(x, y, side, "‹", "prev", WHITE)
        button(x+side+12, y, room*604/884, "$goal", "goal", LIME, 4)
        button(x+side+24+room*604/884, y, room*280/884, "$guide", "guide", ORANGE, 4)
        button(x+w-side, y, side, "›", "next", WHITE)

    return Flow(Part((28, 168, 1184, 304), banner, (700, 270), grow=1),
                Grid((28, 478, 1184, 176), 5, 5, (220, 176), foe, gap=11, options=[1, 3, 5], tallest=240, grow=.6),
                Flow(Part((28, 664, 1184, 288), tips, (880, 288), grow=.6),
                     Part((28, 962, 1184, 80), controls, (740, 80), grow=0), ways="c"), gap=12)


def workshop(text, box, picture, button):
    def total(x, y, w, h):
        text(x, y, w*.6, h, "$shopsum", 4.6, LIME, align="left")
        text(x+w*.6+6, y, w*.4-6, h, "$shopdone", 3.6, LILAC, align="right")

    def plan(i, x, y, w, h):
        on = dict(need_bind=f"plan{i}")
        box(x, y, w, h, CARD, on_tap="plan", payload=i, **on)
        box(x, y, w, h, "#5a4b8c", need_bind=f"planon{i}")
        box(x, y, 10, h, LIME, need_bind=f"planready{i}")
        y += (h-112)/2
        picture(x+22, y+11, 90, 90, f"$planart{i}", need_bind=f"planpic{i}")
        text(x+128, y+8, w-142, 52, f"$planname{i}", 4, align="left", **on)
        text(x+128, y+58, w-142, 44, f"$planstate{i}", 3.4, LILAC, align="left", **on, hide_bind=f"planready{i}", hide_eq=1)
        text(x+128, y+58, w-142, 44, f"$planstate{i}", 3.4, LIME, align="left", need_bind=f"planready{i}")

    def pager(x, y, w, h):
        button(x, y, 170, "‹", "earlier", WHITE)
        text(x+180, y, w-360, 80, "$shoppage", 4)
        button(x+w-170, y, 170, "›", "later", WHITE)

    def head(x, y, w, h):
        picture(x+6, y, 150, 150, "$planart", need_bind="planpic")
        text(x+176, y, w-178, 44, "$plankind", 3.4, LILAC, align="left", need_bind="plan")
        text(x+176, y+44, w-178, 60, "$planname", 5, align="left", need_bind="plan")
        text(x+176, y+106, w-178, 48, "$planstate", 3.7, LIME, align="left", need_bind="planready")
        text(x+176, y+106, w-178, 48, "$planstate", 3.7, ORANGE, align="left", hide_bind="planready", hide_eq=1)

    def need(i, x, y, w, h):
        on = dict(need_bind=f"need{i}")
        tap = dict(on_tap="find", payload=i-2) if i > 1 else {}
        box(x, y, w, h, "#c815151f", **tap, **on)
        y += (h-104)/2
        if i > 1:
            picture(x+14, y+12, 80, 80, f"$needart{i}", need_bind=f"needpic{i}")
            text(x+108, y+10, w-278, 46, f"$needname{i}", 3.6, align="left", **on)
            text(x+108, y+56, w-278, 38, f"$needfrom{i}", 2.9, LILAC, align="left", **on)
        else:
            text(x+24, y, w-198, 104, f"$needname{i}", 4, align="left", **on)
        text(x+w-168, y, 152, 104, f"$needcount{i}", 4, LIME, align="right", need_bind=f"needok{i}")
        text(x+w-168, y, 152, 104, f"$needcount{i}", 4, ORANGE, align="right", hide_bind=f"needok{i}", hide_eq=1, **on)

    shelf = Flow(Part((28, 166, 550, 60), total, (520, 60), grow=0),
                 Grid((28, 232, 550, 722), 6, 1, (520, 112), plan, gap=10, tallest=150),
                 Part((28, 962, 550, 80), pager, (520, 80), grow=0), gap=10, ways="c")

    detail = Flow(Part((616, 190, 578, 154), head, (520, 154), grow=0),
                  Grid((616, 362, 578, 654), 6, 1, (520, 104), need, gap=10, tallest=130), gap=18, ways="c")
    return Flow(shelf, Over(detail, inset=18, back=lambda x, y, w, h: box(x, y, w, h, CARD), home=(598, 168, 614, 874)), gap=20)


def shelf(text, box, picture, button):
    names = ["Raids cleared", "Briny Scrolls", "Relics", "Compasses", "Gadgets"]

    def total(i, x, y, w, h):
        box(x, y, w, h, CARD)
        y += (h-122)/2
        text(x, y+4, w, 74, f"$total{i}", 6, LIME)
        text(x+8, y+74, w-16, 40, names[i], 3.2, LILAC)

    def item(i, x, y, w, h):
        on = dict(need_bind=f"item{i}")
        box(x, y, w, h, CARD, on_tap="item", payload=i, **on)
        box(x, y, w, h, "#5a4b8c", need_bind=f"itemon{i}")
        y += (h-194)/2
        picture(x+w/2-55.5, y+12, 110, 110, f"$itemart{i}", **on)
        text(x+6, y+126, w-12, 60, f"$itemhave{i}", 5, **on, hide_bind=f"itemnone{i}", hide_eq=1)
        text(x+6, y+126, w-12, 60, "0", 5, ORANGE, need_bind=f"itemnone{i}")

    def about(x, y, w, h):
        box(x, y, w, h, CARD)
        y += (h-250)/2
        text(x+28, y+18, w-56, 70, "$itemname", 5.6, align="left")
        text(x+28, y+94, w-56, 60, "$itemuse", 4.2, LILAC, align="left")
        text(x+28, y+164, w-56, 60, "$itemfrom", 4.2, LIME, align="left")

    def hunt(x, y, w, h):
        button(x, y+(h-80)/2, w, "Show this raid", "hunt", LIME, need_bind="itemfind")

    return Flow(Grid((28, 168, 1184, 122), 5, 5, (138, 122), total, gap=11, options=[5], tallest=150, grow=0),
                Grid((28, 299, 1184, 398), 16, 8, (128, 194), item, gap=(8, 10), options=[4, 6, 8], tallest=230),
                Flow(Part((28, 705, 1184, 250), about, (700, 250), grow=.5),
                     Part((28, 962, 1184, 80), hunt, (700, 80), grow=0), ways="c"), gap=14)

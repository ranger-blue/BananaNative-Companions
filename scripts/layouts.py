"""Arrange the parts of a page for any screen shape.

A page is a set of parts. Each part names its place on the default canvas and the smallest
size it can be drawn at. For another shape the parts are split into rows and columns, in
reading order, so that the canvas is as small and therefore the text as large as possible.
"""
from dataclasses import dataclass

BASE = (1240, 1080)
# Upright phones to ultrawide monitors. The loader takes the nearest and extends the background.
SHAPES = [(9, 20), (9, 16), (2, 3), (4, 5), (1, 1), (4, 3), (16, 10), (16, 9), (21, 9)]
MARGIN, GAP = 28, 14
FLOOR = 1/28   # Android keeps its swipe-up bar over the bottom edge
AREA = .8 * BASE[0] * BASE[1]   # a sparse page must not turn into a few giant words


@dataclass
class Size:
    w: float
    h: float
    plan: object = None


def pareto(sizes):
    """Drop every size that another one undercuts in both directions."""
    kept = []
    for s in sorted(sizes, key=lambda s: (s.w, s.h)):
        if not kept or s.h < kept[-1].h-.01:
            kept.append(s)
    return kept


def scaled(widget, k, dx, dy):
    """Move and enlarge a widget with everything that is measured in canvas units."""
    w = dict(widget)
    x, y, wide, high = w["rect"]
    w["rect"] = [round(v, 2) for v in (x*k+dx, y*k+dy, wide*k, high*k)]
    if "clip" in w:
        x, y, wide, high = w["clip"]
        w["clip"] = [round(v, 2) for v in (x*k+dx, y*k+dy, wide*k, high*k)]
    for key in ("text_scale", "wrap_width"):
        if key in w:
            w[key] = round(w[key]*k, 3)
    for key, bound in (("x_scale", "x_bind"), ("y_scale", "y_bind")):
        if bound in w:
            w[key] = round(w.get(key, 1)*k, 4)
    return w


class Part:
    """draw(x, y, w, h) fills the space it gets. A fixed part is drawn in place and enlarged as a whole.
    The hero of a page is its map: it takes the spare room, and the arrangement that shows it largest wins."""
    def __init__(self, home, draw, *sizes, fixed=False, grow=None, limit=1.35, hero=False):
        self.home, self.draw, self.fixed, self.limit, self.hero, self.shown = home, draw, fixed, limit, hero, 0
        self.sizes = pareto([Size(*s) for s in sizes] or [Size(home[2], home[3])])
        self.grow = (0 if fixed and not hero else 1) if grow is None else grow

    def heroes(self):
        return [self] if self.hero else []

    def base(self, out):
        self.draw(*self.home)

    def place(self, out, size, x, y, w, h):
        self.shown = min(w/self.home[2], h/self.home[3], self.limit) if self.fixed else min(w, h)+.1*max(w, h)
        if not self.fixed:
            self.draw(x, y, w, h)
            return
        hx, hy, hw, hh = self.home
        k = min(w/hw, h/hh, self.limit)
        start = len(out)
        self.draw(*self.home)
        made = out[start:]
        del out[start:]
        out += [scaled(m, k, x+(w-hw*k)/2-hx*k, y+(h-hh*k)/2-hy*k) for m in made]


class Grid(Part):
    """count equal cells. cell is the smallest size of one, draw(i, x, y, w, h) fills it. narrow is a second one."""
    def __init__(self, home, count, columns, cell, draw, gap=GAP, options=None, down=False, tallest=None, grow=1, narrow=None, centre=True):
        self.count, self.columns, self.cell, self.each = count, columns, cell, draw
        self.gap = gap if isinstance(gap, tuple) else (gap, gap)   # between columns, between rows
        self.down, self.tallest, self.centre = down, tallest, centre
        sizes = []
        for cw, ch in filter(None, (cell, narrow)):
            for n in options or range(1, count+1):
                rows = -(-count // n)
                sizes.append(Size(n*(cw+self.gap[0])-self.gap[0], rows*(ch+self.gap[1])-self.gap[1], n))
        super().__init__(home, None)
        self.sizes = pareto(sizes)
        self.grow = grow

    def base(self, out):
        self.fill(self.columns, *self.home)

    def place(self, out, size, x, y, w, h):
        # Take the fullest table among those that fit this space.
        def spare(s):
            rows = -(-self.count // s.plan)
            return (rows*s.plan-self.count, abs((w/s.plan)/(h/rows)-self.cell[0]/self.cell[1]))
        fits = [s for s in self.sizes if s.w <= w+.5 and s.h <= h+.5]
        self.fill(min(fits or [size], key=spare).plan, x, y, w, h)

    def fill(self, columns, x, y, w, h):
        rows = -(-self.count // columns)
        gx, gy = self.gap
        cw, ch = (w+gx)/columns, (h+gy)/rows
        if self.tallest and ch > self.tallest+gy:
            y += (h+gy-rows*(self.tallest+gy))/2 if self.centre else 0
            ch = self.tallest+gy
        for i in range(self.count):
            c, r = (i//rows, i % rows) if self.down else (i % columns, i//columns)
            self.each(i, x+c*cw, y+r*ch, cw-gx, ch-gy)


class Flow:
    """Parts in reading order, split into whatever rows and columns fit best."""
    def __init__(self, *nodes, gap=GAP, ways="rc"):
        self.nodes, self.gap, self.ways = nodes, gap, ways
        self.grow = max(n.grow for n in nodes)
        n = len(nodes)
        best = {(i, i+1): [Size(s.w, s.h, (nodes[i], s)) for s in nodes[i].sizes] for i in range(n)}
        for span in range(2, n+1):
            for i in range(n-span+1):
                found = []
                for cut in range(i+1, i+span):
                    for a in best[i, cut]:
                        for b in best[cut, i+span]:
                            if "r" in ways:
                                found.append(Size(a.w+gap+b.w, max(a.h, b.h), ("r", a, b)))
                            if "c" in ways:
                                found.append(Size(max(a.w, b.w), a.h+gap+b.h, ("c", a, b)))
                best[i, i+span] = pareto(found)
        self.sizes = best[0, n]

    def heroes(self):
        return [h for n in self.nodes for h in n.heroes()]

    def base(self, out):
        for node in self.nodes:
            node.base(out)

    def place(self, out, size, x, y, w, h):
        self.put(out, size, x, y, w, h)

    def weight(self, size):
        kind = size.plan
        return kind[0].grow if len(kind) == 2 else max(self.weight(kind[1]), self.weight(kind[2]))

    def put(self, out, size, x, y, w, h):
        if len(size.plan) == 2:
            node, own = size.plan
            node.place(out, own, x, y, w, h)
            return
        # Lay out a whole run in one direction at once, so spare room is shared evenly.
        way, run = size.plan[0], []

        def gather(s):
            if len(s.plan) == 3 and s.plan[0] == way:
                gather(s.plan[1])
                gather(s.plan[2])
            else:
                run.append(s)
        gather(size)
        lengths = [s.w if way == "r" else s.h for s in run]
        spare = (w if way == "r" else h)-sum(lengths)-self.gap*(len(run)-1)
        weights = [self.weight(s)*n for s, n in zip(run, lengths)]
        if not sum(weights):
            weights = lengths
        for s, n, share in zip(run, lengths, weights):
            n += max(0, spare)*share/sum(weights)
            if way == "r":
                self.put(out, s, x, y, n, h)
                x += n+self.gap
            else:
                self.put(out, s, x, y, w, n)
                y += n+self.gap


class Over:
    """Views that take turns in the same space."""
    def __init__(self, *nodes, inset=0, back=None, home=None, grow=1):
        self.nodes, self.inset, self.back, self.home, self.grow = nodes, inset, back, home, grow
        sizes = [Size(0, 0, ())]
        for node in nodes:
            sizes = pareto([Size(max(a.w, b.w), max(a.h, b.h)) for a in sizes for b in node.sizes])
        self.sizes = [Size(s.w+2*inset, s.h+2*inset) for s in sizes]

    def heroes(self):
        return []   # each view arranges itself

    def base(self, out):
        if self.back:
            self.back(*self.home)
        for node in self.nodes:
            node.base(out)

    def place(self, out, size, x, y, w, h):
        if self.back:
            self.back(x, y, w, h)
        i = self.inset
        for node in self.nodes:
            arrange(node, out, x+i, y+i, w-2*i, h-2*i)


def arrange(node, out, x, y, w, h):
    """Draw a node in a rectangle with the arrangement that leaves its text the most room."""
    fits = [s for s in node.sizes if s.w <= w+.5 and s.h <= h+.5]
    if not fits:
        raise ValueError(f"Nothing fits {w:.0f}x{h:.0f}, needs one of {[(round(s.w), round(s.h)) for s in node.sizes]}")
    heroes = node.heroes()

    def worth(s):
        room = min(w/s.w, h/s.h)
        if not heroes:
            return room
        start = len(out)
        node.place(out, s, x, y, w, h)
        del out[start:]
        return round(heroes[0].shown, 3), room
    node.place(out, max(fits, key=worth), x, y, w, h)


@dataclass
class Page:
    """back(w, h) draws the backdrop. top and bottom are strips that keep their place on every page."""
    id: str
    body: object
    back: object = None
    top: tuple = ()
    bottom: tuple = ()
    last: object = None    # drawn over everything, given the canvas size


class Book:
    """Pages for the default canvas and for every other shape. out is the list the parts draw into."""
    def __init__(self, out, pages, shapes=SHAPES, strip_gap=GAP, margin=MARGIN, back=None):
        self.back = back    # for pages without a backdrop of their own
        self.out, self.pages, self.shapes, self.gap, self.margin = out, pages, shapes, strip_gap, margin

    def take(self, page, draw):
        self.out.clear()
        draw(page)
        return dict(id=page.id, widgets=list(self.out))

    def behind(self, page, w, h):
        back = page.back or self.back
        if back:
            back(w, h)

    def base(self):
        def draw(page):
            self.behind(page, *BASE)
            for part in (page.body, *page.top, *page.bottom):   # a body may cover its edges
                part.base(self.out)
            if page.last:
                page.last(*BASE)
        return [self.take(page, draw) for page in self.pages]

    def strip(self, side, w):
        """Rows for a strip: every part beside the others when all pages have the room, else one below the other."""
        strips = [getattr(page, side) for page in self.pages]
        slots = max(map(len, strips))
        if not slots:
            return 0, []
        least = [[min(p.sizes, key=lambda s: s.w) for p in parts] for parts in strips]
        if all(sum(s.w for s in row)+GAP*(len(row)-1) <= w for row in least if row):
            high = max(s.h for row in least for s in row)
            return high, [(None, 0, high)]
        rows, y = [], 0
        for n in range(slots):
            high = max(min((s.h for s in parts[n].sizes if s.w <= w), default=float("inf")) for parts in strips if n < len(parts))
            rows.append((n, y, high))
            y += high+GAP
        return y-GAP, rows

    def fit(self, a, b):
        """The smallest canvas of this shape that holds every page."""
        h = max(420, int((AREA*b/a)**.5))
        while h < 6000:
            w = round(h*a/b)
            inner = w-2*self.margin
            top, tops = self.strip("top", inner)
            bottom, bottoms = self.strip("bottom", inner)
            room = h-self.margin-max(self.margin, h*FLOOR)-top-bottom-(self.gap if top else 0)-(self.gap if bottom else 0)
            if all(any(s.w <= inner+.5 and s.h <= room+.5 for s in p.body.sizes) for p in self.pages):
                return w, h, tops, bottoms, top, room
            h += 8
        raise ValueError(f"No canvas holds the pages at {a}:{b}")

    def shape(self, a, b):
        w, h, tops, bottoms, top, room = self.fit(a, b)
        x, inner = self.margin, w-2*self.margin
        start = self.margin+top+(self.gap if top else 0)

        def strip(parts, rows, y):
            for n, dy, high in rows:
                row = parts if n is None else parts[n:n+1]
                if row:
                    arrange(Flow(*row, ways="r"), self.out, x, y+dy, inner, high)

        def draw(page):
            self.behind(page, w, h)
            arrange(page.body, self.out, x, start, inner, room)
            strip(page.top, tops, self.margin)
            strip(page.bottom, bottoms, start+room+self.gap)
            if page.last:
                page.last(w, h)
        return dict(canvas_w=w, canvas_h=h, pages=[self.take(page, draw) for page in self.pages])

    def all(self):
        made = [self.shape(*shape) for shape in self.shapes]
        for layout in made:
            for page in layout["pages"]:
                for widget in page["widgets"]:
                    widget["rect"] = [round(v, 2) for v in widget["rect"]]
        return made

"""tools/ext_icons/fork.py -- the white pictograms for this fork's own registry rows.
Programmer art, our own.

Same conventions as phone.py: draw(px) paints the 12 x 12 interior (x, y in [2, 13]) of a 16 x 16 tile.
'#' = white, 'k' = the dark accent, '.' = leave the tier colour showing.
"""

WHITE = (255, 255, 255, 255)
DARK = (42, 42, 42, 255)


def _paint(px, rows):
    assert len(rows) == 12 and all(len(r) == 12 for r in rows), rows
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch == "#":
                px[2 + i, 2 + j] = WHITE
            elif ch == "k":
                px[2 + i, 2 + j] = DARK


def draw_neighbour(px):
    """Two houses side by side on one ground line: two towns, neighbours."""
    _paint(px, [
        "............",
        "............",
        "..#......#..",
        ".###....###.",
        "#####..#####",
        "#####..#####",
        "##k##..##k##",
        "##k##..##k##",
        "##k##..##k##",
        "............",
        "############",
        "............",
    ])


def draw_crash_reports(px):
    """A warning triangle with its exclamation mark: a crash to report."""
    _paint(px, [
        ".....##.....",
        "....####....",
        "....#kk#....",
        "...##kk##...",
        "...##kk##...",
        "..###kk###..",
        "..###kk###..",
        ".##########.",
        ".####kk####.",
        "#####kk#####",
        "############",
        "............",
    ])


def draw_auto_update(px):
    """A circle that turns back on itself, its arrowhead at the top: the build renews itself."""
    _paint(px, [
        "....####.#..",
        "..##....###.",
        ".#.....####.",
        ".#..........",
        "#..........#",
        "#..........#",
        "#..........#",
        "#..........#",
        ".#........#.",
        ".#........#.",
        "..##....##..",
        "....####....",
    ])


ICONS = {
    "neighbour": ("C", draw_neighbour),
    "crash_reports": ("A", draw_crash_reports),
    "auto_update": ("A", draw_auto_update),
}

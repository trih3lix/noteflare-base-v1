"""Hole-by-hole perfboard layout for the base station (top view + underside view).

    pip install matplotlib
    python docs/draw_base_layout.py

Writes docs/base_station_layout.png. The board is a WHOLE 3 x 7 cm perfboard, uncut, measured
2026-11-18: 70.1 x 30.2 mm, 23 columns x 10 rows. Board coordinates in mm: x from the DIN end edge
(the end with the printed row letters A-J), y up from the bottom edge. Column 1 is 7.4 mm in from
that edge (6.8 at the far end, from a photo), rows assumed centred (row J 3.67 mm in).
The SDS-50J pins land on column 2 (pins 1-3) and column 3 (pins 4/5) (measured on the delivered part:
11.07 / 14.2 mm behind the front plate); its front plate hangs 1.4 mm past the board edge. The ESP32-S3-Zero (measured 23.75 x 17.94) is turned so its USB-C points to the
top (row A) edge. Rows are lettered A (top) to J (bottom), columns numbered 1-23 from the DIN end.
Matches the grid numbers in build_base_box.py and build_solder_jigs.py.
"""

import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch, Wedge

HERE = os.path.dirname(os.path.abspath(__file__))
BL, BW = 70.1, 30.2                     # board length, width (mm)
P = 2.54
NC, NR = 23, 10
ROWS = "ABCDEFGHIJ"                     # A = top row (j=10) ... J = bottom row (j=1)
ZX = (46.69, 64.63)                     # ESP32-S3-Zero PCB (17.94 wide), headers in columns 17 + 23
ZY = (5.08, 28.83)                      # 23.75 long, USB-C end ~1.4 mm in from the top edge
DIN_FLANGE = (-3.23, -1.43)             # front plate (1.8 thick), 1.4 mm past the board edge
DIN_BODY = (-1.43, 13.3, 6.37, 26.37)   # body + contact carrier, measured 11-14 mm deep


def cx(k):
    return 7.4 + (k - 1) * P


def ry(j):
    return 3.67 + (j - 1) * P


def hole(name):
    """'D10' -> (x, y)."""
    j = NR - ROWS.index(name[0])
    return cx(int(name[1:])), ry(j)


# ---- Parts ---------------------------------------------------------------------------
DIN = {"1": "H2", "2": "E2", "3": "B2", "4": "G3", "5": "C3"}
U1 = {"1": "D5", "2": "E5", "3": "F5", "4": "F8", "5": "E8", "6": "D8"}
R1 = ("H4", "D4")            # flat, 4 holes apart
D1 = ("C5", "C4")            # upright: stripe end in C5
C1 = ("D9", "E9")          # upright, 2.54 mm leads
R2 = ("H10", "D10")          # flat
# ESP32-S3-Zero turned 90 degrees, USB-C toward row A. Column 17 (the side facing U1), rows A..I:
Z_L = ["5V", "GND", "3V3", "1", "2", "3", "4", "5", "6"]
Z_R = ["TX", "RX", "13", "12", "11", "10", "9", "8", "7"]          # column 23, rows A..I
SM = {}
for i, n in enumerate(Z_L):
    SM[n] = f"{ROWS[i]}17"
for i, n in enumerate(Z_R):
    SM[n] = f"{ROWS[i]}23"

RED, BLUE, ORANGE, BLACK, GREEN = "#d62728", "#1f5fbf", "#e07b00", "#222222", "#1a9a3a"
# letter, path of holes, colour, insulated wire?, legend text, label (t along path, dx, dy) in top-view mm
LINKS = [
    ("a", ["H4", "G3"], RED, False, "R1 lower lead  ->  DIN pin 4", (0.5, 1.5, 0.3)),
    ("b", ["D4", "D5"], RED, False, "R1 upper lead  ->  U1 pin 1", (0.5, 0, -1.25)),
    ("c", ["C5", "D5"], RED, False, "D1 stripe lead  ->  U1 pin 1", (0.5, 1.3, 0)),
    ("d", ["C4", "C3"], BLUE, False, "D1 other lead  ->  DIN pin 5", (0.5, 0, -1.25)),
    ("e", ["C3", "E3", "E5"], BLUE, True, "DIN pin 5  ->  U1 pin 2  (wire)", (0.3, -1.3, 0)),
    ("f", ["D9", "D8"], ORANGE, False, "C1  ->  U1 pin 6", (0.5, 0, 1.3)),
    ("g", ["E9", "E8"], BLACK, False, "C1 other lead  ->  U1 pin 5", (0.5, 0, -1.25)),
    ("h", ["D10", "D9"], ORANGE, False, "R2 upper lead  ->  C1 (the U1 pin 6 side)", (0.5, 0, 1.3)),
    ("i", ["H10", "F8"], GREEN, True, "R2 lower lead  ->  U1 pin 4  (wire)", (0.5, 1.0, -0.7)),
    ("j", [SM["3V3"], "D10"], ORANGE, True, "S3-Zero 3V3 (C17)  ->  R2 upper lead  (wire)", (0.5, 0, 0)),
    ("k", [SM["GND"], "E9"], BLACK, True, "S3-Zero GND (B17)  ->  C1 (the U1 pin 5 side)  (wire)", (0.35, 0, 0)),
    ("l", [SM["5"], "H10"], GREEN, True, "S3-Zero pin 5 (H17)  ->  R2 lower lead  (wire)", (0.5, 0, 0)),
]
CORNERS = ((16.0, 3.1), (BL - 2.8, 3.1), (16.0, BW - 3.1), (BL - 2.8, BW - 3.1))   # DIN-end pair sits behind the socket


def board(ax, mirror, title):
    X = (lambda x: BL - x) if mirror else (lambda x: x)
    ax.add_patch(Rectangle((0, 0), BL, BW, color="#e9d9b0", zorder=0))
    for k in range(1, NC + 1):
        for j in range(1, NR + 1):
            ax.add_patch(Circle((X(cx(k)), ry(j)), 0.42, color="#a08c5c", zorder=1))
    for k in range(1, NC + 1):
        ax.text(X(cx(k)), BW + 0.7, str(k), ha="center", va="bottom", fontsize=6.5, color="#777")
    for j in range(1, NR + 1):
        for xe, ha in ((-1.4, "right"), (BL + 0.6, "left")):
            ax.text(xe, ry(j), ROWS[NR - j], ha=ha, va="center", fontsize=7, color="#777")
    for x, y in CORNERS:
        ax.add_patch(Circle((X(x), y), 2.0, fill=False, lw=1.0, ls="--", color="#777", zorder=2))
    ax.set_title(title, fontsize=11.5, weight="bold", loc="left")
    ax.set_xlim(-6, BL + 5); ax.set_ylim(-14.5, BW + 9.5); ax.set_aspect("equal"); ax.axis("off")
    return X


def caption(ax, text, at, xy, ha="left", va="center", color="#111"):
    ax.annotate(text, xy=xy, xytext=at, ha=ha, va=va, fontsize=7, color=color, zorder=12,
                arrowprops=dict(arrowstyle="-", lw=0.7, color="#555", shrinkA=1, shrinkB=1))


def rect(ax, X, x0, x1, y0, y1, **kw):
    ax.add_patch(Rectangle((min(X(x0), X(x1)), y0), abs(x1 - x0), y1 - y0, **kw))


def draw_parts(ax, X, faint):
    """Part bodies; faint = ghosted outlines for the underside view."""
    al = 0.13 if faint else 1.0
    bx0, bx1, by0, by1 = DIN_BODY
    rect(ax, X, DIN_FLANGE[0], bx1, by0, by1, color="#555", alpha=0.08 if faint else 0.18, zorder=2)
    if not faint:
        rect(ax, X, DIN_FLANGE[0], DIN_FLANGE[1], by0 - 1.0, by1 + 1.0, color="#555", alpha=0.45, zorder=2)
    # U1 socket + chip
    rect(ax, X, cx(5) - 1.4, cx(8) + 1.4, ry(5) - 1.7, ry(7) + 1.7, color="#2b2b2b",
         alpha=0.10 if faint else 1, zorder=3)
    # resistors
    for (a, b), bands in ((R1, ["#d62728", "#d62728", "#8b4513"]), (R2, ["#8b4513", "#111111", "#d62728"])):
        (xa, ya), (xb, yb) = hole(a), hole(b)
        ym = (ya + yb) / 2
        if not faint:
            ax.plot([xa, xb], [ya, yb], color="#888", lw=1.6, zorder=4)
        ax.add_patch(FancyBboxPatch((X(xa) - 1.2, ym - 3.1), 2.4, 6.2, boxstyle="round,pad=0,rounding_size=0.8",
                                    color="#d8b47a", ec="#8a6a3a", alpha=al, zorder=5))
        if not faint:
            for i, c in enumerate(bands):
                ax.add_patch(Rectangle((xa - 1.2, ym + 1.9 - i * 1.05), 2.4, 0.5, color=c, zorder=6))
    # C1 upright
    (xa, ya), (xb, yb) = hole(C1[0]), hole(C1[1])
    ax.add_patch(FancyBboxPatch((X(xa) - 1.5, yb - 1.2), 3.0, (ya - yb) + 2.4,
                                boxstyle="round,pad=0,rounding_size=1.0", color="#e8a33a", ec="#8a5a10",
                                alpha=al, zorder=6))
    # ESP32-S3-Zero
    rect(ax, X, ZX[0], ZX[1], ZY[0], ZY[1], color="#1d3f7a", alpha=0.10 if faint else 0.85, zorder=3)


def top_view(ax):
    X = board(ax, False, "1.  TOP VIEW: where each part goes (parts on this side; DIN opening left, USB-C up)")
    draw_parts(ax, X, False)
    ax.text(5.5, 16.37, "J1\nDIN socket", ha="center", va="center", fontsize=8, zorder=3)
    for n, h in DIN.items():
        col = {"4": RED, "5": BLUE}.get(n, "#888")
        x, y = hole(h)
        ax.add_patch(Circle((x, y), 0.8, color=col, zorder=6))
        ax.text(x, y + (-1.4 if n == "4" else 1.4), n, ha="center", va="center", fontsize=7, weight="bold",
                color=col, zorder=7)
    # chip details
    x0, x1, y1 = cx(5) - 1.4, cx(8) + 1.4, ry(7) + 1.7
    ax.add_patch(Wedge(((x0 + x1) / 2, y1), 1.1, 180, 360, color="#e9d9b0", zorder=4))
    ax.add_patch(Circle((cx(5) + 1.25, ry(7) + 1.05), 0.4, color="white", zorder=5))
    for n, h in U1.items():
        x, y = hole(h)
        ax.add_patch(Circle((x, y), 0.65, color="#cfcfcf", zorder=5))
        ax.text(x + (1.35 if h.endswith("5") else -1.35), y, n, ha="center",
                va="center", fontsize=6.5, weight="bold", color="white", zorder=6)
    # D1 standing up: body over C5 (stripe end down), lead looped over into C4
    (xa, ya), (xb, yb) = hole(D1[0]), hole(D1[1])
    ax.plot([xa, xa - 0.6, xb], [ya + 1.0, ya + 2.0, yb + 0.6], color="#888", lw=1.4, zorder=6)
    ax.add_patch(Circle((xb, yb), 0.5, color="#888", zorder=6))
    ax.add_patch(Circle((xa, ya), 1.0, color="#e05050", zorder=6))
    ax.add_patch(Circle((xa, ya), 0.45, color="#111", zorder=7))
    # Zero pins + USB-C
    zc = (ZX[0] + ZX[1]) / 2
    ax.add_patch(Rectangle((zc - 3.65, ZY[1] - 6.2), 7.3, 7.3, color="#bbbbbb", ec="#555", zorder=4))
    ax.text(zc, ZY[1] - 2.6, "USB-C", ha="center", va="center", fontsize=6, zorder=5)
    ax.text(zc, 13.0, "U2\nESP32-S3-Zero\non its pin\nheaders", ha="center", va="center", fontsize=7.2,
            color="white", zorder=5)
    for n, h in SM.items():
        key = {"3V3": ORANGE, "GND": BLACK, "5": GREEN}.get(n)
        x, y = hole(h)
        ax.add_patch(Circle((x, y), 0.65, color=key or "#d9c060", zorder=5))
        left = h.endswith("17")
        ax.text(x + (1.9 if left else -1.9), y, n, ha="center", va="center",
                fontsize=5.6 if len(n) > 2 else 6.5, weight="bold", color=key or "white", zorder=6,
                bbox=dict(boxstyle="round,pad=0.12", fc="white", ec="none") if key else None)
    # captions with leader lines
    caption(ax, "D1  1N4148 standing on end:\nblack-stripe end down into C5,\nother lead looped over into C4",
            (14.0, BW + 5.3), (cx(5) - 0.3, ry(8) + 1.0))
    caption(ax, "C1  100 nF (marked \"104\")\nstanding up in D9 / E9", (31.0, BW + 5.3), (cx(9), ry(7) + 1.2))
    caption(ax, "R1  220 Ω\n(red red brown)\nlying flat, H4 to D4", (9.0, -4.6), (cx(4) - 0.9, ry(4)), ha="right")
    caption(ax, "U1  H11L1 in its socket.\nNotch UP; the dot (pin 1) is top left.", (22.0, -4.6),
            (cx(6.5), ry(5) - 1.7), ha="center")
    caption(ax, "R2  1 kΩ\n(brown black red)\nlying flat, H10 to D10", (33.0, -4.6), (cx(10) + 0.9, ry(4)))
    caption(ax, "DIN socket: no drilling (flat base).\nSnip its shield pins + bracket legs;\nkeep only the 5 signal pins",
            (-4.5, BW + 5.3), (2.0, 25.5))
    ax.text(BL / 2, -10.3, "Use the WHOLE 3 x 7 cm board: no cutting, no screws. Keep the 4 dashed corners clear "
            "(box posts underneath, lid pegs on top). Rows A-J / columns 1-23 match the letters and numbers printed on the board.",
            ha="center", fontsize=6.6, color="#444")
    ax.text(BL / 2, -12.3, "The S3-Zero is turned so its USB-C points UP (to the row-A edge). Check the letters printed "
            "on YOUR board for 3V3, GND and 5 before soldering j, k, l.", ha="center", fontsize=6.8,
            color="#a02020", weight="bold")


def under_view(ax):
    X = board(ax, True, "2.  UNDERSIDE VIEW: board flipped over left-to-right, so everything is mirrored. "
                        "Solder these joins")
    draw_parts(ax, X, True)
    ax.text(X(5.5), 16.37, "DIN\nabove", ha="center", va="center", fontsize=7.5, color="#888")
    ax.text(X((ZX[0] + ZX[1]) / 2), 15.0, "S3-Zero\nabove", ha="center", va="center", fontsize=7.5, color="#888")
    ax.text(X(cx(6.5)), ry(6), "U1", ha="center", va="center", fontsize=7.5, color="#888")
    pads = {}
    for n, h in DIN.items():
        pads[h] = ("DIN " + n, {"4": RED, "5": BLUE}.get(n, "#999"))
    for n, h in U1.items():
        pads[h] = (n, "#444")
    for h in R1:
        pads[h] = ("R1", "#8a6a3a")
    for h in R2:
        pads[h] = ("R2", "#8a6a3a")
    pads[D1[0]] = ("D1 stripe", "#c03030")
    pads[D1[1]] = ("D1", "#c03030")
    for h in C1:
        pads[h] = ("", "#8a5a10")
    ax.text(X(cx(9)), ry(9), "C1", ha="center", va="center", fontsize=6.5, color="#8a5a10", weight="bold")
    for n, h in SM.items():
        pads[h] = (n if n in ("3V3", "GND", "5") else "", {"3V3": ORANGE, "GND": BLACK, "5": GREEN}.get(n, "#b9a440"))
    for h, (lab, col) in pads.items():
        x, y = hole(h)
        ax.add_patch(Circle((X(x), y), 0.75, color="#c8c8c8", ec=col, lw=1.6, zorder=5))
    for letter, path, col, ins, _, (t, dx, dy) in LINKS:
        pts = [hole(h) for h in path]
        xs, ys = [X(p[0]) for p in pts], [p[1] for p in pts]
        ax.plot(xs, ys, color=col, lw=3.0 if ins else 2.4, alpha=0.9, zorder=7, solid_capstyle="round",
                solid_joinstyle="round", ls="-" if not ins else (0, (3.5, 1.2)))
        seg = min(int(t * (len(pts) - 1)), len(pts) - 2)
        tt = t * (len(pts) - 1) - seg
        mx = xs[seg] + (xs[seg + 1] - xs[seg]) * tt - dx      # dx is given in top-view sense
        my = ys[seg] + (ys[seg + 1] - ys[seg]) * tt + dy
        ax.text(mx, my, letter, ha="center", va="center", fontsize=6.8, weight="bold", color="white", zorder=9,
                bbox=dict(boxstyle="circle,pad=0.15", fc=col, ec="white", lw=0.6))
    offs = {"DIN 4": (0, -1.5), "DIN 5": (-1.8, 1.45), "D1 stripe": (2.4, 1.45), "D1": (-0.3, 1.45),
            "R1": (-2.0, 0), "R2": (2.0, 0), "3V3": (-2.2, 0), "GND": (-2.2, 0), "5": (-1.6, 0)}
    for h, (lab, col) in pads.items():
        if not lab:
            continue
        x, y = hole(h)
        if lab in "123456" and len(lab) == 1 and h in U1.values():
            ox = -1.35 if h.endswith("5") else 1.35   # inside the socket outline (mirrored)
            ax.text(X(x) + ox, y, lab, ha="center", va="center", fontsize=6.5,
                    weight="bold", color="#333", zorder=10)
            continue
        ox, oy = offs.get(lab, (0, 1.45))
        if lab in ("DIN 1", "DIN 2", "DIN 3"):
            ox, oy = (-2.2, 0)
        if lab in ("R1", "R2") and h in (R1[0], R2[0]):
            oy = 0
        ax.text(X(x) - ox, y + oy, lab, ha="center", va="center", fontsize=6, color=col, weight="bold",
                zorder=10, bbox=dict(boxstyle="round,pad=0.08", fc="#e9d9b0", ec="none", alpha=0.85))
    ax.text(BL / 2, -1.6, "Solid line = neighbouring holes: bend the part's own lead across and solder it, or bridge "
            "with solder.    Dashed line = longer run: a piece of the 30 AWG silicone wire.", ha="center",
            fontsize=6.6, color="#444")
    for i, (letter, path, col, ins, text, _) in enumerate(LINKS):
        r, c = divmod(i, 2)
        ax.text(1.0 + c * 36.0, -3.6 - r * 1.45, f"{letter}   {text}", fontsize=7, color=col, va="center",
                weight="bold" if ins else "normal")


fig, (a1, a2) = plt.subplots(2, 1, figsize=(11, 11.4), dpi=180)
top_view(a1)
under_view(a2)
fig.tight_layout(h_pad=0.4)
path = os.path.join(HERE, "base_station_layout.png")
fig.savefig(path, facecolor="white", bbox_inches="tight")
print("wrote", path)

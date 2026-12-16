"""Draw the base station schematic and the SDS-50J pin map.

    pip install schemdraw matplotlib
    python docs/draw_base_schematic.py

Writes docs/base_station_schematic.png/.svg and docs/sds50j_pins.png.
"""

import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import schemdraw
import schemdraw.elements as elm

HERE = os.path.dirname(os.path.abspath(__file__))


def schematic(fmt):
    schemdraw.use("matplotlib" if fmt == "png" else "svg")
    path = os.path.join(HERE, f"base_station_schematic.{fmt}")
    # schemdraw lists IC pins bottom-to-top on each side, so each list below reads upwards
    with schemdraw.Drawing(file=path, show=False, dpi=170 if fmt == "png" else 72) as d:
        d.config(fontsize=11, unit=2.0, lw=1.3)

        j1 = elm.Ic(pins=[elm.IcPin(name="5", side="right", anchorname="p5"),
                          elm.IcPin(name="2", side="right", anchorname="p2"),
                          elm.IcPin(name="4", side="right", anchorname="p4")],
                    w=2.0, pinspacing=1.5, edgepadH=0.8).theta(0).at((0, 0)).anchor("center")
        d += j1.label("J1  SDS-50J\nMIDI IN", "top")
        u1 = elm.Ic(pins=[elm.IcPin(name="NC", pin="3", side="left", anchorname="nc"),
                          elm.IcPin(name="K", pin="2", side="left", anchorname="k"),
                          elm.IcPin(name="A", pin="1", side="left", anchorname="a"),
                          elm.IcPin(name="VO", pin="4", side="right", anchorname="vo"),
                          elm.IcPin(name="GND", pin="5", side="right", anchorname="gnd"),
                          elm.IcPin(name="VCC", pin="6", side="right", anchorname="vcc")],
                    w=3.0, pinspacing=1.5, edgepadH=0.8).theta(0).at((11, 0)).anchor("center")
        d += u1.label("U1  H11L1M (DIP-6)", "top")
        u2 = elm.Ic(pins=[elm.IcPin(name="GND", side="left", anchorname="gnd"),
                          elm.IcPin(name="GPIO5", side="left", anchorname="rx"),
                          elm.IcPin(name="3V3", side="left", anchorname="v33"),
                          elm.IcPin(name="USB-C", side="right", anchorname="usb")],
                    w=6.0, pinspacing=2.0, edgepadH=0.9).theta(0).at((28, 0)).anchor("center")
        d += u2.label("U2  ESP32-S3-Zero", "top")

        # J1 pin 2: no connect
        x, y = j1.p2
        d += elm.Line().at((x + 0.15, y + 0.2)).to((x + 0.55, y - 0.2))
        d += elm.Line().at((x + 0.15, y - 0.2)).to((x + 0.55, y + 0.2))

        # MIDI current loop: J1-4 -> R1 -> U1-1 (A); J1-5 -> U1-2 (K); D1 across A-K
        xn = u1.a[0] - 1.6
        d += elm.Line().at(j1.p4).to((j1.p4[0] + 0.8, j1.p4[1]))
        d += elm.Resistor().at((j1.p4[0] + 0.8, j1.p4[1])).to((xn - 0.8, j1.p4[1])).label("R1  220 Ω", "top")
        d += elm.Line().at((xn - 0.8, j1.p4[1])).to(u1.a)
        d += elm.Dot().at((xn, u1.a[1]))
        d += elm.Line().at(j1.p5).to((xn, j1.p5[1]))
        d += elm.Line().at((xn, j1.p5[1])).to((xn, u1.k[1]))
        d += elm.Line().at((xn, u1.k[1])).to(u1.k)
        d += elm.Dot().at((xn, u1.k[1]))
        d += elm.Diode().at((xn, u1.k[1])).to((xn, u1.a[1]))
        d += elm.Label().at((xn - 0.8, (u1.k[1] + u1.a[1]) / 2)).label("D1\n1N4148", "left", fontsize=10)
        d += elm.Line().at(u1.nc).to((u1.nc[0] - 0.5, u1.nc[1]))
        x, y = u1.nc[0] - 0.5, u1.nc[1]
        d += elm.Line().at((x - 0.2, y + 0.2)).to((x + 0.2, y - 0.2))
        d += elm.Line().at((x - 0.2, y - 0.2)).to((x + 0.2, y + 0.2))

        # U1 supply: VCC (6) and GND (5) with C1 between them, GND to ground symbol
        x1 = u1.vcc[0] + 1.5
        top = u2.v33[1] + 2.2
        d += elm.Line().at(u1.vcc).to((x1, u1.vcc[1]))
        d += elm.Line().at(u1.gnd).to((x1, u1.gnd[1]))
        d += elm.Dot().at((x1, u1.vcc[1]))
        d += elm.Capacitor().at((x1, u1.vcc[1])).to((x1, u1.gnd[1]))
        d += elm.Label().at((x1 + 0.9, (u1.vcc[1] + u1.gnd[1]) / 2)).label("C1\n100 nF", "right", fontsize=10)
        d += elm.Ground().at((x1, u1.gnd[1]))

        # +3.3 V rail across the top: U2 3V3 -> U1 VCC, with R2 hanging off it
        xv = u2.v33[0] - 1.2
        d += elm.Line().at((x1, u1.vcc[1])).to((x1, top))
        d += elm.Line().at((x1, top)).to((xv, top))
        d += elm.Line().at((xv, top)).to((xv, u2.v33[1]))
        d += elm.Line().at((xv, u2.v33[1])).to(u2.v33)
        d += elm.Label().at(((x1 + xv) / 2, top + 0.45)).label("+3.3 V (from the S3-Zero)", fontsize=10)

        # VO -> R2 pull-up -> GPIO5
        x3, x4 = x1 + 2.6, u2.rx[0] - 2.2
        d += elm.Line().at(u1.vo).to((x3, u1.vo[1]))
        d += elm.Dot().at((x3, top))
        d += elm.Resistor().at((x3, top)).to((x3, u1.vo[1] + 0.01))
        d += elm.Label().at((x3 + 0.9, (top + u1.vo[1]) / 2)).label("R2\n1 kΩ", "right", fontsize=10)
        d += elm.Dot().at((x3, u1.vo[1]))
        d += elm.Line().at((x3, u1.vo[1])).to((x4, u1.vo[1]))
        d += elm.Line().at((x4, u1.vo[1])).to((x4, u2.rx[1]))
        d += elm.Line().at((x4, u2.rx[1])).to(u2.rx)
        d += elm.Label().at(((x3 + x4) / 2, u1.vo[1] - 0.45)).label("MIDI data to GPIO5 (UART1 RX), 31,250 baud", fontsize=9)

        # U2 GND and USB
        d += elm.Line().at(u2.gnd).to((u2.gnd[0] - 0.8, u2.gnd[1]))
        d += elm.Ground().at((u2.gnd[0] - 0.8, u2.gnd[1]))
        d += elm.Line().at(u2.usb).to((u2.usb[0] + 0.8, u2.usb[1]))
        d += elm.Label().at((u2.usb[0] + 1.0, u2.usb[1])).label("computer (DAW)\nor USB charger", "right", fontsize=9)

        notes = [
            "Keyboard MIDI OUT -> standard 5-pin MIDI cable -> J1.  J1-4 sources the loop current, J1-5 sinks it.",
            "D1's stripe (cathode) goes to U1-1.  It protects U1 if 4 and 5 ever end up swapped.  J1 pins 1, 2, 3 and its two",
            "ground tabs stay unconnected: a MIDI IN shield is never grounded.  C1 sits right at U1's pins 5 and 6.",
            "U1-4 is high when idle and pulls low while loop current flows, which is UART polarity, so GPIO5 reads it directly.",
            "GPIO6 is Serial1 TX in the sketch: leave it unconnected.  The RGB status LED (GPIO21) is on the board.",
        ]
        for i, t in enumerate(notes):
            d += elm.Label().at((j1.p5[0] - 3.2, j1.p5[1] - 2.6 - i * 0.7)).label(t, "right", fontsize=9)
    print("wrote", path)


def din_pins():
    """SDS-50J pin positions, component side (from Same Sky's SDS-J datasheet, SDS-50J layout)."""
    fig, ax = plt.subplots(figsize=(5.2, 5.6), dpi=170)
    pins = {"1": (7.5, 0), "2": (0, 0), "3": (-7.5, 0), "4": (5, 2.5), "5": (-5, 2.5)}
    used = {"4": "#c0392b", "5": "#1f5fbf"}
    for n, (x, y) in pins.items():
        ax.add_patch(plt.Circle((x, y), 0.65, color=used.get(n, "#9a9a9a"), zorder=3))
        ax.text(x, y + 1.35, n, ha="center", va="center", fontsize=12, weight="bold", color=used.get(n, "#555"))
    ax.text(0, -10, "flat base, no pegs\n(as delivered)", ha="center", va="center", fontsize=8, color="#555")
    for x in (-2.5, 2.5):
        ax.add_patch(plt.Circle((x, -15), 0.65, color="#9a9a9a"))
    ax.text(0, -16.7, "E E: shield pins: snip off (n/c for MIDI IN)", ha="center", fontsize=8, color="#555")
    ax.add_patch(plt.Rectangle((-10, -19.3), 20, 1.8, color="#222"))
    ax.text(0, -20.4, "socket opening (front) faces this way", ha="center", va="top", fontsize=9)
    ax.annotate("", xy=(0, -22.7), xytext=(0, -21.6), arrowprops=dict(arrowstyle="->", lw=1.5))
    ax.text(0, 6.3, "SDS-50J from above (component side)", ha="center", fontsize=10, weight="bold")
    ax.text(0, 4.9, "red 4 = loop +, via R1 to U1-1     blue 5 = to U1-2", ha="center", fontsize=8)
    ax.text(10.3, 1.25, "2.5", fontsize=7, color="#777")
    ax.text(-1.0, -1.6, "7.5 mm pitch, 5.0 for 4/5", fontsize=7, color="#777", ha="center")
    ax.set_xlim(-12, 12); ax.set_ylim(-24, 7.5); ax.set_aspect("equal"); ax.axis("off")
    path = os.path.join(HERE, "sds50j_pins.png")
    fig.savefig(path, bbox_inches="tight", facecolor="white")
    print("wrote", path)


if __name__ == "__main__":
    schematic("png")
    schematic("svg")
    din_pins()

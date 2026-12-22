#!/usr/bin/env python3
"""Draw which task ran when, from the output of trace_print().

Usage: timeline.py OUTPUT.svg [--panel TITLE START END]... < program_output

START and END are in milliseconds. Without a panel, everything is drawn.
"""

import sys
from html import escape

LEFT, RIGHT = 110, 870
LANE, BAR = 46, 18
COLOURS = ["#c2410c", "#1d4ed8", "#15803d", "#7e22ce", "#a16207", "#0e7490"]


def read_trace(lines):
    """Return (time in ms, task, mark or None) for each line of the trace."""
    entries, inside, ended = [], False, False
    for line in lines:
        line = line.rstrip("\r\n")
        if line == "trace begin":
            inside = True
        elif inside and line.startswith("trace end"):
            ended = True
            if line != "trace end, 0 lost":
                print(f"warning: {line}", file=sys.stderr)
            break
        elif inside:
            time, task, *mark = line.split("\t")
            entries.append((int(time) / 1000, task, mark[0] if mark else None))
    if not ended or not entries:
        sys.exit("no complete trace in the input")
    return entries


def nice_step(length):
    """A round distance between the numbers on the time axis."""
    step = 1
    while length / step > 12:
        step *= 5 if str(step)[0] == "1" else 2
    return step


def draw_panel(entries, names, title, start, end, top):
    def x(time):
        return LEFT + (time - start) / (end - start) * (RIGHT - LEFT)

    def lane(name):
        return top + 42 + names.index(name) * LANE

    out = [f'<text x="20" y="{top + 14}" font-size="16" font-weight="600">{escape(title)}</text>']
    bottom = top + 42 + len(names) * LANE - 14

    step = nice_step(end - start)
    time = -(-start // step) * step
    while time <= end:
        out.append(f'<path d="M{x(time):.1f} {top + 26}V{bottom}" stroke="#d8dee4"/>')
        out.append(f'<text x="{x(time):.1f}" y="{bottom + 15}" text-anchor="middle" '
                   f'font-size="12">{time:g}</text>')
        time += step

    for i, name in enumerate(names):
        out.append(f'<text x="20" y="{lane(name) + 14}">{escape(name)}</text>')
        out.append(f'<path d="M{LEFT} {lane(name) + BAR}H{RIGHT}" stroke="#afb8c1"/>')

    switches = [e for e in entries if e[2] is None]
    for i, (begin, name, _) in enumerate(switches):
        stop = switches[i + 1][0] if i + 1 < len(switches) else entries[-1][0]
        begin, stop = max(begin, start), min(stop, end)
        if begin < stop:
            colour = "#8c959f" if name == "idle" else COLOURS[names.index(name) % len(COLOURS)]
            width = max(x(stop) - x(begin), 1.5)  # or short turns would vanish
            out.append(f'<rect x="{x(begin):.1f}" y="{lane(name)}" width="{width:.1f}" '
                       f'height="{BAR}" fill="{colour}"/>')

    free = dict.fromkeys(names, 0.0)  # where the last label in each lane ends
    for time, name, mark in entries:
        if mark is None or not start <= time <= end:
            continue
        at = x(time)
        begin = max(at + 3, free[name])
        free[name] = begin + 6.3 * len(mark) + 10
        if free[name] > RIGHT + 25:
            begin = at - 3 - 6.3 * len(mark)
        out.append(f'<path d="M{at:.1f} {lane(name) - 12}V{lane(name) + BAR}" stroke="#1f2328"/>')
        out.append(f'<text x="{begin:.1f}" y="{lane(name) - 4}" font-size="12">{escape(mark)}</text>')
    return out, bottom + 34


def main():
    if len(sys.argv) < 2 or (len(sys.argv) - 2) % 4 != 0:
        sys.exit(__doc__)
    entries = read_trace(sys.stdin)

    panels = []
    for i in range(2, len(sys.argv), 4):
        if sys.argv[i] != "--panel":
            sys.exit(__doc__)
        panels.append((sys.argv[i + 1], float(sys.argv[i + 2]), float(sys.argv[i + 3])))
    if not panels:
        panels = [("Which task ran when", entries[0][0], entries[-1][0])]
    if any(start >= end for _, start, end in panels):
        sys.exit("a panel must end after it starts")

    # In the order in which they first ran, but the idle task last.
    names = list(dict.fromkeys(name for _, name, _ in entries))
    names.sort(key=lambda name: name == "idle")

    body, top = [], 16
    for title, start, end in panels:
        lines, top = draw_panel(entries, names, title, start, end, top)
        body += lines
    body.append(f'<text x="{RIGHT}" y="{top - 4}" text-anchor="end" font-size="12">'
                "time in ms, as counted by the emulated board</text>")
    height = top + 10

    with open(sys.argv[1], "w", encoding="utf-8", newline="\n") as file:
        file.write(
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 900 {height}" '
            'font-family="Segoe UI, Helvetica, Arial, sans-serif" font-size="14" fill="#1f2328">\n'
            f'<rect width="900" height="{height}" rx="8" fill="#ffffff"/>\n'
            + "\n".join(body) + "\n</svg>\n"
        )


if __name__ == "__main__":
    main()

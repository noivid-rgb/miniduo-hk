#!/usr/bin/env python3
"""把下面自己畫的單色符號輸出成 icons/sym_*@2x.png。需要 rsvg-convert（brew install librsvg）。
畫布 24×24，四周各留 4；只看透明度，顏色由 App 上色。"""
import math, os, subprocess
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
def st(d, w=2.1): return f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>'
def fl(d, r=0): return f'<path d="{d}" fill="#fff" stroke="#fff" stroke-width="{r}" stroke-linejoin="round"/>'
def arc(cx, cy, r, a, b, w=2.1):   # 角度，0 在右邊，順時針
    p = [(cx + r * math.cos(math.radians(t)), cy + r * math.sin(math.radians(t))) for t in (a, b)]
    return st(f"M{p[0][0]:.2f} {p[0][1]:.2f}A{r} {r} 0 {int(b - a > 180)} 1 {p[1][0]:.2f} {p[1][1]:.2f}", w)
def dot(x, y, r): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="#fff"/>'
def cut(body, hole):   # hole 的地方挖空
    return f'<mask id="m" maskUnits="userSpaceOnUse" x="-6" y="-6" width="36" height="36"><rect x="-6" y="-6" width="36" height="36" fill="#fff"/><g>{hole}</g></mask><g mask="url(#m)">{body}</g>'
def black(s): return s.replace("#fff", "#000")
def slash(body): return cut(body, black(st("M3.2 3.2L20.8 20.8", 5))) + st("M3.2 3.2L20.8 20.8", 2)

bell = fl("M12 3.2C8.4 3.2 6.2 5.9 6.2 9.4C6.2 13.6 4.6 15.2 4 16.6H20C19.4 15.2 17.8 13.6 17.8 9.4C17.8 5.9 15.6 3.2 12 3.2Z", 1.4) + fl("M9.4 19.4H14.6C14.3 20.9 13.3 21.8 12 21.8C10.7 21.8 9.7 20.9 9.4 19.4Z")
cone = fl("M2.4 9.4H5.6L10.6 5.2V18.8L5.6 14.6H2.4Z", 1.8)
def wave(n): return "".join(arc(10.6, 12, 4 + 3.3 * i, -42, 42, 1.9) for i in range(n))
loop = st("M3.5 11.5V10.5C3.5 8 5.2 6.5 7.6 6.5H20M17 3.3L20.2 6.5L17 9.7") + st("M20.5 12.5V13.5C20.5 16 18.8 17.5 16.4 17.5H4M7 14.3L3.8 17.5L7 20.7")
tri = "M{0} 5.4L{1} 12L{0} 18.6Z"
S = {
 "airplane": '<g transform="rotate(90 12 12)">' + fl("M12 1.6C13 1.6 13.7 2.9 13.7 4.6V9.2L22 14.4V16.6L13.7 14.2V18.8L16.4 20.7V22.4L12 21.2L7.600 22.4V20.7L10.3 18.8V14.2L2 16.6V14.4L10.3 9.2V4.6C10.3 2.900 11 1.6 12 1.6Z", .5) + "</g>",
 "antenna_radiowaves_left_and_right": dot(12, 12, 2.3) + arc(12, 12, 5.6, -45, 45) + arc(12, 12, 5.6, 135, 225) + arc(12, 12, 9.8, -45, 45) + arc(12, 12, 9.8, 135, 225),
 "backward_fill": fl(tri.format(11, 2.6), 1.8) + fl(tri.format(21, 12.6), 1.8),
 "forward_fill": fl(tri.format(3, 11.4), 1.8) + fl(tri.format(13, 21.4), 1.8),
 "play_fill": fl("M6.6 4.2L19.6 12L6.6 19.8Z", 2.4),
 "pause_fill": '<rect x="5.6" y="3.4" width="4.6" height="17.2" rx="1.5" fill="#fff"/><rect x="13.8" y="3.4" width="4.6" height="17.2" rx="1.5" fill="#fff"/>',
 "bell_fill": bell, "bell_slash_fill": slash(bell),
 "bluetooth": st("M6.6 7.4L17.200 16.4L12 21.4V2.6L17.200 7.6L6.6 16.6", 2),
 "camera_fill": cut(fl("M3.4 7.600H7.2L8.900 5H15.1L16.8 7.600H20.6V18.8H3.4Z", 2.4), black(f'<circle cx="12" cy="13" r="4.6" fill="#fff"/>')) + dot(12, 13, 2.9),
 "clock": f'<circle cx="12" cy="12" r="9.4" fill="none" stroke="#fff" stroke-width="2"/>' + st("M12 6.6V12L15.8 14.2", 2),
 "display": '<rect x="1.8" y="3.8" width="20.4" height="13.4" rx="2.4" fill="none" stroke="#fff" stroke-width="2"/>' + st("M8 20.8H16", 2) + st("M12 17.4V19.4", 3),
 "eye_fill": cut(fl("M1.6 12C4 7.8 7.7 5.4 12 5.4C16.3 5.4 20 7.8 22.4 12C20 16.2 16.3 18.6 12 18.6C7.7 18.6 4 16.2 1.6 12Z", 1), black(dot(12, 12, 4.3))) + dot(12, 12, 2.5),
 "heart_fill": fl("M12 20.4C6 16.4 2.8 13 2.8 9.2C2.8 6.4 4.9 4.4 7.4 4.4C9.3 4.4 11 5.4 12 7.2C13 5.4 14.7 4.4 16.6 4.4C19.1 4.4 21.200 6.4 21.200 9.2C21.200 13 18 16.4 12 20.4Z", 1),
 "lamp_desk_fill": st("M5.4 20.8H14.6", 2.4) + st("M10 20.2L6 12.4L12.2 6.8", 2) + fl("M11.6 4.8L16.2 2.8L21 11.4L11.8 13.6Z", 1.8) + dot(6, 12.4, 1.9),
 "moon_fill": fl("M20.6 14.6A9 9 0 1 1 9.4 3.4A7.4 7.4 0 0 0 20.6 14.6Z", 1.4),
 "music_note": dot(8, 18.4, 3.3) + st("M10.2 18V4.4", 2.2) + fl("M10.2 3.4L18 5.6V9.4L10.2 7.200Z", 1.4),
 "power": arc(12, 13, 8.4, -58, 238, 2.2) + st("M12 2.8V11.6", 2.2),
 "qrcode_viewfinder": st("M2.4 7V4.4C2.4 3.2 3.2 2.4 4.4 2.4H7M17 2.4H19.6C20.8 2.4 21.6 3.2 21.6 4.4V7M21.6 17V19.6C21.6 20.8 20.8 21.6 19.6 21.6H17M7 21.6H4.4C3.2 21.6 2.4 20.8 2.4 19.6V17", 1.9)
   + "".join(f'<rect x="{x}" y="{y}" width="3.9" height="3.9" rx=".9" fill="none" stroke="#fff" stroke-width="1.6"/>' for x, y in ((6.6, 6.6), (13.5, 6.6), (6.6, 13.5)))
   + "".join(f'<rect x="{x}" y="{y}" width="2.2" height="2.2" rx=".4" fill="#fff"/>' for x, y in ((12.7, 12.7), (16, 16), (16, 12.7), (12.7, 16))),
 "repeat": loop,
 "repeat_1": cut(loop, black(dot(19.6, 6, 6.2))) + st("M18 4L20.2 2.6V9.6", 2),
 "shuffle": st("M2.6 6.8H5.8C10.600 6.8 11.600 17.2 16.4 17.2H20.4M17.6 14.2L20.8 17.2L17.6 20.2") + st("M2.6 17.2H5.8C7.4 17.2 8.5 16.1 9.4 14.6M13 9.2C13.900 7.8 15 6.8 16.4 6.8H20.4M17.6 3.8L20.8 6.8L17.6 9.8"),
 "speaker_slash_fill": slash(cone + wave(2)),
 "speaker_wave_1_fill": cone + wave(1), "speaker_wave_2_fill": cone + wave(2), "speaker_wave_3_fill": cone + wave(3),
 "sun_max_fill": dot(12, 12, 4.7) + "".join(st(f"M{12 + 8 * math.cos(a):.2f} {12 + 8 * math.sin(a):.2f}L{12 + 10.200 * math.cos(a):.2f} {12 + 10.200 * math.sin(a):.2f}", 2) for a in (i * math.pi / 4 for i in range(8))),
 "wifi": dot(12, 18.4, 2) + arc(12, 18.4, 5.4, 225, 315, 2.4) + arc(12, 18.4, 9.6, 225, 315, 2.4) + arc(12, 18.4, 13.800, 225, 315, 2.4),
}
for n, b in S.items():
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-4 -4 32 32" width="168" height="168">{b}</svg>'
    subprocess.run(["rsvg-convert", "-o", os.path.join(OUT, f"sym_{n}@2x.png")], input=svg.encode(), check=True)
for n in ("panel", "charge", "display"):   # App 圖示，圓角由程式加
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), f"icon_{n}.svg")
    subprocess.run(["rsvg-convert", "-w", "136", "-h", "136", "-o", os.path.join(OUT, f"icon_{n}@2x.png"), src], check=True)
print(len(S), "個符號")

#!/usr/bin/env python3
"""The pictures behind yTUNE5 on the PS5's home screen: make.py [FOLDER, for PNGs to look at]. Writes app/sce_sys/pic0.dds (while it is picked) and pic1.dds
(while it starts): 3840 x 2160, BC7, no mipmaps. The console draws its own things on top: the row of tiles (to 29 % down), the title and the button (the left
third below 60 %), and what belongs to the app (at the right below 77 %). The words stay clear of all of them, and the red is darkest there.
The letters are the icon's, Archivo Black. Needs numpy, Pillow, etcpak and Playwright's Chromium."""
import base64, math, pathlib, struct, sys, tempfile
import etcpak, numpy as np
from PIL import Image
from playwright.sync_api import sync_playwright
root = pathlib.Path(__file__).resolve().parent.parent.parent; W, H = 3840, 2160; mark = (root/'web/icon.svg').read_text().split('<path fill="#fff" d="')[1].split('"')[0]

def red(bright, reach):                                # the icon's own red, which fades into the dark
    y, x = np.mgrid[0:H, 0:W].astype(np.float32); u, v = x/W, y/H; own, deep = np.array([229, 19, 29], np.float32), np.array([20, 3, 6], np.float32)
    light = np.exp(-(((u-bright[0])/reach[0])**2+((v-bright[1])/reach[1])**2)*1.25); light = light*light*(3-2*light); p = deep+(own-deep)*light[..., None]
    y0 = np.clip((v-.80)/.20, 0, 1)[..., None]; p = p*(1-.40*y0*y0*(3-2*y0)); y1 = np.clip((.31-v)/.31, 0, 1)[..., None]; p = p*(1-.62*y1*y1*(3-2*y1)); rng = np.random.default_rng(5); return np.clip(p+(rng.random((H, W, 1), np.float32)-.5), 0, 255).astype(np.uint8)

def wave(x, y, w, h, n):                               # the sound of a song, as bars
    out = []; step = w/n
    for i in range(n):
        t = i/(n-1); a = abs(math.sin(t*9.1+.6)*.55+math.sin(t*23.7+1.9)*.30+math.sin(t*61.3)*.22); k = (.10+.90*min(1, a))*math.sin(math.pi*min(1, t*1.06+.03))**.55; b = max(14, h*k); out.append(f'<rect x="{x+i*step:.1f}" y="{y+(h-b)/2:.1f}" width="{step*.46:.1f}" height="{b:.1f}" rx="{step*.23:.1f}" fill="#fff" fill-opacity="{.92-.78*t:.3f}"/>')
    return ''.join(out)

font = base64.b64encode((pathlib.Path(__file__).parent/'archivo-black.woff2').read_bytes()).decode()
style = f'<meta charset="utf-8"><style>@font-face{{font-family:A;src:url(data:font/woff2;base64,{font})}}*{{margin:0}}body{{width:{W}px;height:{H}px;position:relative;overflow:hidden;font-family:A;color:#fff;background:transparent}}svg.a{{position:absolute;inset:0}}h1,p{{font-weight:400;line-height:1}}</style>'
picked = style+f'''<svg class="a" width="{W}" height="{H}"><g transform="translate(2420 330) scale(3.5)" fill="#fff" fill-opacity=".038"><path d="{mark}"/></g>{wave(1592, 1420, 1880, 180, 64)}</svg>
<div style="position:absolute;left:1580px;top:712px"><h1 style="font-size:336px;margin-left:-6px;letter-spacing:-.035em">yTUNE5</h1><p style="font-size:124px;letter-spacing:-.02em;margin-top:66px">YT Music</p><p style="font-size:74px;letter-spacing:-.005em;margin-top:34px;color:#ffdcdc">without interruptions</p></div>'''
starts = style+f'''<svg class="a" width="{W}" height="{H}"><g transform="translate({W/2-262*1.55} 520) scale(1.55)" fill="#fff"><path d="{mark}"/></g>{wave(W/2-560, 1500, 1120, 130, 44)}</svg>'''
folder = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else None
with sync_playwright() as p, tempfile.TemporaryDirectory() as d:
    b = p.chromium.launch(); page = b.new_page(viewport={'width': W, 'height': H})
    for name, body, back in (('pic0', picked, red((.80, .46), (.62, .80))), ('pic1', starts, red((.5, .46), (.62, .85)))):
        page.set_content(body); page.evaluate('document.fonts.ready'); page.screenshot(path=f'{d}/w.png', omit_background=True); im = Image.alpha_composite(Image.fromarray(back).convert('RGBA'), Image.open(f'{d}/w.png').convert('RGBA')); im.putalpha(255)
        if folder: folder.mkdir(parents=True, exist_ok=True); im.convert('RGB').save(folder/f'{name}.png')
        data = etcpak.compress_bc7(im.tobytes(), W, H, None) if len(sys.argv) < 3 else b''
        head = b'DDS '+struct.pack('<7I44x', 124, 0xa1007, H, W, len(data), 1, 1)+struct.pack('<2I4s5I', 32, 4, b'DX10', 0, 0, 0, 0, 0)+struct.pack('<5I', 0x1000, 0, 0, 0, 0)+struct.pack('<5I', 98, 3, 0, 1, 1)
        if data: assert len(head) == 148 and len(data) == W*H; (root/f'app/sce_sys/{name}.dds').write_bytes(head+data)
    b.close()

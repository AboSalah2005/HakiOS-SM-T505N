"""Rebuild the chart from the paired snapshots, Python 3 standard library."""
import csv
from pathlib import Path

root = Path(__file__).resolve().parents[1]
with (root / 'evidence/paired.csv').open() as f:
    rows = list(csv.DictReader(f))
out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 920 380" role="img" aria-label="Cumulative frames at 12 matched sample indices">',
       '<rect width="920" height="380" rx="16" fill="#0e1c2b"/><g font-family="Arial,sans-serif" fill="#d8e7f5" font-size="16">',
       '<text x="35" y="42" font-size="22" font-weight="bold">Frames shown · cumulative</text>',
       '<text x="35" y="354" fill="#adbed2">Capture index   /   ~15 seconds between samples   /   higher counts do not imply lower input lag</text>']
for n in range(0,201,50):
    y = 290 - n
    out.append(f'<path d="M70 {y}H840" stroke="#2e4356"/><text x="23" y="{y+5}">{n}</text>')
for i in range(len(rows)):
    out.append(f'<text x="{70+70*i}" y="317" text-anchor="middle">{i}</text>')
for k,color,x in [('M','#61eac8',610),('N','#ffbc66',746)]:
    coords = [(70+70*int(r['index']),290-int(r[k+'_shown'])) for r in rows]
    points = ' '.join(f'{a},{b}' for a,b in coords)
    out.append(f'<text x="{x}" y="42" fill="{color}">R31{k} · {290-coords[-1][1]}</text>')
    dash = 'stroke-dasharray="7 5"' if k=='N' else ''
    out.append(f'<polyline fill="none" points="{points}" stroke="{color}" stroke-width="3" {dash}/>')
    for a,b in coords:
        out.append(f'<circle cx="{a}" cy="{b}" r="{5 if k=="M" else 3}" fill="{color}"/>')
out.append('</g></svg>')
(root/'assets/frames.svg').write_text('\n'.join(out), encoding='utf-8')

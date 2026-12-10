#!/usr/bin/env python3
import csv, json, os, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from analyse import series, metrics, TARGET

def main(design):
    name = os.path.basename(design)[:-4]
    rows = list(csv.DictReader(open(design)))
    pnames = [k for k in rows[0] if k not in {"run_id", "point", "seed", "group", "varied"}]
    pts = {}
    for r in rows:
        f = os.path.join(HERE, "results", name, r["run_id"] + ".csv")
        if os.path.exists(f):
            pts.setdefault(r["point"], {"row": r, "curves": []})["curves"].append(series(f))
    years = list(range(800, 1351))
    points = []
    for pid, p in pts.items():
        cs = p["curves"]
        mean = np.mean([[c.get(y, 0) for y in years] for c in cs], axis=0)
        ms = [metrics(c) for c in cs]
        m = {k: float(np.mean([x[k] for x in ms])) for k in ms[0]}
        points.append({"varied": p["row"]["varied"], "params": {k: p["row"][k] for k in pnames},
                       "curve": [round(v, 1) for v in mean], "m": m})
    default = next((p for p in points if p["varied"] == "none"), None)
    best = []
    for k in pnames:
        sub = [p for p in points if p["varied"] == k] or [p for p in points if p["varied"] == "all"]
        if not sub: continue
        b = min(sub, key=lambda p: p["m"]["mae"])
        best.append({"parameter": k, "best_value": b["params"][k], "error": round(b["m"]["mae"], 1),
                     "peak": round(b["m"]["peak"], 1), "year_empty": int(b["m"]["empty"]),
                     "default_value": default["params"][k] if default else "",
                     "default_error": round(default["m"]["mae"], 1) if default else ""})
    with open(os.path.join(HERE, f"best_values_{name}.csv"), "w", newline="") as f:
        w = csv.DictWriter(f, list(best[0])); w.writeheader(); w.writerows(best)
    data = {"years": years, "target": [TARGET.get(y) for y in years], "params": pnames,
            "points": points, "best": best}
    html = PAGE.replace("__DATA__", json.dumps(data))
    out = os.path.join(HERE, f"viewer_{name}.html")
    open(out, "w").write(html)
    print(f"Saved {out} and best_values_{name}.csv")
    for b in best:
        print(f"  {b['parameter']:<26} best {b['best_value']:<8} error {b['error']}  (default {b['default_value']}, error {b['default_error']})")

PAGE = r"""<!DOCTYPE html><html><head><meta charset="utf-8"><title>Sampling viewer</title>
<style>
body{font-family:Arial,sans-serif;margin:24px;color:#14202b;background:#fff}
h1{font-size:26px;margin:0 0 16px}
.row{display:flex;gap:24px;align-items:center;flex-wrap:wrap;font-size:18px}
select{font-size:18px;padding:6px}
input[type=range]{width:420px}
#val{font-weight:bold;font-size:22px;color:#1F3A5F;min-width:80px}
.cards{display:flex;gap:16px;margin:16px 0}
.card{border:2px solid #1F3A5F;border-radius:8px;padding:10px 18px;font-size:18px}
.card b{display:block;font-size:26px;color:#1F3A5F}
table{border-collapse:collapse;font-size:17px;margin-top:20px}
td,th{border:1px solid #9aa7b5;padding:6px 12px;text-align:left}
th{background:#1F3A5F;color:#fff}
tr.on{background:#e4edf8;font-weight:bold}
</style></head><body>
<h1>Sampling viewer: population curve vs historical data</h1>
<div class="row">Parameter <select id="p"></select>
Value <input id="s" type="range" min="0" step="1"><span id="val"></span></div>
<div class="cards">
<div class="card">Error vs data<b id="mae"></b></div>
<div class="card">Peak households<b id="peak"></b></div>
<div class="card">Mean 850-1050<b id="early"></b></div>
<div class="card">Year valley empties<b id="empty"></b></div></div>
<svg id="g" width="1100" height="430"></svg>
<h2>Best value for each parameter (lowest error)</h2>
<table id="t"></table>
<script>
const D=__DATA__;
const sel=document.getElementById('p'),sl=document.getElementById('s'),g=document.getElementById('g');
const groups={};D.points.forEach(p=>{if(p.varied!=='none')(groups[p.varied]=groups[p.varied]||[]).push(p)});
Object.keys(groups).forEach(k=>{groups[k].sort((a,b)=>+a.params[k]- +b.params[k]);sel.add(new Option(k,k))});
const W=1100,H=430,L=60,R=20,T=20,B=45,ymax=Math.max(320,...D.points.map(p=>Math.max(...p.curve)));
const X=y=>L+(y-800)/550*(W-L-R),Y=v=>H-B-v/ymax*(H-T-B);
function path(arr){let d='';arr.forEach((v,i)=>{if(v==null)return;d+=(d?'L':'M')+X(D.years[i]).toFixed(1)+','+Y(v).toFixed(1)});return d}
function axes(){let s='';for(let v=0;v<=ymax;v+=50)s+=`<line x1="${L}" x2="${W-R}" y1="${Y(v)}" y2="${Y(v)}" stroke="#e3e7ec"/><text x="${L-8}" y="${Y(v)+5}" font-size="14" text-anchor="end">${v}</text>`;
for(let y=800;y<=1350;y+=50)s+=`<text x="${X(y)}" y="${H-B+20}" font-size="14" text-anchor="middle">${y}</text>`;
s+=`<text x="${(W)/2}" y="${H-5}" font-size="15" text-anchor="middle">Year</text><text x="16" y="${H/2}" font-size="15" transform="rotate(-90 16 ${H/2})" text-anchor="middle">Households</text>`;return s}
function draw(){const k=sel.value,list=groups[k],p=list[+sl.value];
document.getElementById('val').textContent=p.params[k];
['mae','peak','early'].forEach(m=>document.getElementById(m).textContent=p.m[m].toFixed(1));
document.getElementById('empty').textContent=p.m.empty>1350?'never':p.m.empty;
g.innerHTML=axes()+`<path d="${path(D.target)}" fill="none" stroke="#000" stroke-width="3"/>`+
`<path d="${path(p.curve)}" fill="none" stroke="#2C7A7B" stroke-width="2.5"/>`+
`<text x="${W-R-10}" y="40" font-size="16" text-anchor="end">Black: historical data &nbsp; Teal: model with ${k} = ${p.params[k]}</text>`;
[...document.querySelectorAll('#t tr')].forEach(r=>r.className=r.dataset.k===k?'on':'')}
function setP(){sl.max=groups[sel.value].length-1;sl.value=0;draw()}
sel.onchange=setP;sl.oninput=draw;
let t='<tr><th>Parameter</th><th>Best value</th><th>Error</th><th>Peak</th><th>Year empty</th><th>Default</th><th>Default error</th></tr>';
D.best.forEach(b=>t+=`<tr data-k="${b.parameter}"><td>${b.parameter}</td><td>${b.best_value}</td><td>${b.error}</td><td>${b.peak}</td><td>${b.year_empty>1350?'never':b.year_empty}</td><td>${b.default_value}</td><td>${b.default_error}</td></tr>`);
document.getElementById('t').innerHTML=t;setP();
</script></body></html>"""

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "design_oat.csv"))

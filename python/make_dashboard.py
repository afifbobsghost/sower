# Simulator output to one web page, no server, shows truth, decisions, truck replay
#usage, cpp/build/run_sim --seeds 12 13 14 --render out, then python3 python/make_dashboard.py, writes out/dashboard.html
import argparse
import csv
import json
import re
from pathlib import Path

HTML = r"""<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>S.O.W.E.R. simulator dashboard</title>
<style>
:root{color-scheme:light;--bg:#f6f6f4;--surface:#fff;--ink:#191919;--ink2:#666;--line:#dcdcd8;--ground:#e9efe3;--object:#6b6b66;
 --plant:#008a17;--skip:#666;--wrong:#ec4647;--cur:#257de0}
@media (prefers-color-scheme:dark){:root{color-scheme:dark;--bg:#121212;--surface:#191919;--ink:#efefef;--ink2:#9c9c9c;--line:#333;
 --ground:#22281f;--object:#8d8d86;--plant:#0aac23;--skip:#9c9c9c;--wrong:#eb6263;--cur:#338ced}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,sans-serif}
main{max-width:1100px;margin:0 auto;padding:20px 16px 40px}h1{font-size:20px;margin:0 0 2px}p.sub{margin:0 0 16px;color:var(--ink2)}
.tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin-bottom:16px}
.tile{background:var(--surface);border:1px solid var(--line);border-radius:10px;padding:10px 12px}
.tile b{display:block;font-size:26px;font-variant-numeric:tabular-nums}.tile span{color:var(--ink2);font-size:13px}
.card{background:var(--surface);border:1px solid var(--line);border-radius:10px;padding:12px;margin-bottom:16px}
.bar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-bottom:8px}
select,button{font:inherit;color:var(--ink);background:var(--surface);border:1px solid var(--line);border-radius:6px;padding:4px 10px;cursor:pointer}
input[type=range]{flex:1;min-width:160px}svg{width:100%;height:auto;display:block;border-radius:6px}
.legend{display:flex;flex-wrap:wrap;gap:14px;color:var(--ink2);font-size:13px;margin-top:8px}
.legend i{display:inline-block;width:14px;height:14px;border-radius:50%;vertical-align:-2px;margin-right:5px}
table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}th,td{padding:5px 8px;text-align:right;border-bottom:1px solid var(--line)}
th:first-child,td:first-child{text-align:left}th{color:var(--ink2);font-weight:600;font-size:13px}tr.sel td{background:var(--bg)}
#tip{position:fixed;pointer-events:none;background:var(--ink);color:var(--bg);padding:5px 9px;border-radius:6px;font-size:13px;display:none;z-index:9}
#now{min-height:1.5em;color:var(--ink2)}
</style></head><body><main>
<h1>S.O.W.E.R. simulator dashboard</h1>
<p class="sub" id="sub"></p>
<div class="tiles" id="tiles"></div>
<div class="card">
 <div class="bar"><label>Field <select id="field"></select></label>
  <button id="play">Play</button><input type="range" id="step" min="0" value="0" aria-label="Spot being visited">
  <label><input type="checkbox" id="truth" checked> show the true ground</label></div>
 <div id="now"></div>
 <svg id="map" role="img" aria-label="Field map"></svg>
 <div class="legend">
  <span><i style="background:var(--plant)"></i>planted (model: good)</span>
  <span><i style="background:var(--skip)"></i>skipped (model: bad)</span>
  <span><i style="border:3px solid var(--wrong);width:8px;height:8px"></i>wrong decision</span>
  <span><i style="background:var(--object)"></i>object on the ground (rock, debris, burnt patch)</span>
  <span>square = the 5 cm patch the model looks at</span></div>
</div>
<div class="card"><table id="table"><thead><tr><th>Field</th><th>Spots</th><th>Bad spots</th><th>Planted</th><th>Seeds on bad ground</th><th>Good spots lost</th><th>Map correct</th></tr></thead><tbody></tbody></table></div>
<div id="tip"></div>
<script>
const D=__DATA__, svg=document.getElementById('map'), NS='http://www.w3.org/2000/svg';
const $=id=>document.getElementById(id), tip=$('tip'); let cur=0, timer=null;
const el=(t,a,p)=>{const e=document.createElementNS(NS,t);for(const k in a)e.setAttribute(k,a[k]);(p||svg).appendChild(e);return e};
const pct=(a,b)=>b?(100*a/b).toFixed(1)+'%':'-';
function tiles(){const s=D.fields.reduce((a,f)=>{for(const k in f.score)a[k]=(a[k]||0)+f.score[k];return a},{});
 $('sub').textContent=D.fields.length+' fields, '+s.spots+' spots. Model threshold '+D.threshold+'; '+D.rows+' rows of '+D.cols+' spots; the truck moves perfectly, only the decisions are tested.';
 $('tiles').innerHTML=[[s.planted,'seeds planted'],[s.planted_on_bad,'seeds on bad ground ('+pct(s.planted_on_bad,s.bad)+' of bad spots)'],[s.lost,'good spots lost ('+pct(s.lost,s.good)+' of good spots)'],[pct(s.correct,s.spots),'map correct']]
  .map(t=>'<div class="tile"><b>'+t[0]+'</b><span>'+t[1]+'</span></div>').join('');
 const tb=document.querySelector('#table tbody');tb.innerHTML='';
 D.fields.forEach((f,i)=>{const r=tb.insertRow();r.onclick=()=>pick(i);const c=f.score;
  [f.seed,c.spots,c.bad,c.planted,c.planted_on_bad,c.lost,pct(c.correct,c.spots)].forEach(v=>r.insertCell().textContent=v)})}
function draw(){const f=D.fields[cur], k=+$('step').value, W=D.w, H=D.h;
 svg.setAttribute('viewBox','0 0 '+W+' '+H);svg.innerHTML='';
 el('rect',{x:0,y:0,width:W,height:H,fill:'var(--ground)'});
 if($('truth').checked)f.objects.forEach(o=>el('rect',{x:o[0],y:o[1],width:o[2],height:o[3],fill:'var(--object)',stroke:'var(--object)','stroke-width':.5}));
 f.spots.forEach(s=>{const seen=s.visit<k, now=s.visit===k-1, g=el('g',{});
  el('rect',{x:s.x-D.half,y:s.y-D.half,width:2*D.half,height:2*D.half,fill:'none',stroke:'var(--ink2)','stroke-width':.6,'stroke-dasharray':'2 2',opacity:.7},g);
  if(!seen){el('circle',{cx:s.x,cy:s.y,r:4,fill:'none',stroke:'var(--ink2)','stroke-width':1},g);}
  else{const col=s.state>=1&&s.state!==2?'var(--plant)':'var(--skip)';
   el('circle',{cx:s.x,cy:s.y,r:11,fill:col},g);
   const t=el('text',{x:s.x,y:s.y+5,'text-anchor':'middle','font-size':15,'font-weight':700,fill:'#fff'},g);t.textContent=s.state===2?'✕':'✓';
   if(s.wrong){el('circle',{cx:s.x,cy:s.y,r:16,fill:'none',stroke:'var(--wrong)','stroke-width':3},g);
    const b=el('text',{x:s.x+15,y:s.y-12,'font-size':14,'font-weight':700,fill:'var(--wrong)'},g);b.textContent='!';}}
  if(now)el('rect',{x:s.x-20,y:s.y-20,width:40,height:40,rx:6,fill:'none',stroke:'var(--cur)','stroke-width':3},g);
  g.onmousemove=e=>{tip.style.display='block';tip.style.left=e.clientX+12+'px';tip.style.top=e.clientY+12+'px';
   tip.textContent='Spot '+(s.visit+1)+' (row '+(s.row+1)+', col '+(s.col+1)+'): ground is '+(s.bad?'BAD':'good')+(seen?'; model said '+(s.state===2?'bad, skipped':s.state===3?'good, planted':'good (hopper empty)')+(s.wrong?'  — WRONG':''):'; not visited yet')};
  g.onmouseleave=()=>tip.style.display='none'});
 const v=f.spots.find(s=>s.visit===k-1);
 $('now').textContent=v?'Visit '+k+' of '+f.spots.length+': spot (row '+(v.row+1)+', col '+(v.col+1)+') — ground is '+(v.bad?'bad':'good')+', model '+(v.state===2?'skipped it':'planted')+(v.wrong?' — WRONG':''):'Press Play or drag the slider to follow the truck.';
 document.querySelectorAll('#table tbody tr').forEach((r,i)=>r.classList.toggle('sel',i===cur))}
function pick(i){cur=i;$('field').value=i;$('step').max=D.fields[i].spots.length;$('step').value=D.fields[i].spots.length;draw()}
$('field').innerHTML=D.fields.map((f,i)=>'<option value="'+i+'">seed '+f.seed+'</option>').join('');
$('field').onchange=e=>pick(+e.target.value);$('step').oninput=()=>{stop();draw()};$('truth').onchange=draw;
function stop(){clearInterval(timer);timer=null;$('play').textContent='Play'}
$('play').onclick=()=>{if(timer)return stop();const m=D.fields[cur].spots.length;if(+$('step').value>=m)$('step').value=0;$('play').textContent='Pause';
 timer=setInterval(()=>{$('step').value=+$('step').value+1;draw();if(+$('step').value>=m)stop()},350)};
tiles();pick(0);
</script></main></body></html>"""


def read_settings(path):
    values = {}
    for line in open(path):
        words = line.split("#")[0].split()
        if len(words) >= 2:
            values[words[0]] = words[1]
    return values


def read_grid(path):
    return [[int(v) for v in row] for row in csv.reader(open(path)) if row]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--settings", default="settings.txt")
    parser.add_argument("--folder", default="out", help="the folder given to run_sim --render")
    parser.add_argument("--out", default=None, help="default is <folder>/dashboard.html")
    args = parser.parse_args()

    settings = read_settings(args.settings)
    cols = int(settings["cols"])
    rows = int(settings["rows"])
    cell_m = float(settings["cell_m"])
    lookHalf_m = float(settings["lookHalf_m"])
    firstSpot_x_m = float(settings["firstSpot_x_m"])
    firstSpot_y_m = float(settings["firstSpot_y_m"])
    spacing_m = float(settings["spacing_m"])
    rowSpacing_m = float(settings["rowSpacing_m"])
    mm = 1000.0 #page draws in mm

    seeds = sorted(int(re.search(r"truth_(\d+)", p.name).group(1)) for p in Path(args.folder).glob("truth_*.csv"))
    if not seeds:
        raise SystemExit(f"no truth_<seed>.csv in {args.folder}/, run  cpp/build/run_sim --seeds 12 13 14 --render {args.folder}  first")

    fields = []
    for seed in seeds:
        grid = read_grid(Path(args.folder) / f"truth_{seed}.csv")
        states = read_grid(Path(args.folder) / f"map_{seed}.csv")
        objects = [[c * cell_m * mm, r * cell_m * mm, cell_m * mm, cell_m * mm] for r, line in enumerate(grid) for c, v in enumerate(line) if v]
        score = dict(spots=0, bad=0, good=0, planted=0, planted_on_bad=0, lost=0, correct=0)
        spots = []

        for visit in range(rows * cols): #same order as spot_of_visit in spot_map.cpp
            row, along = divmod(visit, cols)
            col = along if row % 2 == 0 else cols - 1 - along
            x_m = firstSpot_x_m + col * spacing_m
            y_m = firstSpot_y_m + row * rowSpacing_m
            row0 = int((y_m - lookHalf_m) // cell_m)
            row1 = int((y_m + lookHalf_m) // cell_m)
            col0 = int((x_m - lookHalf_m) // cell_m)
            col1 = int((x_m + lookHalf_m) // cell_m)
            bad = any(0 <= r < len(grid) and 0 <= c < len(grid[0]) and grid[r][c] for r in range(row0, row1 + 1) for c in range(col0, col1 + 1))

            state = states[row][col] #0 unseen, 1 good, 2 bad, 3 planted
            calledGood = state in (1, 3)
            wrong = state != 0 and (bad == calledGood)
            score["spots"] += 1
            score["bad" if bad else "good"] += 1
            score["planted"] += state == 3
            score["planted_on_bad"] += state == 3 and bad
            score["lost"] += (not bad) and state == 2
            score["correct"] += (bad and state == 2) or ((not bad) and calledGood)
            spots.append(dict(visit=visit, row=row, col=col, x=x_m * mm, y=y_m * mm, bad=bad, state=state, wrong=wrong))

        fields.append(dict(seed=seed, objects=objects, spots=spots, score={k: int(v) for k, v in score.items()}))

    data = dict(fields=fields, rows=rows, cols=cols, w=float(settings["fieldW_m"]) * mm, h=float(settings["fieldH_m"]) * mm,
                half=lookHalf_m * mm, threshold=settings.get("goodConfidence", "?"))
    out = Path(args.out or Path(args.folder) / "dashboard.html")
    out.write_text(HTML.replace("__DATA__", json.dumps(data)), encoding="utf-8")
    print(f"wrote {out}  ({len(fields)} fields)  open it in a browser")


if __name__ == "__main__":
    main()

"""A priori roster/spacing stratum, using development manifests only and no outcomes."""
import sys,math
from pathlib import Path
H=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(H/'trials'))
import run
from bridge.config import digest
ds=sorted((H/'trials/manifests').glob('train*.json'))
sources={};picked=[];seeds=set()
for d in ds:
    m=run.n.read(d);sources[d.name]=m['sha256']
    for e in m['episodes']:
        c=e['episode_config'];pts=c['ally_start_positions']['item']
        if c['team_gen']['ally_team'].count('stalker')<4 or max(math.dist(a,b) for a in pts for b in pts)<=12:continue
        if e['sc2_seed'] in seeds:continue
        seeds.add(e['sc2_seed']);picked.append(dict(e,index=len(picked)))
body={'version':1,'seed':m['seed'],'env_args':m['env_args'],'episodes':picked}
manifest=dict(body,sha256=digest(body));run.validate_manifest(manifest);run.n.write(run.n.manifest('stratum_stalkers3'),manifest)
run.n.write(Path(__file__).with_name('panel.json'),dict(n=len(picked),source=sources,selection='only pregame allied roster >=4 Stalkers and spawn diameter >12; outcomes never consulted',panel=manifest['sha256']))
print(len(picked))

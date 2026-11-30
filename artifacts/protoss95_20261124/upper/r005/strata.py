import json,hashlib
from pathlib import Path
from collections import defaultdict
import sys
HERE=Path(__file__).resolve().parent;H=HERE.parents[1];sys.path.insert(0,str(H/'trials'));import run
from bridge.config import digest
d=run.n.read(H/'trials/reports/expanded600_failures.json')
bad={r['seed']:r for r in d['rows'] if r['seed'] in d['unresolved_seeds'] and r['opening']['giants']==0 and r['opening']['stalkers']>=3}
mvals={};eligible=defaultdict(list)
for p in sorted((H/'trials/manifests').glob('train*.json')):
    m=run.n.read(p)
    for i,e in enumerate(m['episodes'],1):
        c=e['episode_config'];roster=c['team_gen']['ally_team'];s=e['sc2_seed']
        if roster.count('stalker')<3 or 'colossus' in roster:continue
        if s in mvals:continue
        file=run.n.home(p.stem,'shot_history_safe',i)/'complete.json'
        if not file.exists():continue
        ep=run.n.read(file.parent/str(run.n.read(file)['attempt'])/'result.json')['episode']
        pts=c['ally_start_positions']['item'];split=max(a[0] for a in pts)-min(a[0] for a in pts)>0 or max(a[1] for a in pts)-min(a[1] for a in pts)>0
        mvals[s]=(e,(roster.count('stalker'),split));eligible[(roster.count('stalker'),split,ep['outcome']=='win')].append(s)
choose=set(bad)
for s in sorted(bad):
    _,key=mvals[s]
    for won in (True,True,False):
        avail=[n for n in eligible[(*key,won)] if n not in choose]
        if avail:choose.add(min(avail,key=lambda n:hashlib.sha256(f'{s}-{n}'.encode()).hexdigest()))
eps=[dict(mvals[s][0],index=i) for i,s in enumerate(sorted(choose))]
body=dict(version=1,seed=0,env_args=m['env_args'],episodes=eps)
manifest=dict(body,sha256=digest(body));run.validate_manifest(manifest);run.n.write(run.n.manifest('bait_cases'),manifest)
run.n.write(HERE/'panel.json',dict(eligible=len(mvals),selected=len(eps),four_core_failures=sorted(bad),design='all four-arm failures without Colossi and >=3 Stalkers; two old wins and one additional old nonwin per stratum when available; no population-rate claim'))
print('eligible',len(mvals),'selected',len(eps),'known challenging',len(bad))

"""Admission and cancellation checks for the third shooter's native release in the selected openings."""
import json,sys
from pathlib import Path
from collections import Counter
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent));import review
def main():
    stage=review.GAMES/'stratum_stalkers3';base='stagger_control';cases={};scores={}
    for arm in ('stagger_hold','stagger_burst','stagger_contact'):
        l=[];c=Counter()
        for q in sorted((stage/base).glob('*/complete.json')):
            ep,b=review.load(q.parent);ne,n=review.load(stage/arm/q.parent.name)
            assert ep['scenario_sha256']==ne['scenario_sha256'] and ep['sc2_seed']==ne['sc2_seed']
            diff=review.diff(b,n);old=ep['outcome']=='win';new=ne['outcome']=='win'
            offered=sum('pair' in row['tactic'] for row in n if isinstance(row.get('tactic'),dict))
            c.update(dict(n=1,baseline=int(old),wins=int(new),rescue=int(new and not old),cost=int(old and not new),changed=int(bool(diff)),triggered=int(bool(offered))))
            withheld=[]
            for f,g in zip(n,n[1:]):
                tactic=f.get('tactic');a=tactic.get('withheld') if isinstance(tactic,dict) else None
                if not a:continue
                u=f['allies'].get(a);v=g['allies'].get(a)
                withheld.append({'step':f['step'],'actor':a,'issued':f['actions'][int(a[1:])],'released_on_hold':bool(u and v and v[4]>max(0,u[4]-8)+.4)})
            c['withheld']+=len(withheld);c['fired_despite_hold']+=sum(w['released_on_hold'] for w in withheld)
            l.append(dict(seed=ep['sc2_seed'],base=ep['outcome'],candidate=ne['outcome'],first=diff,opportunity_beats=offered,withheld=withheld))
        scores[arm]=dict(c);cases[arm]=l
    (HERE/'results.json').write_text(json.dumps(dict(summary=scores,games=cases),indent=1));print(scores)
if __name__=='__main__':main()

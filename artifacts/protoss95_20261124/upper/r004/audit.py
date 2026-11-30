from pathlib import Path
import sys,json
from collections import Counter
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent));import review
def main():
    g=review.GAMES/'stratum_stalkers3';data=[]
    for p in sorted((g/'release_p0_k0').glob('*/complete.json')):
        rr={};tr={}
        for key in ['p0_k0','p0_k1','p1_k0','p1_k1']:
            ep,frames=review.load(g/('release_'+key)/p.parent.name);rr[key]=ep;tr[key]=frames
        assert len({(r['sc2_seed'],r['scenario_sha256']) for r in rr.values()})==1
        row={'seed':ep['sc2_seed'],'results':{k:v['outcome'] for k,v in rr.items()},'gates':{}}
        for k in ('k0','k1'):
            b=tr['p0_'+k];n=tr['p1_'+k];changed=review.diff(b,n)
            gated=[x['tactic'] for x in n if 'projected_margin' in x['tactic']]
            row['gates'][k]=dict(considered=len(gated),met=sum(y['projected_margin']>0 for y in gated),first=changed)
        data.append(row)
    assert len(data)==38
    def effect(a,b):
        old=sum(r['results'][a]=='win' for r in data);new=sum(r['results'][b]=='win' for r in data)
        return dict(old=old,new=new,rescue=sum(r['results'][a]!='win' and r['results'][b]=='win' for r in data),cost=sum(r['results'][a]=='win' and r['results'][b]!='win' for r in data))
    pairs={a+'->'+b:effect(a,b) for a,b in [('p0_k0','p1_k0'),('p0_k1','p1_k1'),('p0_k0','p0_k1'),('p1_k0','p1_k1')]}
    summary={k:{'changed_games':sum(bool(r['gates'][k]['first']) for r in data),'considered_games':sum(r['gates'][k]['considered']>0 for r in data),'met_games':sum(r['gates'][k]['met']>0 for r in data)} for k in ('k0','k1')}
    (here/'results.json').write_text(json.dumps(dict(n=len(data),pairs=pairs,gates=summary,episodes=data),indent=1));print(pairs,summary)
if __name__=='__main__':main()

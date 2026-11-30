"""Bind the pursued Stalker and an unpressured shooting partner during one engagement."""
from pathlib import Path
import math
from collections import deque
from importlib.util import spec_from_file_location,module_from_spec
HERE=Path(__file__).resolve().parent;H=HERE.parents[1]
def load(key,path):
    s=spec_from_file_location(key,path);m=module_from_spec(s);s.loader.exec_module(m);return m
clock=load('bait_clock',H/'trials/clock/policy.py');g=load('bait_public',H/'upper/controller.py')
def reach(u,v):return {73:.1,74:6,4:7}[u['unit_type_id']]+u['radius']+v['radius']
def eligible(s,k,e):return g.tools.legal_shot(s,k,e)
def closest(p,us):return min((math.dist(p,u['position']) for u in us),default=15)
class TeamPolicy:
    def __init__(self,variant):
        self.inc=clock.TeamPolicy('shot_history_safe');self.variant=variant
        self.roles=None;self.history=deque(maxlen=3);self.age=0;self.closed=False;self.telemetry={}
    def act(self,payload,base):
        s=payload['state'];old=self.inc.act(payload,base);cmd=list(old);self.telemetry={}
        live={k:u for k,u in s['allies'].items() if u['alive']};foes=s['visible_enemies'];stalk={k:u for k,u in live.items() if u['unit_type_id']==74}
        follows={e:self.inc.option.pursuit.follow[e] for e in foes};self.history.append(follows)
        if self.closed or len(stalk)<3 or not foes:return cmd
        if self.roles is None:
            pairs=[]
            for e,a in follows.items():
                if a not in stalk:continue
                u=stalk[a]
                if math.dist(u['position'],foes[e]['position'])>7 or sum(item.get(e)==a for item in self.history)<2:continue
                anchors=[]
                for b,w in stalk.items():
                    if b==a or b in follows.values():continue
                    targets=[k for k in foes if eligible(s,b,k)]
                    if not targets:continue
                    t=min(targets,key=lambda k:(math.dist(w['position'],foes[k]['position']),k))
                    anchors.append((sum(math.dist(v['position'],w['position'])<=reach(v,w) for v in foes.values()),math.dist(w['position'],foes[e]['position']),b,t))
                if anchors:
                    _,_,b,t=min(anchors);pairs.append((-sum(x==a for x in follows.values()),u['shield'],a,e,b,t))
            if not pairs:return cmd
            _,_,a,e,b,t=min(pairs);self.roles=a,e,b,t;self.age=0
        a,e,b,t=self.roles
        if a not in stalk or b not in stalk or e not in foes or t not in foes or follows.get(e)!=a or self.age>=8:
            self.closed=True;return cmd
        u,v,w=stalk[a],foes[e],stalk[b]
        if u['shield']<=10 and self.age>0:
            # A new unit can inherit this pursuit only if recent visible motion points at it.
            self.closed=True;return cmd
        self.age+=1;cur=u['position'];p=v['position'];bpos=w['position'];cd=u['weapon_cooldown_loops']
        choices=list(g.tools.destinations(s,a));controls={1:cur,**{m:q for m,q in choices}}
        def forecast(q):
            purs=list(p);anchor=0;kiter=0
            for _ in range(4):
                d=math.dist(q,purs);step=min(max(0.,d-reach(v,u)),1.47 if v['unit_type_id']==74 else 1.125)
                if d>.01:purs=[purs[i]+step*(q[i]-purs[i])/d for i in range(2)]
                anchor+=math.dist(bpos,purs)<=reach(w,v)+.03
                kiter+=math.dist(q,purs)<=reach(v,u)+.03
            return anchor,kiter
        fc0=forecast(cur);ready=cd<=6 and eligible(s,a,e)
        candidates=[]
        for move,pos in controls.items():
            if move==1:continue
            f=forecast(pos)
            # Original 'time in reach' is ambiguous. Test enemy coverage of the pursued
            # unit literally and also joint coverage by the unpressured partner.
            if self.variant=='bait_literal':term=2*(f[1]-fc0[1])
            else:term=2*(f[0]-fc0[0])-2*(f[1]-fc0[1])
            value=term-3*ready-.5*(math.dist(pos,bpos)-math.dist(cur,bpos))
            candidates.append((value,move))
        if candidates and max(candidates)[0]>.05:cmd[g.index(a)]=max(candidates)[1]
        elif ready:cmd[g.index(a)]=g.shot(e)
        elif self.variant=='bait_literal':cmd[g.index(a)]=1
        if self.variant!='bait_kiter_only':
            pressure=sum(math.dist(bpos,q['position'])<=reach(q,w) for q in foes.values())
            if pressure>=2 and w['shield']<.3*w['max_shield']:
                centre=g.avg([q['position'] for q in live.values()]);cmd[g.index(b)]=g.toward(s,b,centre,cmd[g.index(b)])
            elif eligible(s,b,t):cmd[g.index(b)]=g.shot(t)
        self.telemetry=dict(bound=[a,b,e,t],age=self.age,enemy_reach=fc0[1],anchor_reach=fc0[0],can_release=ready,changed=[i for i in range(5) if old[i]!=cmd[i]])
        return cmd

from pathlib import Path
import json,math
from ctypes import CDLL,c_int,c_double,POINTER
from importlib.util import spec_from_file_location,module_from_spec
HERE=Path(__file__).resolve().parent;H=HERE.parents[1]
def mod(key,p):
    spec=spec_from_file_location(key,p);m=module_from_spec(spec);spec.loader.exec_module(m);return m
contact=mod('upper4_contact',H/'skills/contact_policy.py')
obs=mod('upper4_observe',H/'preference/features.py')
flight=mod('upper4_flight',H/'reservations/flight.py')
class TeamPolicy:
    def __init__(self,variant):
        self.lib=CDLL(str(HERE/'probe.so'))
        self.lib.plan_margin.argtypes=[POINTER(c_double),POINTER(c_int),POINTER(c_int),POINTER(c_int)]
        self.lib.plan_margin.restype=c_double
        self.low=contact.TeamPolicy('glm_contact4')
        self.low.option.mode=9 if variant.endswith('k1') else 6
        self.on='p1' in variant;self.prev=None;self.wide=None;self.telemetry={}
    def act(self,payload,base):
        s=payload['state'];out=list(self.low.act(payload,base));f=obs.observe(s);f['actions']=out;old=self.prev;self.prev=f;vs=f['visible_enemies'];us=f['allies']
        self.telemetry={'p1':self.on};stalkers=[a for a,u in us.items() if u[0]==74]
        if self.wide is None:self.wide=len(stalkers)>=4 and max(math.dist(u[1],v[1]) for u in us.values() for v in us.values())>12
        if not self.on or not self.wide or old is None or len(stalkers)<3 or not vs:return out
        fired=flight.released(old,f)
        if len(fired)!=1:return out
        a=fired[0];t,how=flight.assignment(old,a)
        if how!='explicit' or t not in vs or old['allies'][a][0]!=74:return out
        past=old['visible_enemies'][t];v=vs[t];pending=flight.volley(old['allies'][a],past)
        if flight.hp(past)-flight.hp(v)>2 or flight.hp(v)<=pending+1:return out
        _,front,_=min((math.dist(u[1],w[1]),k,e) for k,u in us.items() for e,w in vs.items())
        closest=sorted(stalkers,key=lambda k:(math.dist(us[k][1],us[front][1]),k))
        candidates=[k for k in closest[2:] if k!=a and us[k][4]<=8 and s['relations'][k][t]['smac_attack_available'] and s['relations'][k][t]['in_weapon_range']]
        if not candidates:return out
        raw=(c_double*70)();follow=(c_int*5)(*[-1]*5);rec=(c_int*5)()
        for off,units in ((0,us),(5,vs)):
            for k,u in units.items():
                i=int(k[1:]);j=(i+off)*7;raw[j:j+7]=[*u[1],u[2],u[3],u[4] or 0,{73:1,74:2,4:3}[u[0]],flight.RAD[u[0]]]
                if off:follow[i]=int(self.low.option.pursuit.follow[k][1:])
                else:rec[i]=int(k in old['allies'] and u[3]>old['allies'][k][3]+.05)
        margin=self.lib.plan_margin(raw,(c_int*5)(*out),follow,rec)
        self.telemetry.update(target=t,projected_margin=round(margin,3),candidate=candidates[0],in_flight=round(pending,1))
        if margin>0:
            i=int(candidates[0][1:]);cmd=6+int(t[1:]);self.telemetry['changed']=out[i]!=cmd;out[i]=cmd
        return out

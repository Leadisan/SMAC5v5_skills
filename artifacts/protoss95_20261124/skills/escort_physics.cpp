// Short counterfactual forecasts for legal native Protoss game actions.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
constexpr int n = 10;
constexpr double radius[] = {0, .5, .625, 1.0};
constexpr double speed[] = {0,2.25/16,2.953125/16,2.25/16};
constexpr double reach[] = {0,.1,6,7};
constexpr double cooldown[] = {0,19.2,29.92,24.0};
constexpr double charge[] = {0,150,160,350};
constexpr double fighter[] = {0,32,48,78};
struct Unit {
    double x=0, y=0, hp=0, shield=0, cd=0;
    int type=0;
    bool alive() const {return type!=0 && hp>0;}
    double total() const {return hp+shield;}
};
using Board=std::array<Unit,n>;
using Plan=std::array<int,5>;

double distance(const Unit &a,const Unit &b) {return std::hypot(a.x-b.x,a.y-b.y);}
double gap(const Unit &a,const Unit &b) {return distance(a,b)-reach[a.type]-radius[a.type]-radius[b.type];}
int teamstart(int i) {return i<5?0:5;}
double volley(const Unit &a,const Unit &b) {
    if(a.type==1) return b.shield>0?16:14;
    if(a.type==2) return 13+(b.type!=1?5:0)-(b.shield<=0);
    return (b.type==1?30:20)-(b.shield<=0?2:0);
}
void approach(Unit &u,const Unit &v,double step) {
    double d=distance(u,v);
    double ratio = std::min(1., step/std::max(.001,d));
    u.x+=(v.x-u.x)*ratio; u.y+=(v.y-u.y)*ratio;
}
int target(const Board &b,int actor,bool enemy_ai,int sample) {
    int best=-1; double best_cost=std::numeric_limits<double>::infinity();
    const auto &u=b[actor]; int other=5-teamstart(actor);
    for(int j=other;j<other+5;j++) {
        if(!b[j].alive())continue;
        double d=gap(u,b[j]), cost=distance(u,b[j]);
        if(!enemy_ai) {
            double shots=b[j].total()/volley(u,b[j]);
            cost=2.4*std::max(0.,d)+.42*shots+.1*distance(u,b[j]);
            if(sample==1)cost+=.5*std::max(0.,d);
            if(b[j].type==3)cost-=.9;
        }
        if(cost<best_cost){best_cost=cost;best=j;}
    }
    return best;
}
void apply_damage(Unit &u, double damage) {
    double absorb=std::min(u.shield,damage);
    u.shield-=absorb; u.hp=std::max(0.,u.hp-(damage-absorb));
}
double value(const Board &b) {
    double ans=0.;
    for(int i=0;i<n;i++) {
        const auto &u=b[i]; if(!u.alive())continue;
        double shots=0; int other=5-teamstart(i);
        for(int j=other;j<other+5;j++) {
            if(!b[j].alive())continue;
            double t=std::max(0.,gap(u,b[j]))/speed[u.type];
            double wait=std::max(t,u.cd);
            shots=std::max(shots,(1.-std::min(1.,wait/32.))*volley(u,b[j]));
        }
        double score=.78*u.total()+fighter[u.type]+.35*shots;
        ans+=(i<5?score:-score);
    }
    return ans;
}
void separate(Board &b) {
    for(int i=0;i<n;i++) {
        if(!b[i].alive())continue;
        for(int j=i+1;j<n;j++) {
            if(!b[j].alive())continue;
            auto &a=b[i]; auto &c=b[j];
            double dx=a.x-c.x,dy=a.y-c.y;
            double push=radius[a.type]+radius[c.type];
            if(std::abs(dx)>=push||std::abs(dy)>=push)continue;
            double d=std::hypot(dx,dy);
            if(d<.005||d>=push)continue;
            double f=.47*(push-d)/d;
            a.x+=dx*f; a.y+=dy*f;
            c.x-=dx*f; c.y-=dy*f;
        }
        b[i].x=std::clamp(b[i].x,radius[b[i].type],32-radius[b[i].type]);
        b[i].y=std::clamp(b[i].y,radius[b[i].type],32-radius[b[i].type]);
    }
}
thread_local int decision_mode=6;
thread_local int recovering[5]={};
double contact_margin(const Board& at_start,const Board& end) {
    int ally=-1,enemy=-1; double closest=1e9;
    for(int i=0;i<5;i++) if(end[i].alive()) for(int j=5;j<10;j++) {
        if(!end[j].alive())continue;
        auto d=distance(end[i],end[j]);
        if(d<closest){ally=i;enemy=j;closest=d;}
    }
    if(ally<0)return 0.;
    double margin=0;
    for(int i=0;i<5;i++) {
        if(end[i].alive() && end[i].type==2 && end[i].cd<=8 && gap(end[i],end[enemy])<=.02)margin++;
    }
    for(int j=5;j<10;j++) {
        if(end[j].alive() && gap(end[j],end[ally])<=.02)margin--;
    }
    double change=end[ally].shield-at_start[ally].shield;
    return margin+(change<-.05?-1.:((change>.05 || recovering[ally])?1.:0.));
}
thread_local int observed_shots[5]={-1,-1,-1,-1,-1};
#include "escort_orders.inc"
double projected(const Board &initial,const Plan &plan,const int* follows,int length,int sample) {
    Board b=initial; Plan dynamic=plan; int focus[n]; std::fill_n(focus,n,-1);
    for(int i=5;i<n;i++){
        focus[i]=sample==0?follows[i-5]:target(b,i,true,0);
        if(b[i].alive()) b[i].cd=sample==0?1:cooldown[b[i].type]*.55;
    }
    double mid=0.;
    double delayed[3][n]={};
    if(decision_mode==8) {
        for(int a=0;a<5;a++) {
            int j=observed_shots[a];
            if(j>=5 && j<10 && b[a].alive() && b[j].alive())delayed[sample][j]+=.80*volley(b[a],b[j]);
        }
    }
    for(int loop=0;loop<length;loop+=4) {
        if(hero>=0 && loop>0 && loop<contract && loop%8==0){
            Plan fallback{};
            for(int a=0;a<5;a++){
                if(!b[a].alive()){fallback[a]=0;continue;}
                int t=target(b,a,false,sample);fallback[a]=t>=5 && accept_order(b,a,t+1,nullptr)?t+1:1;
            }
            dynamic=escort(b,fallback,follows,hero,mark,coverage,nullptr);
        }
        Board next=b; const int tick=loop/4; double* dmg=delayed[tick%3];
        for(int i=0;i<n;i++) {
            const auto &u=b[i]; auto &v=next[i]; if(!u.alive())continue;
            v.cd=std::max(0.,u.cd-4);
            int action=i<5 && (loop<8 || (hero>=0 && loop<contract))?dynamic[i]:-1;
            if(action>=2&&action<=5) {
                double delta=4*speed[u.type];
                if(decision_mode==7) {
                    const double vx=(action==4)-(action==5),vy=(action==2)-(action==3);
                    double clearance=9.;
                    for(int k=0;k<n;k++) {
                        if(k==i || !b[k].alive())continue;
                        double dx=b[k].x-u.x,dy=b[k].y-u.y;
                        double along=dx*vx+dy*vy,across=std::abs(dx*vy-dy*vx);
                        double combined=radius[u.type]+radius[b[k].type];
                        if(along>0 && across<combined)
                            clearance=std::min(clearance,along-std::sqrt(combined*combined-across*across));
                    }
                    if(clearance<.30)delta*=u.type==1?.71:.55;
                }
                v.x+=delta*((action==4)-(action==5));v.y+=delta*((action==2)-(action==3));
                continue;
            }
            if(i<5 && action>=6)focus[i]=action-6+5;
            else if(i<5 && (focus[i]<0||loop%8==0||!b[focus[i]].alive()))
                focus[i]=target(b,i,false,sample);
            if(focus[i]<0||!b[focus[i]].alive()) focus[i]=target(b,i,i>=5,sample);
            int j=focus[i]; if(j<0)continue;
            if(action==1) {
                int other=5-teamstart(i);j=-1;
                for(int k=other;k<other+5;k++) if(b[k].alive()&&gap(u,b[k])<=.02
                    &&(j<0||distance(u,b[k])<distance(u,b[j])))j=k;
                if(j<0)continue;
            }
            const auto &victim=b[j]; double g=gap(u,victim);
            if(g>.02) {
                approach(v,victim,std::min(g,4*speed[u.type]));
            } else if(v.cd<=0.) {
                // A released ranged shot commonly lands in the following native decision window.
                int delay=u.type==1?0:(sample==0?1:2);
                double *impact=delayed[(tick+delay)%3];
                impact[j]+=volley(u,victim);v.cd=cooldown[u.type];
                if(u.type==3) {
                    double d=std::max(.01,distance(u,victim));
                    for(int k=teamstart(j);k<teamstart(j)+5;k++) {
                        if(k==j||!b[k].alive())continue;
                        double dx=b[k].x-victim.x,dy=b[k].y-victim.y;
                        double along=std::abs(dx*(victim.x-u.x)+dy*(victim.y-u.y))/d;
                        double across=std::abs(dy*(victim.x-u.x)-dx*(victim.y-u.y))/d;
                        if(along<.8+radius[b[k].type]&&across<1.45+radius[b[k].type])
                            impact[k]+=.8*volley(u,b[k]);
                    }
                }
            }
        }
        for(int i=0;i<n;i++)if(next[i].alive())apply_damage(next[i],dmg[i]);
        std::fill_n(dmg,n,0.);
        separate(next);b=next;
        if(loop==12)mid=value(b);
    }
    for(int k=0;k<n;k++) if(b[k].alive()) {
        double committed=delayed[0][k]+delayed[1][k]+delayed[2][k];
        apply_damage(b[k],.75*committed);
    }
    double terminal=.7*value(b)+.3*mid;
    if(decision_mode==9 || decision_mode==10 || decision_mode==12){
        double term=contact_margin(initial,b);
        terminal+=(decision_mode==10?-1.:1.)*6.041*term;
    }
    return terminal;
}
}
extern "C" void select_protoss(const double*raw,const int*mask,const int*orig,const int*follows,
                              int mode,int*orders,double*change) {
    decision_mode=mode; Board b; Plan initial;std::copy_n(orig,5,initial.begin());
    for(int i=0;i<n;i++){const double*d=raw+7*i;b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5]};}
    int length=(mode==11||mode==12)?56:(mode==1?40:32);
    auto score=[&](const Plan&a) {
        return .5*(projected(b,a,follows,length,0)+projected(b,a,follows,length,1));
    };
    auto legal=[&](int i,int cmd){
        if(!mask[i*11+cmd])return false;
        const auto&u=b[i];
        if(mode==0) return cmd>=6 && u.cd<=8 && gap(u,b[cmd-1])<=.12;
        if(mode==1 && cmd>=2 && cmd<=5 && u.cd<=5 && initial[i]>=6 &&
            gap(u,b[initial[i]-1])<=.02)return false;
        return true;
    };
    double base=score(initial);Plan chosen=initial;double best=base;
    // Test coordinated fast kills. A single shot redirected on its own cannot score a group kill.
    for(int j=5;j<10;j++) {
        if(!b[j].alive())continue;
        int cmd=1+j; Plan joint=initial;int changed=0;
        for(int i=0;i<5;i++)if(b[i].alive()&&legal(i,cmd) && gap(b[i],b[j])<.2){
            changed+=joint[i]!=cmd;joint[i]=cmd;
        }
        if(changed==0)continue;
        double s=score(joint)-1.75*changed;
        if(s>best){best=s;chosen=joint;}
    }
    // Check a one-actor change against each complete joint plan.
    for(int i=0;i<5;i++) {
        if(!b[i].alive())continue;
        for(int cmd=1;cmd<11;cmd++) {
            if(!legal(i,cmd)||cmd==initial[i])continue;
            Plan a=initial;a[i]=cmd;double s=score(a);
            if(s>best){best=s;chosen=a;}
        }
    }
    double threshold=mode==0?6.5:mode==1?11.:13.;
    if(best<base+threshold){chosen=initial;best=base;}
    std::copy_n(chosen.begin(),5,orders);*change=best-base;
}

extern "C" void set_observed_shots(const int* src){std::copy_n(src,5,observed_shots);}

extern "C" void set_observed_recovery(const int* src){std::copy_n(src,5,recovering);}

extern "C" void select_escort(const double* raw,const int* mask,const int* orig,const int* follows,
                             int mode,int* out,double* delta,int* locks) {
    Board b;Plan reference;std::copy_n(orig,5,reference.begin());
    for(int i=0;i<n;i++){auto d=raw+7*i;b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5]};}
    decision_mode=9;coverage=mode==21?0:1;contract=mode==22?16:24;int length=48;
    auto assign=[&](int h,int e){
        hero=h;mark=e;chosen_pair[0]=chosen_pair[1]=-1;
        double first=100,second=100;
        for(int i=0;i<5;i++){
            if(i==h||!b[i].alive())continue;
            double cost=std::max(0.,gap(b[i],b[e]))+std::max(0.,gap(b[i],b[h])*.2)+b[i].cd*.018;
            if(cost<first){second=first;chosen_pair[1]=chosen_pair[0];first=cost;chosen_pair[0]=i;}
            else if(cost<second){second=cost;chosen_pair[1]=i;}
        }
    };
    Plan best=reference;double high=0.;int best_h=-1,best_e=-1;
    if(locks[2]>0 && locks[0]>=0 &&locks[1]>=5 &&b[locks[0]].alive() && b[locks[1]].alive()){
        assign(locks[0],locks[1]);
        best=escort(b,reference,follows,hero,mark,coverage,mask);locks[2]--;best_h=hero;best_e=mark;
    }else{
        hero=-1;mark=-1;
        double ref[2]={projected(b,reference,follows,length,0),projected(b,reference,follows,length,1)};
        for(int h=0;h<5;h++)if(b[h].alive()){
            for(int e=5;e<n;e++)if(b[e].alive() && follows[e-5]==h && gap(b[e],b[h])<5.){
                assign(h,e);
                Plan candidate=escort(b,reference,follows,h,e,coverage,mask);int count=0;
                for(int i=0;i<5;i++)count+=candidate[i]!=reference[i];
                if(!count)continue;
                double ga=projected(b,candidate,follows,length,0)-ref[0],gb=projected(b,candidate,follows,length,1)-ref[1];
                double gain=.33*std::min(ga,gb)+.335*(ga+gb)-1.75*count;
                if(gain>std::max(14.,high)){high=gain;best=candidate;best_h=h;best_e=e;}
            }
        }
        locks[2]=best_h<0?0:contract/8-1;
    }
    locks[0]=best_h;locks[1]=best_e;std::copy_n(best.begin(),5,out);*delta=high;
}

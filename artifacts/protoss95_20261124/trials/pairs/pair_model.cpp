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
double projected(const Board &initial,const Plan &plan,const int* follows,int length,int sample,int hold) {
    Board b=initial; int focus[n]; std::fill_n(focus,n,-1);
    for(int i=5;i<n;i++){
        focus[i]=sample==0?follows[i-5]:target(b,i,true,0);
        if(b[i].alive()) b[i].cd=sample==0?1:cooldown[b[i].type]*.55;
    }
    double mid=0;
    for(int loop=0;loop<length;loop+=4) {
        Board next=b; double dmg[n]={};
        for(int i=0;i<n;i++) {
            const auto &u=b[i]; auto &v=next[i]; if(!u.alive())continue;
            v.cd=std::max(0.,u.cd-4);
            int action=i<5&&loop<hold?plan[i]:-1;
            if(action>=2&&action<=5) {
                double delta=4*speed[u.type];
                v.x+=delta*((action==4)-(action==5));v.y+=delta*((action==2)-(action==3));
                continue;
            }
            if(i<5 && action>=6)focus[i]=action-6+5;
            else if(i<5 && (focus[i]<0||loop%8==0||!b[focus[i]].alive()))
                focus[i]=target(b,i,false,sample);
            if(focus[i]<0||!b[focus[i]].alive()) focus[i]=target(b,i,i>=5,sample);
            int j=focus[i]; if(j<0)continue;
            if(action==1 && gap(u,b[j])>.02) {
                int other=5-teamstart(i);j=-1;
                for(int k=other;k<other+5;k++) if(b[k].alive()&&gap(u,b[k])<=.02
                    &&(j<0||distance(u,b[k])<distance(u,b[j])))j=k;
                if(j<0)continue;
            }
            const auto &victim=b[j]; double g=gap(u,victim);
            if(g>.02) {
                approach(v,victim,std::min(g,4*speed[u.type]));
            } else if(v.cd<=0.) {
                dmg[j]+=volley(u,victim);v.cd=cooldown[u.type];
                if(u.type==3) {
                    double d=std::max(.01,distance(u,victim));
                    for(int k=teamstart(j);k<teamstart(j)+5;k++) {
                        if(k==j||!b[k].alive())continue;
                        double dx=b[k].x-victim.x,dy=b[k].y-victim.y;
                        double along=std::abs(dx*(victim.x-u.x)+dy*(victim.y-u.y))/d;
                        double across=std::abs(dy*(victim.x-u.x)-dx*(victim.y-u.y))/d;
                        if(along<.8+radius[b[k].type]&&across<1.45+radius[b[k].type])
                            dmg[k]+=.8*volley(u,b[k]);
                    }
                }
            }
        }
        for(int i=0;i<n;i++)if(next[i].alive())apply_damage(next[i],dmg[i]);
        separate(next);b=next;
        if(loop==12)mid=value(b);
    }
    return .80*value(b)+.20*mid;
}
}

extern "C" void select_protoss(const double*raw,const int*mask,const int*orig,const int*follows,
                               int mode,int*orders,double*change) {
    mode-=10;
    Board b; Plan original;
    std::copy_n(orig,5,original.begin());
    for(int i=0;i<10;i++){const double* d=raw+7*i; b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5]};}
    int hold=mode==2?8:16;
    int horizon=mode==2?32:40;
    double baseline[2];
    for(int sim=0;sim<2;sim++)baseline[sim]=projected(b,original,follows,horizon,sim,hold);
    auto score=[&](const Plan&a) {
        double x=projected(b,a,follows,horizon,0,hold)-baseline[0];
        double y=projected(b,a,follows,horizon,1,hold)-baseline[1];
        if(mode==1)return .7*std::min(x,y)+.15*(x+y);
        return .41*(x+y)+.18*std::min(x,y);
    };
    bool active[5]={};int num=0;
    for(int i=0;i<5;i++){if(!b[i].alive())continue;
        for(int j=5;j<10;j++){if(b[j].alive() && std::min(gap(b[i],b[j]),gap(b[j],b[i]))<2.1){active[i]=true;break;}}
        num+=active[i];
    }
    Plan best=original;double value=0;
    auto legal=[&](int i,int cmd){
        if(!mask[i*11+cmd])return false;
        if(cmd>=2 && cmd<=5 && original[i]>=6 && b[i].cd<=4 &&
            b[original[i]-1].alive() && gap(b[i],b[original[i]-1])<=.05 &&
            b[original[i]-1].total()<=volley(b[i],b[original[i]-1])+2) return false;
        return true;
    };
    if(num){
        double prof[5][11];
        for(int i=0;i<5;i++)std::fill_n(prof[i],11,-1e9);
        for(int i=0;i<5;i++){if(!active[i])continue;
            for(int cmd=1;cmd<=10;cmd++){if(!legal(i,cmd)||original[i]==cmd)continue;
                Plan t=original;t[i]=cmd;double v=score(t)-1;
                prof[i][cmd]=v;
                if(v>value){value=v;best=t;}
            }
        }
        // A more distant new target may need two simultaneous shots before its value is visible.
        for(int j=5;j<10;j++){if(!b[j].alive())continue;
            int cmd=1+j;Plan t=original;int used=0;
            for(int i=0;i<5;i++)if(active[i] && original[i]!=cmd && legal(i,cmd) && gap(b[i],b[j])<.4){t[i]=cmd;used++;}
            if(used>=2){
                double v=score(t)-1.8*used;if(v>value){value=v;best=t;}
            }
        }
        int ranked[5][3];
        for(int i=0;i<5;i++){std::fill_n(ranked[i],3,-1);if(!active[i])continue;
            for(int j=0;j<3;j++){
                int k=std::max_element(prof[i]+1,prof[i]+11)-prof[i];
                if(prof[i][k]<-18)break;
                ranked[i][j]=k;prof[i][k]=-1e9;
            }
        }
        for(int a=0;a<5;a++)for(int i=0;i<3;i++){int ca=ranked[a][i];if(ca<0)break;
            for(int other=a+1;other<5;other++)for(int j=0;j<3;j++){int cb=ranked[other][j];if(cb<0)break;
                Plan t=original;t[a]=ca;t[other]=cb;
                double v=score(t)-3.6;
                if(v>value){value=v;best=t;}
            }
        }
    }
    double bound=mode==1?13.:mode==2?13.:11.;
    if(value<bound){value=0.;best=original;}
    std::copy_n(best.begin(),5,orders);*change=value;
}

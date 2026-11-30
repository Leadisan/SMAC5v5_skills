// Joint options for the three Zerg unit types. All positions and clocks supplied by the
// controller come from the public view. This is an internal model, never the evaluator.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
using std::min; using std::max;
struct Unit { double x,y,h,cd; int type; };
using World=std::array<Unit,10>;
using Orders=std::array<int,5>;
struct Plan { int focus,runner,style; };
constexpr double radius[]={0,.375,.5,.375},range[]={0,.1,5,.25};
constexpr double speed[]={0,.1846,.1406,.1406},period[]={0,11.2,13.3,1.};
constexpr double dx[]={0,0,0,0,1,-1},dy[]={0,0,1,-1,0,0};
double gap(const Unit &a,const Unit &b){return std::hypot(a.x-b.x,a.y-b.y);}
double reach(const Unit&a,const Unit&b){return radius[a.type]+radius[b.type]+range[a.type];}
int nearest(const World&w,int i){
    int selected=-1; double best=1000;
    for(int j=i<5?5:0;j<(i<5?10:5);++j) if(w[j].h>0){
        double d=gap(w[i],w[j]);if(d<best){best=d;selected=j;}
    }
    return selected;
}
int combat_target(const World&w,int i,int focus){
    int selected=-1;double best=-1e9;const auto&u=w[i];
    for(int j=5;j<10;j++)if(w[j].h>0){
        double d=gap(u,w[j]);bool close=d<=reach(u,w[j]);int neighbors=0;
        if(u.type==3)for(int k=5;k<10;k++)neighbors+=w[k].h>0&&gap(w[k],w[j])<2.;
        double score= -1.2*d-.05*w[j].h+2.*neighbors+(w[j].type==2?1.4:0)+
                     (close?2.:0)+(j==focus?6.:0)+(close&&w[j].h<=(u.type==2?12.2:5.2)?9.:0);
        if(score>best){best=score;selected=j;}
    }
    return selected;
}
int closest_direction(const Unit&u,double x,double y,const int*mask){
    int act=1;double best=std::hypot(x-u.x,y-u.y);
    for(int a=2;a<=5;a++){
        if(mask&&!mask[a])continue;
        double xx=u.x+8*speed[u.type]*dx[a],yy=u.y+8*speed[u.type]*dy[a];
        if(xx<.55||xx>31.45||yy<.55||yy>31.45)continue;
        double v=std::hypot(x-xx,y-yy);if(v+.02<best){act=a;best=v;}
    }
    return act;
}
void plan_orders(const World&w,const Plan&p,const int*tracking,const int*masks,Orders&out){
    for(int i=0;i<5;i++){
        const auto&u=w[i];if(u.h<=0){out[i]=0;continue;}
        int j=combat_target(w,i,p.focus);if(j<0){out[i]=1;continue;}
        const int* mask=masks?masks+11*i:nullptr;
        int k=nearest(w,i);
        const auto&v=w[j];double d=gap(u,v);bool fire=d<=reach(u,v)+.03;
        int pursued=0;double threat=100.;
        for(int e=5;e<10;e++)if(w[e].h>0&&tracking[e-5]==i){
            ++pursued;threat=min(threat,gap(u,w[e])-reach(w[e],u));
        }
        // A bait order is priced against the omitted shot. The other four units
        // still receive their own focus and contact decisions in the same rollout.
        if((p.runner==i||p.style==2&&u.type==2)&&u.type!=3&&pursued&&threat<2.3&&
            (!fire||u.cd>6||u.h<(u.type==2?30:16)||p.style==3)){
            int chosen=1;double best=-1e9;
            for(int a=1;a<=5;a++){
                if(mask&&!mask[a])continue;
                Unit point=u;point.x+=8*speed[u.type]*dx[a];point.y+=8*speed[u.type]*dy[a];
                if(point.x<.55||point.x>31.45||point.y<.55||point.y>31.45)continue;
                double safety=100,support=50,area=0;
                for(int e=5;e<10;e++)if(w[e].h>0&&tracking[e-5]==i)
                    safety=min(safety,gap(point,w[e])-reach(w[e],u));
                for(int b=0;b<5;b++)if(b!=i&&w[b].h>0)support=min(support,gap(point,w[b]));
                for(int b=0;b<5;b++)if(b!=i&&w[b].h>0&&w[b].type==2&&k>=0)
                    area+=max(0.,7.-gap(w[b],w[k]));
                double z=min(4.,safety)-.20*max(0.,support-3.5)+
                    .18*min({4.,point.x,point.y,32.-point.x,32.-point.y})+.03*area;
                if(z>best+.001){best=z;chosen=a;}
            }
            if(chosen!=1){out[i]=chosen;continue;}
        }
        bool legal=mask?mask[6+j-5]:(d<=(u.type==2?5.:2.));
        if(legal){out[i]=6+j-5;continue;}
        if(fire){out[i]=1;continue;}
        if(p.style==1&&k>=0&&gap(u,w[k])<=reach(u,w[k])){
            bool direct=mask?mask[6+k-5]:gap(u,w[k])<=(u.type==2?5.:2.);
            out[i]=direct?6+k-5:1;continue;
        }
        if(u.type==1&&j==k&&d<3.9&&p.style!=3){out[i]=1;continue;}
        out[i]=closest_direction(u,v.x,v.y,mask);
    }
}
void follow(Unit&u,const Unit&v,double length){
    double x=v.x-u.x,y=v.y-u.y,n=std::hypot(x,y);
    if(n>.001){u.x+=x*min(1.,length/n);u.y+=y*min(1.,length/n);}
}
double worth(const World&w){
    double value=0;
    for(int i=0;i<10;i++)if(w[i].h>0){const auto&u=w[i];
        double z=u.h+(u.type==2?48.:u.type==1?24.:22.);value+=i<5?z:-z;
    }
    return value;
}
double rollout(World w,const Plan&p,const int*initial,int sample,int horizon,const Orders&first){
    int tracks[5];for(int j=0;j<5;j++){tracks[j]=sample==0?initial[j]:-1;w[5+j].cd=(sample==0?3.:8.);}
    double start=worth(w),total=0.;Orders acts=first;
    for(int t=0;t<horizon*4;t++){
        if(t%4==0){
            for(int e=5;e<10;e++)if(w[e].h>0&&(tracks[e-5]<0||w[tracks[e-5]].h<=0))
                tracks[e-5]=nearest(w,e);
            if(t>0)plan_orders(w,p,tracks,nullptr,acts);
        }
        World next=w; double harm[10]={};bool boom[10]={},fired[10]={};
        for(int i=0;i<10;i++)if(w[i].h>0){
            const auto&u=w[i];auto&n=next[i];n.cd=max(0.,u.cd-2.);int a=i<5?acts[i]:0;
            if(a>=2&&a<=5){n.x+=2*speed[u.type]*dx[a];n.y+=2*speed[u.type]*dy[a];continue;}
            int j=i<5?(a>=6?a-1:nearest(w,i)):tracks[i-5];
            if(j<0||w[j].h<=0)j=nearest(w,i);
            if(j<0)continue;
            double d=gap(u,w[j]);
            if(d<=reach(u,w[j])+.06){
                if(n.cd<=0){
                    if(u.type==3)boom[i]=true;
                    else harm[j]+=u.type==2?12.:5.;
                    n.cd=period[u.type];
                }
            }else if(a!=1||d<(u.type==2?6.6:4.4))follow(n,w[j],2*speed[u.type]);
        }
        for(int pass=0;pass<3;pass++)for(int i=0;i<10;i++)if(w[i].h>0&&w[i].type==3&&!fired[i]&&(boom[i]||harm[i]>=w[i].h)){
            fired[i]=true;next[i].h=0.;
            for(int j=i<5?5:0;j<(i<5?10:5);j++)if(w[j].h>0&&gap(w[i],w[j])<=2.05+.2*radius[w[j].type])
                harm[j]+=w[j].type==3?20.:35.;
        }
        for(int i=0;i<10;i++)if(next[i].h>0){
            next[i].h-=harm[i];next[i].x=std::clamp(next[i].x,.6,31.4);next[i].y=std::clamp(next[i].y,.6,31.4);
        }
        for(int i=0;i<10;i++)if(next[i].h>0)for(int j=i+1;j<10;j++)if(next[j].h>0){
            auto&a=next[i];auto&b=next[j];double r=radius[a.type]+radius[b.type],d=gap(a,b);
            if(d>.001&&d<r){double f=.5*(r-d)/d,x=(a.x-b.x)*f,y=(a.y-b.y)*f;a.x+=x;a.y+=y;b.x-=x;b.y-=y;}
        }
        w=next;if(t==7||t==19)total+=.11*(worth(w)-start);
    }
    return .78*(worth(w)-start)+total;
}
extern "C" void select_plan(const double*raw,const int*mask,const int*track,const int*base,int horizon,int mode,double threshold,int*result,double*output){
    World w{};Orders incumbent{},chosen{};
    for(int i=0;i<10;i++)w[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
    for(int i=0;i<5;i++)incumbent[i]=base[i];chosen=incumbent;
    auto score=[&](const Plan&p,const Orders&orders){
        double a=rollout(w,p,track,0,horizon,orders),b=rollout(w,p,track,1,horizon,orders);
        return .65*min(a,b)+.35*max(a,b);
    };
    double gain=threshold,best=-1e12;int best_focus=-1,best_runner=-1,best_style=-1;
    for(int f=-1;f<5;f++){
        if(f>=0&&w[5+f].h<=0)continue;
        for(int runner=-1;runner<(mode==1?0:5);runner++){
            if(runner>=0&&(w[runner].h<=0||w[runner].type==3))continue;
            int style=runner>=0?3:(mode==2?2:1);
            Plan plan{f<0?-1:5+f,runner,style};Orders first{};plan_orders(w,plan,track,mask,first);
            if(first==incumbent)continue;
            double v=score(plan,first);
            // A paired continuation implements exactly the same planned macro after
            // the opening command. This prices the first action without giving
            // a candidate credit for a completely different future controller.
            double ref=score(plan,incumbent);double dv=v-ref;
            if(dv<=threshold)continue;
            double criterion=mode==1?v:dv+.22*v;
            if(criterion>best){best=criterion;gain=dv;chosen=first;best_focus=f;best_runner=runner;best_style=style;}
        }
    }
    for(int i=0;i<5;i++)result[i]=chosen[i];
    output[0]=gain;output[1]=best_focus;output[2]=best_runner;output[3]=best_style;
}

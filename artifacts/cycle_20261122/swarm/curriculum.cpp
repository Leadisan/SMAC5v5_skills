// Domain-randomized, typed lower skills optimized under an opponent that tracks
// the nearest unit while idle. Only the offline simulator has both full rosters.
#include "joint.cpp"
using Theta=std::array<double,20>;
struct Memory{ double x,y; bool spread; };
static Memory init(const World&w,const Theta&p){
    double x=0,y=0,tot=0,diam=0;
    for(int i=0;i<5;i++)if(w[i].h>0){
        double wt=w[i].type==2?1.+2*p[0]:1.;
        x+=wt*w[i].x;y+=wt*w[i].y;tot+=wt;
        for(int j=0;j<i;j++)if(w[j].h>0)diam=max(diam,gap(w[i],w[j]));
    }
    x/=tot;y/=tot; double dx0=x-16.,dy0=y-16.,n=max(.1,std::hypot(dx0,dy0));
    if(diam>6){x+=p[1]*13.*dx0/n;y+=p[1]*13.*dy0/n;}
    return {std::clamp(x,2.,30.),std::clamp(y,2.,30.),diam>6};
}
static int visible_to(const World&w,int j){
    for(int i=0;i<5;i++)if(w[i].h>0&&gap(w[i],w[j])<(w[i].type==2?9.:8.))return 1;
    return 0;
}
static void skill(const World&w,const Theta&p,const Memory&camp,int step,const int*real_masks,
                  const int*tracked,Orders&acts,bool use_fog){
    int visible[5],primary=-1,allies=0;
    int pressure[5]={},threat[5]={};double top=-1e9;
    for(int i=0;i<5;i++)allies+=w[i].h>0;
    for(int j=5;j<10;j++){
        visible[j-5]=w[j].h>0&&(!use_fog||visible_to(w,j));if(!visible[j-5])continue;
        int attackers=0;
        for(int i=0;i<5;i++)if(w[i].h>0){
            double d=gap(w[i],w[j]);
            attackers+=d<=reach(w[i],w[j])+2.;
            if(d<=reach(w[j],w[i])+1.5)threat[i]++;
        }
        int t=tracked[j-5];if(t>=0&&w[t].h>0&&gap(w[j],w[t])<reach(w[j],w[t])+2.5)pressure[t]++;
        double near=100.;
        for(int i=0;i<5;i++)if(w[i].h>0)near=min(near,gap(w[i],w[j]));
        double value=(.5+3*p[2])*attackers-(.015+.12*p[3])*w[j].h-.4*near+
                  (w[j].type==2?7*p[4]:0)+(w[j].type==3?6*p[5]:0);
        if(value>top){top=value;primary=j;}
    }
    int nearby=0;
    for(int i=0;i<5;i++)if(w[i].h>0&&std::hypot(w[i].x-camp.x,w[i].y-camp.y)<4)nearby++;
    double reserve[10]={};
    for(int pass=0;pass<2;pass++)for(int i=0;i<5;i++){
        const auto&u=w[i];if((u.type==2)!=(pass==0))continue;
        if(u.h<=0){acts[i]=0;continue;}
        const int* mask=real_masks?real_masks+11*i:nullptr;int target=-1;double best=-1e9;
        for(int j=5;j<10;j++)if(visible[j-5]){
            double d=gap(u,w[j]);int friends=0,foes=0;
            for(int k=0;k<5;k++)if(w[k].h>0&&gap(w[k],w[j])<reach(w[k],w[j])+1.5)friends++;
            for(int k=5;k<10;k++)if(visible[k-5]&&gap(w[k],w[j])<=2.1)foes++;
            double rate=-(.45+p[6])*d-(.01+.08*p[3])*w[j].h+
                (primary==j?7*p[7]:0)+friends*p[2]+(w[j].type==2?3*p[4]:0)+
                (u.type==3?(.5+5*p[8])*foes:0)+(u.type==2&&w[j].type==3?7*p[5]:0)+
                (d<=reach(u,w[j])?2+4*p[9]:0)-(reserve[j]>=w[j].h?9*p[10]:0);
            if(w[j].h<(u.type==2?12.2:5.2)&&d<reach(u,w[j])+.4)rate+=6;
            if(rate>best){best=rate;target=j;}
        }
        double tx=camp.x,ty=camp.y;
        bool gather=camp.spread&&step<int(5+28*p[11])&&nearby<allies&&allies>=3;
        if(target<0){
            if(step>32){tx=16;ty=16;}
            acts[i]=closest_direction(u,tx,ty,mask);continue;
        }
        const auto&v=w[target];double d=gap(u,v);bool physical=d<=reach(u,v)+.06;
        bool legal=mask?mask[6+target-5]:d<=(u.type==2?5:2);
        // Score withdrawal only when a tracked enemy is near; an unpressured shooter keeps its turn.
        bool escape=u.type!=3&&pressure[i]&&threat[i]&&allies>1&&
            (u.h/(u.type==2?90.:35.)<p[12]||pressure[i]>=int(1+3*p[13]));
        if(escape&&(u.cd>8*p[14]||!physical)){
            double maxv=-1e9;int move=1;
            for(int a=1;a<=5;a++){
                if(mask&&!mask[a])continue;
                Unit q=u;q.x+=dx[a]*speed[u.type]*8;q.y+=dy[a]*speed[u.type]*8;
                if(q.x<.6||q.x>31.4||q.y<.6||q.y>31.4)continue;
                double safe=15.,friends=30.;
                for(int j=5;j<10;j++)if(visible[j-5]&&tracked[j-5]==i)safe=min(safe,gap(q,w[j])-reach(w[j],q));
                for(int b=0;b<5;b++)if(b!=i&&w[b].h>0)friends=min(friends,gap(q,w[b]));
                double value=min(safe,4.)-p[15]*.85*max(0.,friends-2.)+
                    p[16]*min({3.,q.x,q.y,32.-q.x,32.-q.y})+.35*(a==1&&physical&&u.cd<=8);
                if(value>maxv){maxv=value;move=a;}
            }
            if(move!=1){acts[i]=move;continue;}
        }
        if(gather&&!physical&&d>1.+7.*p[17]){acts[i]=closest_direction(u,tx,ty,mask);continue;}
        if(legal){acts[i]=6+target-5;if(u.cd<=8)reserve[target]+=u.type==2?12.:u.type==3?35.:5.;continue;}
        bool nearest_visible=true;for(int j=5;j<10;j++)if(visible[j-5]&&gap(u,w[j])+.01<d)nearest_visible=false;
        if(physical||(u.type!=2&&nearest_visible&&d<1.+3.*p[18])){acts[i]=1;continue;}
        if(camp.spread||step>int(7+17*p[19])||d<6.7)acts[i]=closest_direction(u,v.x,v.y,mask);
        else acts[i]=1;
    }
}
extern "C" void get_skill(const double*raw,const double*par,const double*memory,int step,const int*mask,const int*track,int*out){
    World w{};Theta p;for(int i=0;i<10;i++)w[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
    std::copy(par,par+20,p.begin());Memory camp{memory[0],memory[1],memory[2]!=0};Orders ord{};
    skill(w,p,camp,step,mask,track,ord,false);std::copy(ord.begin(),ord.end(),out);
}
extern "C" void start_skill(const double*raw,const double*par,double*out){
    World w{};Theta p;std::copy(par,par+20,p.begin());
    for(int i=0;i<10;i++)w[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
    auto m=init(w,p);out[0]=m.x;out[1]=m.y;out[2]=m.spread;
}
extern "C" double arena(const double*raw,const double*par,int variation,int horizon){
    World w{};Theta p;std::copy(par,par+20,p.begin());int tracks[5]={-1,-1,-1,-1,-1};
    for(int i=0;i<10;i++)w[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
    int estimated[5]={-1,-1,-1,-1,-1};Memory camp=init(w,p);Orders acts{};
    double initial=worth(w);
    for(int t=0;t<horizon*2;t++){
        if(t%2==0){
            int ours=0,foes=0;
            for(int j=0;j<5;j++){
                ours+=w[j].h>0;foes+=w[5+j].h>0;
                if(w[j+5].h<=0)continue;
                if(tracks[j]<0||w[tracks[j]].h<=0)tracks[j]=nearest(w,j+5);
                if(visible_to(w,j+5)&&(estimated[j]<0||w[estimated[j]].h<=0||t%8==0))estimated[j]=nearest(w,j+5);
            }
            if(!ours||!foes)break;
            skill(w,p,camp,t/2,nullptr,estimated,acts,true);
        }
        World next=w;double damage[10]={};bool explode[10]={},used[10]={};
        for(int i=0;i<10;i++)if(w[i].h>0){
            auto&n=next[i];const auto&u=w[i];n.cd=max(0.,n.cd-4.);
            int a=i<5?acts[i]:0;
            if(a>=2&&a<=5){n.x+=4*speed[u.type]*dx[a];n.y+=4*speed[u.type]*dy[a];continue;}
            int j=i<5?(a>=6?a-1:nearest(w,i)):tracks[i-5];
            if(j<0||w[j].h<=0)j=nearest(w,i);
            if(j<0)continue;
            double d=gap(u,w[j]); if(d<=reach(u,w[j])+(variation%3-.8)*.16){
                if(n.cd<=0){
                    if(u.type==3)explode[i]=true;else damage[j]+=u.type==2?12.:5.;
                    n.cd=period[u.type]+(variation%4-1.5)*.7;
                }
            }else if(a!=1||d<(u.type==2?6.5:4.5))follow(n,w[j],4*speed[u.type]*(.93+.04*(variation%4)));
        }
        for(int pass=0;pass<3;pass++)for(int i=0;i<10;i++)if(w[i].h>0&&w[i].type==3&&!used[i]&&(explode[i]||damage[i]>=w[i].h)){
            used[i]=true;next[i].h=0;
            for(int j=i<5?5:0;j<(i<5?10:5);j++)if(w[j].h>0&&gap(w[i],w[j])<1.98+.13*(variation%3))damage[j]+=w[j].type==3?20.:35.;
        }
        for(int i=0;i<10;i++)if(next[i].h>0){next[i].h-=damage[i];next[i].x=std::clamp(next[i].x,.65,31.35);next[i].y=std::clamp(next[i].y,.65,31.35);}
        for(int i=0;i<10;i++)if(next[i].h>0)for(int j=i+1;j<10;j++)if(next[j].h>0){
            auto&a=next[i];auto&b=next[j];double r=radius[a.type]+radius[b.type],d=gap(a,b);
            if(d>.005&&d<r){double s=.5*(r-d)/d,x=(a.x-b.x)*s,y=(a.y-b.y)*s;a.x+=x;a.y+=y;b.x-=x;b.y-=y;}
        }
        w=next;
    }
    int n=0,e=0;for(int j=0;j<5;j++){n+=w[j].h>0;e+=w[5+j].h>0;}
    return .6*((e==0&&n>0)-(n==0&&e>0))+.4*std::tanh((worth(w)-initial)/110.);
}

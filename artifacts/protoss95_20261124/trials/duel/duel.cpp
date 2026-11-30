// Local closed-loop SMAC endgames with native cooldown, projectile delay and legal shots.
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
namespace {
constexpr int N=10;
const double RAD[]={0,.5,.625,1.}, RANGE[]={0,.1,6,7}, MASK[]={0,2.,6.,7.};
const double SPEED[]={0,2.25/16,2.953125/16,2.25/16}, CD[]={0,19.2,29.92,24.0}, SHIELD[]={0,50,80,150};
struct U{double x,y,h,s,cd;int k;double quiet;};
using Board=std::array<U,N>;using Plan=std::array<int,5>;
bool alive(const U& u){return u.k&&u.h>0;}
double hp(const U& u){return u.h+u.s;}
double gap(const U& a,const U& b,double x,double y){return std::hypot(x-b.x,y-b.y)-RAD[a.k]-RAD[b.k]-RANGE[a.k];}
double gap(const U&a,const U&b){return gap(a,b,a.x,a.y);}
double vol(const U&a,const U&v){return (a.k==1?16:a.k==2?(v.k==1?13:18):(v.k==1?30:20))-(v.s<=0?(a.k==2?1:2):0);}
int foe(int i){return i<5?5:0;}
int nearest(const Board& b,int i){int best=-1;double d=1e9;
  for(int j=foe(i);j<foe(i)+5;j++){if(!alive(b[j]))continue;
    double t=std::hypot(b[i].x-b[j].x,b[i].y-b[j].y);if(t<d){d=t;best=j;}}
  return best;}
int first(const Board&b,int i,int focus){
  if(focus>=0&&alive(b[focus]))return focus;
  return nearest(b,i);
}
double dx(int a){return (a==4)-(a==5);}double dy(int a){return (a==2)-(a==3);}
int choose(const Board& b,int i,int target,int style,const int* mask){
  const U& u=b[i];int j=first(b,i,target);if(j<0)return 1; const U&v=b[j];
  bool allowed=mask?mask[11*i+1+j]:std::hypot(u.x-v.x,u.y-v.y)<=MASK[u.k]+.01;
  int near=nearest(b,i);double g=gap(u,v);double closest=gap(b[near],u);
  int fire=allowed?1+j:1;
  // Stop can autoacquire at native reach outside the discrete attack-action radius.
  bool accessible=allowed||(near==j && g<.01);
  if(style==0&&accessible)return fire;
  if(u.cd<=6 && accessible && (g<.5 || (u.k==1&&g<1.2)))return fire;
  bool slide=style>0 && u.cd>5 && (closest<1.7 || (style==3 && closest<3.));
  double best=-1e9;int order=1;
  for(int k=1;k<=5;k++){
    if(mask&&!mask[11*i+k])continue;
    double delta=SPEED[u.k]*8.;
    double x=u.x+delta*dx(k),y=u.y+delta*dy(k);
    if(x<.55||y<.55||x>31.45||y>31.45)continue;
    double own=gap(u,v,x,y),risk=1e9;
    for(int l=5;l<10;l++)if(alive(b[l]))
      risk=std::min(risk,std::hypot(x-b[l].x,y-b[l].y)-RANGE[b[l].k]-RAD[b[l].k]-RAD[u.k]);
    double edge=std::min({x,y,32.-x,32.-y});
    double score=slide ? .96*std::min(3.8,risk)-.22*std::max(0.,own-1.4)+.17*std::min(4.,edge) :
                        -std::max(-.25,own)+.06*std::min(3.,risk);
    if(slide&&style==2)score-=.5*std::max(0.,own-.75);
    if(slide&&style==3)score+=.2*std::min(8.,edge);
    for(int l=0;l<5;l++)if(i!=l&&alive(b[l])){
      double d=std::hypot(x-b[l].x,y-b[l].y);
      score-=.4*std::max(0.,RAD[u.k]+RAD[b[l].k]+.1-d);
    }
    if(k==1)score+=.025;
    if(score>best){best=score;order=k;}
  }
  if(!slide && accessible && (g<.15 || u.k==1))return fire;
  return order;
}
double eval(const Board& b){
  int own=0,enemy=0;double v=0;
  for(int i=0;i<N;i++)if(alive(b[i])){
    own+=i<5;enemy+=i>=5;double strength=.65*hp(b[i])+(b[i].k==3?55.:b[i].k==2?37.:24.);
    v+=(i<5?strength:-strength);
  }
  return v+(own&&!enemy?225.:!own&&enemy?-225.:0.);
}
double rollout(const Board& start,const Plan& firstPlan,const Plan& styles,int focus,int sample,const int* follows,int horizon){
  Board b=start;std::array<int,N> locked;locked.fill(-1);
  for(int i=5;i<N;i++)if(alive(b[i])){
    int obs=follows[i-5];
    locked[i]=(sample==0&&obs>=0&&alive(b[obs]))?obs:nearest(b,i);
    b[i].cd=std::max(0.,b[i].cd+(sample==0?-2.:5.));
  }
  double packets[3][N]={};Plan act=firstPlan;double ev=0;
  for(int t=0;t<horizon;t+=4){
    if(t%8==0 && t>0)for(int i=0;i<5;i++)if(alive(b[i]))act[i]=choose(b,i,focus,styles[i],nullptr);
    Board next=b;int tick=t/4;
    for(int i=0;i<N;i++){if(!alive(b[i]))continue;const U&u=b[i];U&v=next[i];v.cd=std::max(0.,u.cd-4);
      int cmd=i<5?act[i]:-1;
      if(i<5 && cmd>=2&&cmd<=5){
        v.x=std::clamp(v.x+dx(cmd)*4*SPEED[u.k],.5,31.5);
        v.y=std::clamp(v.y+dy(cmd)*4*SPEED[u.k],.5,31.5);continue;
      }
      int j;
      if(i<5)j=cmd>=6?cmd-1:nearest(b,i);
      else{
        if(sample==1 && t%16==0)locked[i]=nearest(b,i);
        j=locked[i];}
      if(j<0||!alive(b[j]))j=nearest(b,i);
      if(j<0)continue;
      double g=gap(u,b[j]);
      if(g>.04){
        if(cmd==1)continue;
        double d=std::hypot(b[j].x-u.x,b[j].y-u.y);
        double ratio=std::min(g,4*SPEED[u.k])/std::max(.01,d);
        v.x+=ratio*(b[j].x-u.x);v.y+=ratio*(b[j].y-u.y);
      }else if(v.cd<=0){
        double* hit=packets[(tick+(u.k==1?0:sample+1))%3];
        hit[j]+=vol(u,b[j]);v.cd=CD[u.k];
        if(u.k==3)for(int k=foe(i);k<foe(i)+5;k++)if(k!=j&&alive(b[k])&&std::hypot(b[k].x-b[j].x,b[k].y-b[j].y)<1.4)hit[k]+=.86*vol(u,b[k]);
      }
    }
    int living[2]={};for(int i=0;i<N;i++)if(alive(next[i])){
      U&v=next[i];double d=packets[tick%3][i];v.quiet+=4;
      if(d>.01){v.quiet=0.;double blocked=std::min(v.s,d);v.s-=blocked;v.h=std::max(0.,v.h-(d-blocked));}
      else if(v.quiet>160.)v.s=std::min(SHIELD[v.k],v.s+.5);
      living[i>=5]+=alive(v);
    }
    std::fill_n(packets[tick%3],N,0.);
    for(int i=0;i<N;i++)if(alive(next[i]))for(int j=i+1;j<N;j++)if(alive(next[j])){
      U&a=next[i];U&c=next[j];double x=a.x-c.x,y=a.y-c.y,d=std::hypot(x,y);
      double width=RAD[a.k]+RAD[c.k];
      if(d<.005||d>=width)continue;
      double k=.46*(width-d)/d;a.x+=x*k;a.y+=y*k;c.x-=x*k;c.y-=y*k;
    }
    b=next;
    if(t==28)ev=eval(b);
    if(!living[0]||!living[1])break;
  }
  return .92*eval(b)+.08*ev;
}
}
extern "C" void select_protoss(const double*raw,const int*mask,const int*orig,const int*follows,int mode,int*orders,double*gain){
  Board b={};Plan base,chosen;
  std::copy_n(orig,5,base.begin());chosen=base;
  int allies=0,enemies=0,actors[2];
  for(int i=0;i<10;i++){
    const double*d=raw+7*i;b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5],0.};
    if(alive(b[i])){if(i<5){if(allies<2)actors[allies]=i;allies++;}else enemies++;}
  }
  *gain=0.;std::copy_n(orig,5,orders);
  if(!allies||allies>2||!enemies||enemies>2)return;
  double best=-1e9,bestWithBase=-1e9;
  int horizon=mode==21?144:96;
  for(int focus=5;focus<10;focus++)if(alive(b[focus])){
    for(int s=0;s<4;s++)for(int t=0;t<(allies==2?4:1);t++){
      Plan styles={};styles[actors[0]]=s;if(allies==2)styles[actors[1]]=t;
      Plan p=base;
      for(int i=0;i<5;i++)if(alive(b[i]))p[i]=choose(b,i,focus,styles[i],mask);
      auto score=[&](const Plan&plan){
        double a=rollout(b,plan,styles,focus,0,follows,horizon),c=rollout(b,plan,styles,focus,1,follows,horizon);
        return .40*(a+c)+.20*std::min(a,c);
      };
      double reference=score(base);
      bestWithBase=std::max(bestWithBase,reference);
      double val=p==base?reference:score(p);
      if(val>best){chosen=p;best=val;}
    }
  }
  if(best>bestWithBase+(mode==21?4.5:3.5)){
    std::copy_n(chosen.begin(),5,orders);*gain=best-bestWithBase;
  }
}

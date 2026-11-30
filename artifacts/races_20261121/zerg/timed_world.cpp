// Small public-observation Zerg combat forecast. SC2 alone determines experiment outcomes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
using std::min;using std::max;
struct U {double x,y,hp,cd; int kind;};
const double rngs[]={0,1.0,5.9,1.1}, speeds[]={0,.1845,.1406,.1562}, dmg[]={0,5,12,20}, duration[]={0,12.,14.,1.},maxhp[]={1,35,90,30};
struct World { U unit[10]; int initial[5];};
static double gap(const U &a,const U &b){return std::hypot(a.x-b.x,a.y-b.y);}
static void move(U &u,double x,double y,double step){
 double dx=x-u.x,dy=y-u.y,n=std::hypot(dx,dy);
 if(n>.01){u.x+=dx*min(1.,step/n);u.y+=dy*min(1.,step/n);}
}
static int choose(const World &w,int i,int future){int a=i<5?5:0;double best=1e9;int id=-1;const U &u=w.unit[i];
 for(int j=a;j<a+5;j++){auto &v=w.unit[j];if(v.hp<=0)continue;
  double d=gap(u,v);double score=d; if(i<5){
   if(u.kind==3){int nearby=0;for(int k=a;k<a+5;k++)nearby+=w.unit[k].hp>0&&gap(v,w.unit[k])<2.2;score-=1.8*nearby;}
   else{score=.8*d+.06*v.hp-(v.kind==3&&u.kind==2?3.2:0);
    if(future==1){for(int k=0;k<5;k++)if(w.unit[k].hp>0&&gap(w.unit[k],v)<rngs[w.unit[k].kind]+.4)score-=.6;}}
  }
  if(score<best){best=score;id=j;}
 }return id;
}
static double value(const World &w){double score=0.;for(int i=0;i<10;i++){auto &u=w.unit[i];if(u.hp<=0)continue;
 double worth=.63*u.hp+ (u.kind==3?31.:u.kind==2?36.:17.) +.16*std::sqrt(u.hp/maxhp[u.kind])*maxhp[u.kind];
 score+=(i<5?1.:-1.)*worth;
 }return score;}
static double sim(const World&start,const int*orders,int horizon,int sample){
 World w=start;double early=0.;int enemy_t[5];for(int j=0;j<5;j++){enemy_t[j]=sample==0?w.initial[j]:-1;if(w.unit[j+5].hp>0)w.unit[j+5].cd=std::clamp(w.unit[j+5].cd+(sample==0?-2.5:2.5),0.,14.);}
 int tar[10];int nd=horizon*4;
 for(int t=0;t<nd;t++){
  if(t%4==0){for(int i=0;i<10;i++){if(w.unit[i].hp<=0){tar[i]=-1;continue;}
   if(i>=5){int &tg=enemy_t[i-5];if(tg<0||w.unit[tg].hp<=0)tg=choose(w,i,0);tar[i]=tg;}
   else tar[i]=choose(w,i,1);
  }}
  double harm[10]={0};bool boom[10]={};World next=w;
  for(int i=0;i<10;i++){
    auto &u=w.unit[i];if(u.hp<=0)continue;auto &n=next.unit[i];n.cd=max(0.,u.cd-2);
    int a=(i<5 && t<4)?orders[i]:-1;
    if(a>=2&&a<=5){n.x+=(a==4?1.:a==5?-1.:0.)*2*speeds[u.kind];n.y+=(a==2?1.:a==3?-1.:0.)*2*speeds[u.kind];continue;}
    int j=(a>=6?5+a-6:tar[i]);if(j<0||w.unit[j].hp<=0)j=choose(w,i,sample);
    if(j<0)continue;auto &v=w.unit[j];double d=gap(u,v);
    if(d<=rngs[u.kind]+.02){
        if(n.cd<=0){if(u.kind==3)boom[i]=true;else harm[j]+=dmg[u.kind];n.cd=duration[u.kind];}
    }else if(a!=1 || d<=(u.kind==2?6.5:4)){
        move(n,v.x,v.y,2*speeds[u.kind]);}
  }
  for(int i=0;i<10;i++)if(w.unit[i].hp>0&&w.unit[i].kind==3&&harm[i]>=w.unit[i].hp)boom[i]=true;
  for(int pass=0;pass<2;pass++){
   for(int i=0;i<10;i++)if(boom[i]&&next.unit[i].hp>0){next.unit[i].hp=0;
    int j0=i<5?5:0;for(int j=j0;j<j0+5;j++)if(w.unit[j].hp>0&&gap(w.unit[i],w.unit[j])<=2.15)harm[j]+=w.unit[j].kind==3?20:35;
   }
   for(int i=0;i<10;i++)if(w.unit[i].kind==3&&harm[i]>=w.unit[i].hp)boom[i]=true;
  }
  for(int i=0;i<10;i++)if(next.unit[i].hp>0){next.unit[i].hp-=harm[i];
      next.unit[i].x=std::clamp(next.unit[i].x,.5,31.5);next.unit[i].y=std::clamp(next.unit[i].y,.5,31.5);}
  for(int i=0;i<10;i++)if(next.unit[i].hp>0)for(int j=i+1;j<10;j++)if(next.unit[j].hp>0){
   double r=(next.unit[i].kind==2?.5:.375)+(next.unit[j].kind==2?.5:.375);
   auto &a=next.unit[i],&b=next.unit[j];double dx=a.x-b.x,dy=a.y-b.y,d=std::hypot(dx,dy);
   if(d<r&&d>.002){double s=(r-d)*.5/d;a.x+=dx*s;a.y+=dy*s;b.x-=dx*s;b.y-=dy*s;}}
  w=next;if(t==7)early=value(w)-value(start);
 }
 return .75*(value(w)-value(start))+.25*early;
}
extern "C" void select_orders_learned(const double*raw,const int*mask,const int*base,const int*targets,int*ret,double*gain,int horizon,int moves,int samples,double threshold,int force){
 World w={};for(int i=0;i<10;i++){w.unit[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};}
 for(int j=0;j<5;j++)w.initial[j]=targets[j];std::copy(base,base+5,ret);
 auto score=[&](int*a){double x=0;for(int i=0;i<samples;i++)x+=sim(w,a,horizon,i);return x/samples;};
 double old=score(ret),s0=old;
 for(int p=0;p<moves;p++){
  double best=old+threshold;int aa=-1,bb=-1;
  for(int i=0;i<5;i++)if(w.unit[i].hp>0){
   int current=ret[i];for(int a=1;a<11;a++){if(a==current||!mask[i*11+a]||(force==1&&a>=2&&a<=5)||(force==2&&w.unit[i].kind==3))continue;
    ret[i]=a;double val=score(ret);if(val>best){best=val;aa=i;bb=a;}
   }ret[i]=current;
  }
  if(aa<0)break;ret[aa]=bb;old=best;
 }*gain=old-s0;
}

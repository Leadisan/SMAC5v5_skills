// Beam search for the public projected chase path of one unit. Never queries simulated opponent commands.
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
struct U{double x,y;int k;};struct S{U me;std::array<U,5> enemy;double val;int first,last;};
static double dd(U a,U b){return std::hypot(a.x-b.x,a.y-b.y);}
static U go(U f,U to,double step){double d=dd(f,to);if(d>.001){f.x+=(to.x-f.x)*std::min(1.,step/d);f.y+=(to.y-f.y)*std::min(1.,step/d);}return f;}
static double v[]={0,1.474,1.125,1.25},reach[]={0,1.05,5.85,1.075},dps[]={0,3.3,6.9,23};
extern "C" int plan_lure(const double*raw,const int*legal,const double*cred,int horizon,int width,double cover){
 U me{raw[0],raw[1],int(raw[2])};S root={};root.me=me;U friends[5]{};int en=0,al=0;
 for(int i=0;i<5;i++){if(raw[5+3*i+2]>0)root.enemy[en++]={raw[5+i*3],raw[6+i*3],int(raw[7+i*3])};
 if(raw[23+3*i+2]>0)friends[al++]={raw[23+i*3],raw[24+i*3],int(raw[25+i*3])};}
 std::vector<S> beam={root},next;next.reserve(width*5);
 for(int t=0;t<horizon;t++){next.clear();for(auto &s:beam)for(int a=2;a<=5;a++){
  if(t==0&&!legal[a])continue;S n=s;auto &u=n.me;u.x+=(a==4?1:a==5?-1:0)*v[u.k];u.y+=(a==2?1:a==3?-1:0)*v[u.k];
  if(std::min({u.x,32-u.x,u.y,32-u.y})<.85)continue;
  double harm=0.,fire=0.,h=-100.,support=40.;
  for(int j=0;j<al;j++){double d=dd(u,friends[j]);support=std::min(support,d);if(d<1.05){n.val-=.85;if(d<.65)n.val-=2.;}}
  for(int j=0;j<en;j++){
   U e=s.enemy[j];double initial=dd(s.me,e),after=dd(u,e);double r=reach[e.k];
   double pace=v[e.k];bool attacking=after<r+.1;
   if(!attacking)n.enemy[j]=go(e,u,pace);
   double d=dd(n.enemy[j],u)-r;
   double incoming=(d<.05?1.:d<1?(.9-.60*d):.25*std::max(0.,2.8-d)/1.8)*cred[j];
   harm+=incoming*dps[e.k];double close=60;for(int l=0;l<al;l++)close=std::min(close,dd(n.enemy[j],friends[l])-reach[friends[l].k]);
   fire+=cred[j]*std::clamp(1.-close/5.,0.,1.);h=std::max(h,-d);
  }
  double advance=-.14*std::max(0.,support-7.)+.19*std::min({u.x,32-u.x,u.y,32-u.y,4.});
  n.val+=(1.-.037*t)*(-harm+cover*fire+advance)+.12*(s.last==a);
  n.first=t==0?a:s.first;n.last=a;next.push_back(n);
 }if(next.empty())break;
 std::stable_sort(next.begin(),next.end(),[](auto &a,auto &b){return a.val>b.val;});
 // Protect route diversity; a single opening keeps the action that actually starts a safe path.
 beam.clear();int quota[6]={};for(auto &n:next){if(quota[n.first]>=width/3)continue;quota[n.first]++;beam.push_back(n);if(beam.size()>=width)break;}
 }
 return beam.empty()?1:beam.front().first;
}

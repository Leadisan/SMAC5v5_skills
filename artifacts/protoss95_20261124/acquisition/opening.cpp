#include "../skills/combat.cpp"
// The computer's first target is often set several native loops after our first order.
// Predict that short movement window separately from later exchanges.
namespace {
using Locks=std::array<int,5>;
Locks acquisition(const Board &b, const Plan &p, int loops){
    Board g=b;
    for(int i=0;i<5;++i){
        auto &u=g[i];if(!u.alive())continue;
        int c=p[i];
        if(c>=2&&c<=5){
            u.x+=loops*speed[u.type]*((c==4)-(c==5));u.y+=loops*speed[u.type]*((c==2)-(c==3));
        }else if(c>=6 && b[c-1].alive() && gap(b[i],b[c-1])>0.)
            approach(u,b[c-1],std::min(loops*speed[u.type],gap(b[i],b[c-1])));
    }
    separate(g);Locks result;result.fill(-1);
    for(int j=5;j<10;++j)if(g[j].alive())result[j-5]=target(g,j,true,0);
    return result;
}
double collision_price(const Board& b,const Plan &p){
    double price=0;
    for(int i=0;i<5;i++)if(b[i].alive() && p[i]>=2 && p[i]<=5){
        Unit q=b[i];q.x+=1.1*((p[i]==4)-(p[i]==5));q.y+=1.1*((p[i]==2)-(p[i]==3));
        for(int j=0;j<5;j++)if(j!=i&&b[j].alive())
            price+=std::max(0.,radius[b[i].type]+radius[b[j].type]-distance(q,b[j]));
    }
    return price;
}
}
extern "C" void pick_open(const double* raw,const int* legal,const int* initial,int mode,int* output,int* predicted,double* delta){
    Board b;Plan standard;std::copy_n(initial,5,standard.begin());
    for(int i=0;i<10;++i){auto v=raw+i*7;b[i]={v[0],v[1],v[2],v[3],v[4],(int)v[5]};}
    auto early=acquisition(b,standard,3),late=acquisition(b,standard,6);Plan best=standard;
    auto estimated=[&](const Plan&p,Locks a,Locks c){
        return .5*(projected(b,p,a.data(),48,0)+projected(b,p,c.data(),56,0));
    };
    double base=estimated(standard,early,late),score=base;
    auto consider=[&](const Plan&p,int changed){
        auto e=acquisition(b,p,3),l=acquisition(b,p,6);
        bool shifts=false,stable=false;
        for(int j=0;j<5;j++)if(l[j]!=late[j]||e[j]!=early[j]){
            shifts=true;
            if(l[j]==e[j] && early[j]==late[j] && l[j]!=late[j])stable=true;
        }
        if(!shifts||(mode==2&&!stable))return;
        double val=estimated(p,mode==1?early:e,mode==1?late:l)-3.*changed-2.*collision_price(b,p);
        if(val>score){score=val;best=p;}
    };
    for(int i=0;i<5;i++)for(int a=1;a<=5;a++){
        if(!legal[11*i+a]||a==standard[i])continue;
        Plan p=standard;p[i]=a;consider(p,1);
        for(int j=i+1;j<5;j++)for(int c=1;c<=5;c++)if(legal[11*j+c]&&c!=standard[j]){
            Plan q=p;q[j]=c;consider(q,2);
        }
    }
    if(score-base<7.){score=base;best=standard;}
    auto locks=acquisition(b,best,6);std::copy(locks.begin(),locks.end(),predicted);
    std::copy(best.begin(),best.end(),output);*delta=score-base;
}

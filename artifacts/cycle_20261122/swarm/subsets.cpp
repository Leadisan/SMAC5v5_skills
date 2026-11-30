// Compare the actors within one feasible joint plan. Both alternatives continue
// under the same target and movement roles after the differing decision.
#include "joint.cpp"
extern "C" void refine_orders(const double*raw,const int*track,const int*base,const int*joint,
                              int horizon,int focus,int max_changes,double margin,int*result,double*summary){
    World w{};for(int i=0;i<10;i++)w[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
    Orders original{},best{};
    for(int i=0;i<5;i++)original[i]=base[i];
    best=original;
    Plan plan{focus<0?-1:5+focus,-1,1};
    auto score=[&](const Orders&a,int sample){return rollout(w,plan,track,sample,horizon,a);};
    double before[2]={score(original,0),score(original,1)},best_gain=margin;
    int available=0,winner=0;
    for(int i=0;i<5;i++)if(base[i]!=joint[i])available|=1<<i;
    for(int m=available;m>0;m=(m-1)&available){
        int n=__builtin_popcount(static_cast<unsigned>(m));
        if(n>max_changes)continue;
        Orders a=original;
        for(int i=0;i<5;i++)if(m&(1<<i))a[i]=joint[i];
        double x=score(a,0)-before[0],y=score(a,1)-before[1];
        double gain=.72*min(x,y)+.28*max(x,y)-.65*(n-1);
        if(gain>best_gain){best_gain=gain;best=a;winner=m;}
    }
    for(int i=0;i<5;i++)result[i]=best[i];summary[0]=best_gain;summary[1]=winner;
}

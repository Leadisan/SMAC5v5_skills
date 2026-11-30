// Additional paired-action and opponent-robust hypotheses built on the frozen transition model.
#define select_protoss baseline_selector
#include "combat.cpp"
#undef select_protoss
extern "C" void select_protoss(const double* raw,const int* mask,const int* orig,const int* follows,
                              int mode,int* out,double* improvement) {
    Board world;Plan original;std::copy_n(orig,5,original.begin());
    for(int i=0;i<10;i++){
        const double *r=raw+7*i;world[i]={r[0],r[1],r[2],r[3],r[4],static_cast<int>(r[5])};
    }
    int horizon=mode==3?56:mode==4?32:40;
    const double threshold=mode==3?14:mode==4?5:12;
    double baseline[2];
    for(int s=0;s<2;s++)baseline[s]=projected(world,original,follows,horizon,s);
    auto score=[&](const Plan& branch) {
        double v[2];
        for(int s=0;s<2;s++)v[s]=projected(world,branch,follows,horizon,s)-baseline[s];
        return mode==4?std::min(v[0],v[1]):.27*std::min(v[0],v[1])+.73*.5*(v[0]+v[1]);
    };
    Plan first=original;
    double best=threshold;
    int best_act[5];std::copy_n(orig,5,best_act);
    for(int i=0;i<5;i++) {
        if(!world[i].alive())continue;
        double best_individual=0.;
        for(int cmd=1;cmd<11;cmd++) {
            if(!mask[11*i+cmd]||cmd==orig[i])continue;
            if(world[i].type==1 && orig[i]>=6 && cmd<6 && gap(world[i],world[orig[i]-1])<.05)continue;
            Plan proposal=original;proposal[i]=cmd;
            double v=score(proposal);
            if(v>best_individual){best_individual=v;best_act[i]=cmd;}
            if(v>best){best=v;first=proposal;}
        }
    }
    if(mode==5) {
        for(int i=0;i<5;i++)for(int j=i+1;j<5;j++){
            if(best_act[i]==orig[i]||best_act[j]==orig[j])continue;
            Plan proposal=original;proposal[i]=best_act[i];proposal[j]=best_act[j];
            double v=score(proposal)-2.5;
            if(v>best){best=v;first=proposal;}
        }
    }
    for(int j=5;j<10;j++) {
        if(!world[j].alive())continue;
        Plan proposal=original; int changes=0;
        for(int i=0;i<5;i++) {
            if(!world[i].alive()||!mask[i*11+j+1]||gap(world[i],world[j])>.1)continue;
            if(world[i].cd>12)continue;
            changes+=proposal[i]!=j+1;proposal[i]=j+1;
        }
        if(!changes)continue;
        double v=score(proposal)-1.75*changes;
        if(v>best){best=v;first=proposal;}
    }
    std::copy_n(first.begin(),5,out);
    *improvement=first==original?0.:best;
}

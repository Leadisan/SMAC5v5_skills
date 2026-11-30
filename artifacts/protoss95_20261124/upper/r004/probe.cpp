#include "../../skills/contact_physics.cpp"
// Difference with the coefficient toggled isolates the expected end-position margin
// under the same two pursuit scenarios, for exactly the submitted five commands.
extern "C" double plan_margin(const double* raw,const int* acts,const int* follows,const int* recovered){
    Board b; Plan p;std::copy_n(acts,5,p.begin());std::copy_n(recovered,5,recovering);
    for(int i=0;i<10;++i){auto d=raw+7*i;b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5]};}
    double margin=0.;
    for(int particle=0;particle<2;++particle){
        decision_mode=6;double zero=projected(b,p,follows,32,particle);
        decision_mode=9;double enhanced=projected(b,p,follows,32,particle);
        margin+=.5*(enhanced-zero)/6.041;
    }
    return margin;
}

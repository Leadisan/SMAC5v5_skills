#include "contact_physics.cpp"
#include "successor_features.inc"
extern "C" void joint_features(const double* raw,const int* masks,const int* previous,float* out) {
    Board b;
    for(int i=0;i<n;i++){const auto *p=raw+7*i;b[i]={p[0],p[1],p[2],p[3],p[4],(int)p[5]};}
    for(int i=0;i<5;i++)if(b[i].alive()){
        for(int cmd=1;cmd<11;cmd++)if(masks[i*11+cmd]){
            double x[successor_width];successor_features(b,i,cmd,previous[i],x);
            for(int j=0;j<successor_width;j++)out[(11*i+cmd)*successor_width+j]=x[j];
        }
    }
}

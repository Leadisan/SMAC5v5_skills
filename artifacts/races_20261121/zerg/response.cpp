// Public descriptors for counterfactual action learning. SC2 supplies the target labels offline.
#include "lookahead.cpp"
extern "C" void alternatives(const double *raw, const int *actions, double *values){
 World w={};
 for(int i=0;i<10;i++) w.unit[i]={raw[5*i],raw[5*i+1],raw[5*i+2],raw[5*i+3],int(raw[5*i+4])};
 for(int j=0;j<5;j++)w.initial[j]=-1;
 for(int k=0;k<4;k++)for(int mode=0;mode<2;mode++)values[k*2+mode]=sim(w,actions,2+2*k,mode);
}

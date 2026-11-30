#include "contact_physics.cpp"
#include <utility>

extern "C" void paired_forecast(const double*raw, const int* orders, const int* follow, double* out) {
    Board b;
    Plan plan;
    std::copy_n(orders,5,plan.begin());
    for(int i=0;i<n;i++) {
        const auto *d=raw+7*i;
        b[i]={d[0],d[1],d[2],d[3],d[4],(int)d[5]};
    }
    for(int duration : {8,16,32}) {
        for(int particle=0;particle<2;particle++) {
            for(int mode : {6,9}) {
                decision_mode=mode;
                *out++=projected(b,plan,follow,duration,particle);
            }
        }
    }
}

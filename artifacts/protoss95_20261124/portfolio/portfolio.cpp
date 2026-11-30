#include "../skills/combat.cpp"
// Search assignments of persistent unit scripts and simulate the same subsequent decisions.
namespace {
using Scripts=std::array<int,5>;
struct Forecast {Board board;std::array<int,5> follow;};
double command_range(const Unit &u){return u.type==1?2.:reach[u.type];}
bool available(const Board& b,int a,int cmd,const int*mask){
    if(mask)return mask[a*11+cmd]!=0;
    if(cmd<2)return true;const auto &u=b[a];
    if(cmd<6){
        double x=u.x+2*((cmd==4)-(cmd==5)),y=u.y+2*((cmd==2)-(cmd==3));
        return x>=.5&&x<=31.5&&y>=.5&&y<=31.5;
    }
    return b[cmd-1].alive() && distance(u,b[cmd-1])<=command_range(u)+.001;
}
int pick(const Board& b,int a,int role,const int* locks,const double* reserve){
    const auto &u=b[a];double best=-1.e9;int result=-1;
    for(int j=5;j<10;j++){
        const auto &v=b[j];if(!v.alive())continue;
        double g=gap(u,v), ally_fire=0,under=0;
        for(int k=0;k<5;k++)if(b[k].alive()){
            double ready=std::max(0.,1.-std::max(0.,gap(b[k],v))/4.);
            ally_fire+=ready*volley(b[k],v)/(1.+.035*b[k].cd);
            if(locks[j-5]==k)under=std::max(0.,1.-std::max(0.,gap(v,b[k]))/4.);
        }
        double rem=v.total()-reserve[j-5];
        double priority=1.45*ally_fire/std::max(14.,rem)+.18*volley(u,v)-1.5*std::max(0.,g)-.14*distance(u,v);
        priority+=under+(v.type==3?1.15:0.);
        if(role==1)priority+=2.1*volley(v,u)/std::max(12.,rem)+.35*(v.type==3);
        if(role==4&&locks[j-5]>=0){
            const auto& victim=b[locks[j-5]];priority+=std::min(2.,42./std::max(10.,victim.total()))*under;
        }
        if(role==5)priority-=.75*std::max(0.,g);
        if(rem<1)priority-=4.;
        if(priority>best){best=priority;result=j;}
    }
    return result;
}
int script(const Board& b,int a,int role,int j,const int* follows,const int* mask){
    const Unit &u=b[a],&v=b[j];int hit=1+j;bool legal=available(b,a,hit,mask),in=gap(u,v)<=.04;
    int nearest=-1;double mind=1.e6;
    for(int k=5;k<10;k++)if(b[k].alive()&&gap(u,b[k])<.04&&distance(u,b[k])<mind){nearest=k;mind=distance(u,b[k]);}
    bool can=legal||(nearest==j&&in);int shoot=legal?hit:1;
    double danger=0;int aimed=0;
    for(int k=5;k<10;k++)if(b[k].alive()&&follows[k-5]==a){
        ++aimed;danger+=std::clamp(1.-std::max(0.,gap(b[k],u))/4.,0.,1.)*volley(b[k],u);
    }
    bool fragile=danger>.19*u.total();
    if(can&&u.cd<7.&&!(role==3&&aimed>=2&&fragile&&u.type==2&&v.total()>volley(u,v)))return shoot;
    if((role==0||role==1||role==4)&&can)return shoot;
    if(role==5&&can&&u.cd<=10)return shoot;
    if(u.type==1&&legal&&!(role==3&&fragile))return hit;
    auto positional=[&](const Unit& q){
        double g=gap(q,v), score=-std::max(0.,g)-.08*std::max(0.,distance(q,v));
        double incoming=0,minp=32.,support=0;
        for(int k=5;k<10;k++)if(b[k].alive()&&follows[k-5]==a){
            double m=gap(b[k],q);minp=std::min(m,minp);
            incoming+=volley(b[k],q)*std::clamp(1.-(m+1.)/4.,0.,1.);
            int covering=0;
            for(int other=0;other<5;other++)if(other!=a&&b[other].alive()&&gap(b[other],b[k])<1.7)covering++;
            support+=std::min(2,covering);
        }
        if(role==2||role==3||role==5){
            double cost=role==3?.47:(role==2?.28:.13);
            score-=cost*incoming;
            if(aimed && u.type==2 && (role==2||role==3))score+=.53*std::clamp(minp,-4.,4.);
            double edge=std::min({q.x,q.y,32-q.x,32-q.y});
            score+=.08*std::min(4.,edge);
            if(role==3&&aimed){
                double nearest_friend=30.;
                for(int o=0;o<5;o++)if(o!=a&&b[o].alive())nearest_friend=std::min(nearest_friend,distance(q,b[o]));
                score-=.15*std::max(0.,nearest_friend-4.);
            }
        }
        // Avoid occupying a neighbour's collision disc or offering a second target to a sweeping beam.
        for(int o=0;o<5;o++)if(o!=a&&b[o].alive()){
            double d=distance(q,b[o]);score-=1.4*std::max(0.,radius[q.type]+radius[b[o].type]+.18-d);
            if(role==5 && b[j].type==3)score-=.5*std::max(0.,2.5-d);
        }
        return score;
    };
    int best=can?shoot:1;double z=positional(u)+(can?.12:0.);
    for(int m=2;m<=5;m++)if(available(b,a,m,mask)){
        auto q=u;double travel=8*speed[u.type];q.x+=travel*((m==4)-(m==5));q.y+=travel*((m==2)-(m==3));
        double es=positional(q);if(es>z+.035){z=es;best=m;}
    }
    return best;
}
Plan commands(const Board &b,const Scripts& roles,const int* lock,const int* mask){
    Plan cmd{};double reserve[5]{};std::array<int,5> order={0,1,2,3,4};
    std::stable_sort(order.begin(),order.end(),[&](int a,int c){return b[a].cd<b[c].cd;});
    for(int i:order){
        if(!b[i].alive())continue;int j=pick(b,i,roles[i],lock,reserve);
        if(j<0){cmd[i]=1;continue;}
        cmd[i]=script(b,i,roles[i],j,lock,mask);
        if(cmd[i]>=6&&gap(b[i],b[cmd[i]-1])<.08&&b[i].cd<=8)reserve[cmd[i]-6]+=.82*volley(b[i],b[cmd[i]-1]);
    }
    return cmd;
}
double potential(const Board& b){
    double z=0;int nside[2]={};
    for(int i=0;i<10;i++)if(b[i].alive()){
        const auto& u=b[i];int side=i/5;nside[side]++;
        double unit=.63*u.total()+fighter[u.type]*(.7+.8*std::sqrt(u.total()/charge[u.type]));
        z+=(side?-unit:unit);
    }
    if(!nside[0]||!nside[1])z+=((nside[0]>0)-(nside[1]>0))*120;
    return z;
}
double rollout(const Board& init,const Scripts &roles,const int* follows,const Plan *first,int horizon,int particle,const int* mask){
    auto b=init;std::array<int,5> locks;std::copy_n(follows,5,locks.begin());double total=0;Plan act{};
    for(int j=5;j<10;j++)if(b[j].alive()){
        b[j].cd=std::max(0.,b[j].cd+(particle?3.:-2.));
        if(locks[j-5]<0||!b[locks[j-5]].alive())locks[j-5]=target(b,j,true,0);
    }
    double pending[10]={},pulse[10]={};
    for(int step=0;step<horizon;step+=4){
        if(step%8==0){
            for(int j=5;j<10;j++)if(b[j].alive()&&(locks[j-5]<0||!b[locks[j-5]].alive()))locks[j-5]=target(b,j,true,0);
            act=step==0&&first?*first:commands(b,roles,locks.data(),step==0?mask:nullptr);
        }
        Board next=b;double damage[n]={};
        for(int i=0;i<10;i++){
            auto& u=b[i];auto& w=next[i];if(!u.alive())continue;w.cd=std::max(0.,u.cd-4.);
            int action=i<5?act[i]:-1,j=-1;
            if(action>=2&&action<=5){w.x+=4*speed[u.type]*((action==4)-(action==5));w.y+=4*speed[u.type]*((action==2)-(action==3));continue;}
            if(i>=5)j=locks[i-5];
            else if(action>=6&&b[action-1].alive())j=action-1;
            else {
                double distance_best=1.e5;
                for(int k=5;k<10;k++)if(b[k].alive()&&gap(u,b[k])<=.05&&distance(u,b[k])<distance_best){distance_best=distance(u,b[k]);j=k;}
            }
            if(j<0||!b[j].alive())continue;
            double g=gap(u,b[j]);
            if(g>.05){if(action!=1)approach(w,b[j],std::min(g,4*speed[u.type]));continue;}
            if(w.cd>0)continue;w.cd=cooldown[u.type];auto& at=b[j];
            double *arrival=u.type==1?damage:pulse;
            arrival[j]+=volley(u,at);
            if(u.type==3){
                double ds=std::max(.01,distance(u,at)), ax=(at.x-u.x)/ds,ay=(at.y-u.y)/ds;
                for(int k=teamstart(j);k<teamstart(j)+5;k++)if(k!=j&&b[k].alive()){
                    double dx=b[k].x-at.x,dy=b[k].y-at.y;
                    if(std::abs(dx*ax+dy*ay)<.65+radius[b[k].type]&&std::abs(dy*ax-dx*ay)<1.25+radius[b[k].type])
                        arrival[k]+=.80*volley(u,b[k]);
                }
            }
        }
        for(int i=0;i<10;i++){if(next[i].alive())apply_damage(next[i],damage[i]+pending[i]);pending[i]=pulse[i];pulse[i]=0.;}
        separate(next);b=next;
        if(step+4==32||step+4==64)total+=.12*potential(b);
    }
    for(int i=0;i<10;i++)if(b[i].alive())apply_damage(b[i],.8*pending[i]);
    return total+.76*potential(b);
}
}
extern "C" void select_scripts(const double* raw,const int* mask,const int* old,const int* follow,int mode,int* output,int* assignments,double* gain){
    Board b;Plan orig;std::copy_n(old,5,orig.begin());for(int i=0;i<10;i++){auto v=raw+7*i;b[i]={v[0],v[1],v[2],v[3],v[4],(int)v[5]};}
    Scripts roles;for(int i=0;i<5;i++)roles[i]=(b[i].type==2?2:0);
    int horizon=mode==2?64:96;
    double best=rollout(b,roles,follow,nullptr,horizon,0,mask);
    for(int i=0;i<5;i++)if(b[i].alive()){
        int keep=roles[i];
        for(int r=0;r<6;r++)if(r!=keep){
            roles[i]=r;double z=rollout(b,roles,follow,nullptr,horizon,0,mask);if(z>best+.8){best=z;keep=r;}
        }
        roles[i]=keep;
    }
    auto desired=commands(b,roles,follow,mask);Plan optimal=orig;
    auto compare=[&](const Plan& p){return .6*rollout(b,roles,follow,&p,horizon,0,mask)+.4*rollout(b,roles,follow,&p,horizon,1,mask);};
    double base=compare(orig),high=base;
    auto offer=[&](const Plan& p){double price=0;for(int i=0;i<5;i++)price+=p[i]!=orig[i]?1.5:0.;double z=compare(p)-price;if(z>high){high=z;optimal=p;}};
    offer(desired);
    if(mode!=1){for(int i=0;i<5;i++)if(orig[i]!=desired[i]){Plan p=orig;p[i]=desired[i];offer(p);
         for(int k=0;k<i;k++)if(orig[k]!=desired[k]){p[k]=desired[k];offer(p);p[k]=orig[k];}}}
    if(high<base+(mode==1?13.:10.)){optimal=orig;high=base;}
    std::copy(optimal.begin(),optimal.end(),output);std::copy(roles.begin(),roles.end(),assignments);*gain=high-base;
}

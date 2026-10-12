#include "inputhub/analysis/leap.hpp"
#include <numbers>
#include <stdexcept>

namespace inputhub::analysis {
LeapAnalyzer::LeapAnalyzer(LeapConfig c):config_(c){
    if(c.minimum.x>=c.maximum.x||c.minimum.y>=c.maximum.y||c.minimum.z>=c.maximum.z)throw std::invalid_argument("Invalid Leap working volume");
}
void LeapAnalyzer::reset(){states_={};previous_distance_=previous_dx_=0;pair_time_=last_clap_=last_cross_=0;}
Result LeapAnalyzer::process(const HandFrame& frame) {
    Result r;r.time=frame.time;bool pair_reset=false;
    auto position=[&](const std::string& path,Vec3 p,bool valid,double confidence){
        const double raw[]{p.x,p.y,p.z},lo[]{config_.minimum.x,config_.minimum.y,config_.minimum.z},hi[]{config_.maximum.x,config_.maximum.y,config_.maximum.z};
        const char* axes[]{"x","y","z"};for(int j=0;j<3;++j){r.normalized(path+axes[j],(raw[j]-lo[j])/(hi[j]-lo[j]),valid,confidence);r.features.back().raw=raw[j];}
    };
    for(std::size_t slot=0;slot<2;++slot){const auto& hand=frame.hands[slot];auto& s=states_[slot];const auto root=std::string(slot==0?"a/":"b/");
        const bool valid=hand.present&&hand.confidence>.1;const double conf=valid?std::clamp(hand.confidence,0.,1.):0;
        const bool identity_changed=s.present&&valid&&s.id!=hand.tracking_id;
        if(s.present&&(!valid||identity_changed)){r.event(root+"exit",static_cast<std::int64_t>(s.id));pair_reset=true;}
        if(identity_changed){if(s.pinch)r.event(root+"pinch_off");if(s.grab)r.event(root+"grab_off");s={};}
        if(valid&&!s.present){r.event(root+"entry",static_cast<std::int64_t>(hand.tracking_id),conf);s.anchor=hand.position;s.dwell_start=frame.time;pair_reset=true;}
        r.flag(root+"presence",valid,true,valid?conf:1);
        const double dt=s.present&&frame.time>s.time?(frame.time-s.time)/1e9:0;
        const bool derivative=valid&&s.present&&dt>.0001&&dt<.2;
        const auto speed=length(hand.velocity);
        const auto acceleration=derivative?scale(sub(hand.velocity,s.velocity),1/dt):Vec3{};
        const auto jerk=derivative?scale(sub(acceleration,s.acceleration),1/dt):Vec3{};
        position(root,hand.position,valid,conf);
        const auto& q=hand.orientation;const auto roll=std::atan2(2*(q[3]*q[0]+q[1]*q[2]),1-2*(q[0]*q[0]+q[1]*q[1]));
        const auto pitch=std::asin(std::clamp(2*(q[3]*q[1]-q[2]*q[0]),-1.,1.));
        const auto yaw=std::atan2(2*(q[3]*q[2]+q[0]*q[1]),1-2*(q[1]*q[1]+q[2]*q[2]));
        r.number(root+"roll",roll,"radian",valid,conf);r.number(root+"pitch",pitch,"radian",valid,conf);r.number(root+"yaw",yaw,"radian",valid,conf);
        r.number(root+"vx",hand.velocity.x,"mm/s",valid,conf);r.number(root+"vy",hand.velocity.y,"mm/s",valid,conf);r.number(root+"vz",hand.velocity.z,"mm/s",valid,conf);
        r.number(root+"speed",speed,"mm/s",valid,conf);r.number(root+"acceleration",length(acceleration),"mm/s2",derivative,conf);r.number(root+"jerk",length(jerk),"mm/s3",derivative&&s.acceleration_valid,conf);
        r.normalized(root+"stillness",std::exp(-speed/80),valid,conf);
        if(valid&&(speed>30||length(sub(hand.position,s.anchor))>20)){s.dwell_start=frame.time;s.anchor=hand.position;s.dwelled=false;}
        const auto dwell=valid?(frame.time-s.dwell_start)/1e9:0;
        r.number(root+"dwell",dwell,"s",valid,conf);
        if(valid&&dwell>=.7&&!s.dwelled){r.event(root+"dwell",dwell,conf);s.dwelled=true;}
        auto gate=[&](const char* name,double amount,bool& state){const bool next=valid&&(state?amount>.55:amount>=.75);
            if(next!=state)r.event(root+name+(next?"_on":"_off"),amount,valid?conf:1);state=next;};
        gate("pinch",hand.pinch,s.pinch);gate("grab",hand.grab,s.grab);
        const auto count=std::count(hand.extended.begin(),hand.extended.end(),true);const bool point=valid&&hand.extended[1]&&count==1;
        r.normalized(root+"pinch",hand.pinch,valid,conf);r.normalized(root+"grab",hand.grab,valid,conf);r.normalized(root+"open",1-hand.grab,valid,conf);
        r.flag(root+"open_palm",count>=4&&hand.grab<.3,valid,conf);r.flag(root+"fist",hand.grab>.75&&count<=1,valid,conf);
        r.flag(root+"point",point,valid,conf);if(point&&!s.point)r.event(root+"point",true,conf);
        r.number(root+"finger_count",double(count),"count",valid,conf);
        r.normalized(root+"finger_spread",length(sub(hand.tips[0],hand.tips[4]))/200,valid,conf);
        position(root+"index/",hand.tips[1],valid,conf);
        r.number(root+"index/direction_x",hand.finger_directions[1].x,"unitless",valid,conf,Range{-1,1});
        r.number(root+"index/direction_y",hand.finger_directions[1].y,"unitless",valid,conf,Range{-1,1});
        r.number(root+"index/direction_z",hand.finger_directions[1].z,"unitless",valid,conf,Range{-1,1});
        const auto alignment=derivative&&speed>10&&s.speed>10?std::clamp(dot(hand.velocity,s.velocity)/(speed*s.speed),-1.,1.):0;
        r.normalized(root+"flow",(alignment+1)*.5*std::min(1.,speed/100),derivative,conf);
        r.normalized(root+"scribble",(1-alignment)*.5*std::min(1.,length(acceleration)/5000),derivative,conf);
        if(derivative&&speed>900&&s.speed<=900&&frame.time-s.last_flick>250'000'000){
            const double v[]{hand.velocity.x,hand.velocity.y,hand.velocity.z};int axis=0;for(int j=1;j<3;++j)if(std::abs(v[j])>std::abs(v[axis]))axis=j;
            const char* positive[]{"right","up","forward"};const char* negative[]{"left","down","back"};
            r.event(root+"flick/"+(v[axis]>=0?positive[axis]:negative[axis]),speed,conf);s.last_flick=frame.time;
        }
        if(derivative&&s.speed>400&&(speed-s.speed)/dt<-3000&&frame.time-s.last_impact>250'000'000){r.event(root+"impact",s.speed-speed,conf);s.last_impact=frame.time;}
        s.present=valid;s.id=hand.tracking_id;s.velocity=hand.velocity;s.acceleration=acceleration;s.acceleration_valid=derivative;s.speed=speed;s.time=frame.time;s.point=point;
        if(!valid){s.dwell_start=frame.time;s.dwelled=false;}
    }
    const auto& a=frame.hands[0];const auto& b=frame.hands[1];const bool both=states_[0].present&&states_[1].present;
    const auto confidence=both?std::min(a.confidence,b.confidence):0;const auto delta=sub(b.position,a.position);const auto distance=length(delta);
    const bool derivative=both&&!pair_reset&&pair_time_&&frame.time>pair_time_&&frame.time-pair_time_<200'000'000;
    const auto velocity=derivative?(distance-previous_distance_)/((frame.time-pair_time_)/1e9):0;
    r.flag("pair/presence",both);position("pair/midpoint/",scale({a.position.x+b.position.x,a.position.y+b.position.y,a.position.z+b.position.z},.5),both,confidence);
    r.number("pair/distance",distance,"mm",both,confidence);r.normalized("pair/span",distance/800,both,confidence);
    r.number("pair/rotation",std::atan2(delta.y,delta.x),"radian",both&&distance>10,confidence);
    r.number("pair/expansion_velocity",velocity,"mm/s",derivative,confidence);
    r.number("pair/contraction",std::max(0.,-velocity),"mm/s",derivative,confidence);
    r.number("pair/convergence",std::max(0.,-velocity),"mm/s",derivative,confidence);r.number("pair/divergence",std::max(0.,velocity),"mm/s",derivative,confidence);
    const Vec3 mirrored{-a.velocity.x,a.velocity.y,a.velocity.z};const auto denom=length(mirrored)*length(b.velocity);
    r.normalized("pair/symmetry",denom>1?(dot(mirrored,b.velocity)/denom+1)*.5:0,both&&denom>1,confidence);
    r.flag("pair/both_pinch",states_[0].pinch&&states_[1].pinch,both,confidence);r.flag("pair/both_grab",states_[0].grab&&states_[1].grab,both,confidence);
    r.flag("pair/both_open",a.grab<.3&&b.grab<.3,both,confidence);
    if(derivative&&previous_distance_>=100&&distance<100&&velocity<-400&&frame.time-last_clap_>400'000'000){r.event("pair/clap",-velocity,confidence);last_clap_=frame.time;}
    if(derivative&&previous_dx_*delta.x<0&&std::abs(delta.x)>5&&frame.time-last_cross_>300'000'000){r.event("pair/cross",delta.x,confidence);last_cross_=frame.time;}
    pair_time_=both?frame.time:0;previous_distance_=distance;previous_dx_=delta.x;
    return r;
}
}

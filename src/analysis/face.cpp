#include "inputhub/analysis/face.hpp"

namespace inputhub::analysis {
Result FaceGeometry::process(const FaceLandmarks& f,Timestamp time) {
    Result r;r.time=time;
    if(last_time_ && (time<=last_time_ || time-last_time_>1'000'000'000)) reset();
    last_time_=time;
    bool valid=f.present&&f.confidence>=.6;
    for(auto p:f.points) valid=valid&&std::isfinite(p.x)&&std::isfinite(p.y);
    const auto c=valid?f.confidence:0;
    r.flag("presence",valid,true,valid?c:1);
    auto distance=[&](int a,int b){return std::hypot(f.points[a].x-f.points[b].x,f.points[a].y-f.points[b].y);};
    double minx=1,miny=1,maxx=0,maxy=0;
    for(auto p:f.points){minx=std::min(minx,p.x);maxx=std::max(maxx,p.x);miny=std::min(miny,p.y);maxy=std::max(maxy,p.y);}
    r.normalized("x",(minx+maxx)*.5,valid,c);r.normalized("y",(miny+maxy)*.5,valid,c);
    r.normalized("size",std::sqrt(std::max(0.,(maxx-minx)*(maxy-miny))),valid,c);
    const double eye_width=std::max(distance(36,45),1e-6);
    const Vec2 eye_mid{(f.points[36].x+f.points[45].x)*.5,(f.points[36].y+f.points[45].y)*.5};
    // Approximate 2D geometry, not a calibrated 3D head pose.
    r.number("head/yaw",(f.points[30].x-eye_mid.x)/eye_width*2,"ratio",valid,c*.6,Range{-1,1});
    r.number("head/pitch",(f.points[30].y-eye_mid.y)/eye_width-.5,"ratio",valid,c*.6,Range{-1,1});
    r.number("head/roll",std::atan2(f.points[45].y-f.points[36].y,f.points[45].x-f.points[36].x),"radian",valid,c);
    const double left=(distance(37,41)+distance(38,40))/(2*std::max(distance(36,39),1e-6));
    const double right=(distance(43,47)+distance(44,46))/(2*std::max(distance(42,45),1e-6));
    r.normalized("eye_left/openness",left/.3,valid,c);r.normalized("eye_right/openness",right/.3,valid,c);
    const double mouth_width=std::max(distance(58,62),1e-6);
    const double gap=(distance(59,65)+distance(60,64)+distance(61,63))/3;
    const double openness=gap/mouth_width;
    r.normalized("mouth/openness",openness,valid,c);
    const double lift=((f.points[60].y+f.points[64].y)-(f.points[58].y+f.points[62].y))*.5;
    r.normalized("smile_geometry",std::max(0.,mouth_width/eye_width-.35)*2+std::max(0.,lift/mouth_width),valid,c);
    if(valid){
        if(left<.15&&right<.15&&!closed_since_)closed_since_=time;
        if(left>.22&&right>.22&&closed_since_){const auto duration=time-closed_since_;
            if(duration>=50'000'000&&duration<=600'000'000)r.event("blink",duration/1e9,c);
            closed_since_=0;}
        const bool open=mouth_open_?openness>.12:openness>.22;
        if(open&&!mouth_open_)r.event("mouth_open",openness,c);mouth_open_=open;
    }else{closed_since_=0;mouth_open_=false;}
    return r;
}
}

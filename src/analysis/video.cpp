#include "inputhub/analysis/video.hpp"
#include <numeric>
#include <numbers>
#include <stdexcept>

namespace inputhub::analysis {
namespace {
std::vector<double> gray(const RgbFrame& f, bool blur) {
    std::vector<double> result(static_cast<std::size_t>(f.width)*f.height);
    for (std::size_t i=0;i<result.size();++i)
        result[i]=(0.2126*f.rgb[i*3]+0.7152*f.rgb[i*3+1]+0.0722*f.rgb[i*3+2])/255.;
    if (!blur) return result;
    auto copy=result;
    for(int y=0;y<f.height;++y) for(int x=0;x<f.width;++x) {
        double sum=0;
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx)
            sum+=copy[std::clamp(y+dy,0,f.height-1)*f.width+std::clamp(x+dx,0,f.width-1)];
        result[y*f.width+x]=sum/9.;
    }
    return result;
}
void clean_mask(std::vector<std::uint8_t>& mask,int w,int h) {
    auto eroded=mask;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        bool all=true;
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx)
            all=all && x+dx>=0 && x+dx<w && y+dy>=0 && y+dy<h
                && mask[std::clamp(y+dy,0,h-1)*w+std::clamp(x+dx,0,w-1)]!=0;
        eroded[y*w+x]=all?255:0;
    }
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        bool any=false;
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx)
            if(x+dx>=0 && x+dx<w && y+dy>=0 && y+dy<h) any=any || eroded[(y+dy)*w+x+dx]!=0;
        mask[y*w+x]=any?255:0;
    }
}
struct Region {
    double count{},sx{},sy{},xx{},yy{},red{},green{},blue{},luma{},saturation{},sin_hue{},cos_hue{};
    void add(const RgbFrame& f, int x,int y) {
        const auto i=(y*f.width+x)*3;
        const double r=f.rgb[i]/255.,g=f.rgb[i+1]/255.,b=f.rgb[i+2]/255.;
        const auto hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo;
        double hue=0;
        if(d>1e-6) {
            if(hi==r) hue=std::fmod((g-b)/d+6.,6.);
            else if(hi==g) hue=(b-r)/d+2.;
            else hue=(r-g)/d+4.;
            hue/=6.;
        }
        const double nx=(x+.5)/f.width,ny=(y+.5)/f.height;
        ++count;sx+=nx;sy+=ny;xx+=nx*nx;yy+=ny*ny;red+=r;green+=g;blue+=b;
        luma+=.2126*r+.7152*g+.0722*b;saturation+=hi>0?d/hi:0;
        sin_hue+=std::sin(hue*2*std::numbers::pi)*d;cos_hue+=std::cos(hue*2*std::numbers::pi)*d;
    }
    double x() const {return count?sx/count:.5;} double y() const {return count?sy/count:.5;}
};
void colors(Result& r,const std::string& root,const Region& c,bool valid,double confidence=1) {
    const double n=std::max(c.count,1.);
    r.normalized(root+"red",c.red/n,valid,confidence);r.normalized(root+"green",c.green/n,valid,confidence);
    r.normalized(root+"blue",c.blue/n,valid,confidence);r.normalized(root+"luminance",c.luma/n,valid,confidence);
    r.normalized(root+"saturation",c.saturation/n,valid,confidence);
    auto hue=std::atan2(c.sin_hue,c.cos_hue)/(2*std::numbers::pi);if(hue<0)hue+=1;
    r.normalized(root+"hue",hue,valid && std::hypot(c.sin_hue,c.cos_hue)>1e-5,confidence);
}
}
VideoAnalyzer::VideoAnalyzer(VideoConfig c) {configure(c);}
void VideoAnalyzer::configure(VideoConfig c) {
    if(c.grid_columns<1||c.grid_columns>8||c.grid_rows<1||c.grid_rows>8||c.max_blobs<1||c.max_blobs>8
        ||!std::isfinite(c.difference_threshold)||c.difference_threshold<=0||c.difference_threshold>=1
        ||!std::isfinite(c.persistence_seconds)||c.persistence_seconds<=0||c.persistence_seconds>10)
        throw std::invalid_argument("Invalid video analysis configuration");
    config_=c;reset();
}
void VideoAnalyzer::reset() {
    width_=height_=0;previous_time_=last_onset_=last_light_=last_dark_=0;previous_motion_=false;onset_armed_=true;
    persistence_.clear();age_.clear();background_.clear();background_variance_.clear();
    background_frames_=0;learning_=false;background_ready_=false;blobs_={};energy_history_.clear();
}
void VideoAnalyzer::set_persistence_seconds(double seconds){
    if(!std::isfinite(seconds)||seconds<=0||seconds>10)throw std::invalid_argument("Invalid persistence duration");
    config_.persistence_seconds=seconds;
}
void VideoAnalyzer::learn_background() {learning_=true;background_ready_=false;background_frames_=0;}
std::optional<VideoAnalyzer::Background> VideoAnalyzer::background()const{
    if(!background_ready_)return {};
    return Background{width_,height_,background_frames_,background_,background_variance_};
}
bool VideoAnalyzer::restore_background(const Background& b){
    const auto n=static_cast<std::size_t>(b.width)*b.height;
    if(b.width<=0||b.height<=0||b.frames<20||n>1'000'000||b.mean.size()!=n||b.variance.size()!=n)return false;
    for(std::size_t i=0;i<n;++i)if(!std::isfinite(b.mean[i])||!std::isfinite(b.variance[i])||b.variance[i]<0)return false;
    reset();width_=b.width;height_=b.height;background_frames_=b.frames;
    background_=b.mean;background_variance_=b.variance;
    persistence_.assign(n,0);age_.assign(n,0);background_ready_=true;return true;
}
VideoResult VideoAnalyzer::process(const RgbFrame& f,const std::array<const RgbFrame*,5>& refs) {
    if(!f.valid()) throw std::invalid_argument("Invalid RGB analysis frame");
    VideoResult out; auto& r=out.data;r.time=f.time;
    const int w=f.width,h=f.height;const auto n=static_cast<std::size_t>(w)*h;
    if(width_!=w||height_!=h) {
        const bool learn=learning_;reset();learning_=learn;width_=w;height_=h;
        persistence_.assign(n,0);age_.assign(n,0);background_.assign(n,0);background_variance_.assign(n,0);
    }
    if(previous_time_ && f.time<=previous_time_) return out;
    const double dt=previous_time_?std::clamp((f.time-previous_time_)/1e9,.001,1.):.04;
    const auto luminance=gray(f,config_.blur);
    std::array<std::vector<double>,5> differences,old_gray;
    std::array<bool,5> valid{};std::array<double,5> energy{},raw_energy{},confidence{},delay{};
    constexpr int windows[]{16,33,50,100,250};
    for(std::size_t k=0;k<5;++k) {
        const auto* ref=refs[k];
        valid[k]=config_.temporal_windows[k]&&ref && ref->valid() && ref->width==w && ref->height==h && ref->time<f.time
            && f.time-ref->time<1'000'000'000;
        differences[k].assign(n,0);
        if(valid[k]) {
            delay[k]=(f.time-ref->time)/1e6;confidence[k]=std::exp(-std::abs(delay[k]-windows[k])/std::max(16.,double(windows[k])));
            old_gray[k]=gray(*ref,config_.blur);
            for(std::size_t i=0;i<n;++i) {const auto raw=std::abs(luminance[i]-old_gray[k][i]);raw_energy[k]+=raw;
                differences[k][i]=std::max(0.,raw-config_.difference_threshold)/(1-config_.difference_threshold);energy[k]+=differences[k][i];}
            energy[k]/=n;
            raw_energy[k]/=n;
            if(config_.morphology){
                std::vector<std::uint8_t> mask(n);for(std::size_t i=0;i<n;++i)mask[i]=differences[k][i]>0?255:0;
                clean_mask(mask,w,h);energy[k]=0;
                for(std::size_t i=0;i<n;++i){if(!mask[i])differences[k][i]=0;energy[k]+=differences[k][i];}energy[k]/=n;
            }
        }
        const auto prefix="temporal/"+std::to_string(windows[k])+"ms/";
        r.normalized(prefix+"energy",energy[k],valid[k],confidence[k]);
        r.features.back().raw=raw_energy[k];
        r.number(prefix+"actual_delay",delay[k],"ms",valid[k],confidence[k]);
    }
    out.motion={w,h,f.time,std::vector<std::uint8_t>(n)};
    out.persistence={w,h,f.time,std::vector<std::uint8_t>(n)};
    out.foreground={w,h,f.time,std::vector<std::uint8_t>(n)};
    for(std::size_t i=0;i<n;++i) out.motion.pixels[i]=valid[2] && differences[2][i]>0?255:0;
    if(learning_) {
        ++background_frames_;
        for(std::size_t i=0;i<n;++i) {
            if(background_frames_==1) {background_[i]=luminance[i];background_variance_[i]=0;}
            else {const auto delta=luminance[i]-background_[i];background_[i]+=delta/background_frames_;
                background_variance_[i]+=delta*(luminance[i]-background_[i]);}
        }
        if(background_frames_>=20){learning_=false;background_ready_=true;}
    }
    Region scene,moving,foreground;std::array<unsigned,64> bins{};
    std::vector<Region> grid(config_.spatial_data?config_.grid_rows*config_.grid_columns:0);
    std::vector<double> grid_energy(grid.size()),grid_presence(grid.size()),grid_persist(grid.size());
    double persist_sum=0,age_sum=0,trail=0,rising=0,falling=0,variance=0,luma_square=0;
    std::array<double,6> regional{};std::array<double,6> regional_count{};
    const auto decay=std::exp(-dt/config_.persistence_seconds);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        const auto i=static_cast<std::size_t>(y)*w+x;
        scene.add(f,x,y);luma_square+=luminance[i]*luminance[i];
        ++bins[(f.rgb[i*3]/64)*16+(f.rgb[i*3+1]/64)*4+f.rgb[i*3+2]/64];
        const bool active=out.motion.pixels[i]!=0;
        if(active){moving.add(f,x,y);persistence_[i]=1;age_[i]=0;}
        else {persistence_[i]*=decay;age_[i]+=dt;trail+=persistence_[i];}
        persist_sum+=persistence_[i];age_sum+=age_[i]*persistence_[i];
        out.persistence.pixels[i]=static_cast<std::uint8_t>(std::clamp(persistence_[i]*255.,0.,255.));
        if(config_.foreground_data&&background_ready_ && std::abs(luminance[i]-background_[i])>std::max(config_.difference_threshold,
                3*std::sqrt(background_variance_[i]/std::max(background_frames_-1,1)))) {
            out.foreground.pixels[i]=255;foreground.add(f,x,y);
        }
        if(config_.spatial_data){const auto cell=(y*config_.grid_rows/h)*config_.grid_columns+x*config_.grid_columns/w;
            if(config_.grid_colors)grid[cell].add(f,x,y);else ++grid[cell].count;
            grid_energy[cell]+=differences[2][i];grid_presence[cell]+=active?1:0;grid_persist[cell]+=persistence_[i];}
        const bool regions[]{x<w/2,x>=w/2,y<h/2,y>=h/2,x>=w/4&&x<3*w/4&&y>=h/4&&y<3*h/4,
            x<w/4||x>=3*w/4||y<h/4||y>=3*h/4};
        for(int j=0;j<6;++j)if(regions[j]){regional[j]+=differences[2][i];++regional_count[j];}
        if(valid[2]){const auto signed_change=luminance[i]-old_gray[2][i];rising+=std::max(0.,signed_change);falling+=std::max(0.,-signed_change);}
        double mean=luminance[i],square=luminance[i]*luminance[i],count=1;
        for(std::size_t k=0;k<5;++k)if(valid[k]){mean+=old_gray[k][i];square+=old_gray[k][i]*old_gray[k][i];++count;}
        variance+=std::max(0.,square/count-(mean/count)*(mean/count));
    }
    const auto occupancy=moving.count/n;const bool present=occupancy>.002;
    const auto cx=moving.x(),cy=moving.y();
    const double spread_x=moving.count?std::sqrt(std::max(0.,moving.xx/moving.count-cx*cx))*2:0;
    const double spread_y=moving.count?std::sqrt(std::max(0.,moving.yy/moving.count-cy*cy))*2:0;
    const auto speed=previous_motion_&&present?std::hypot(cx-previous_x_,cy-previous_y_)/dt:0;
    r.normalized("motion/difference",raw_energy[2],valid[2],confidence[2]);r.normalized("motion/energy",energy[2],valid[2],confidence[2]);r.features.back().raw=raw_energy[2];
    r.normalized("motion/occupancy",occupancy,valid[2],confidence[2]);r.flag("motion/presence",present,valid[2],confidence[2]);
    r.normalized("motion/x",cx,present&&valid[2],confidence[2]);r.normalized("motion/y",cy,present&&valid[2],confidence[2]);
    r.normalized("motion/spread_x",spread_x,present,confidence[2]);r.normalized("motion/spread_y",spread_y,present,confidence[2]);
    r.normalized("motion/focus",1-std::hypot(spread_x,spread_y),present,confidence[2]);
    r.number("motion/speed",speed,"frame/s",present&&previous_motion_,confidence[2]);
    r.number("motion/direction",std::atan2(cy-previous_y_,cx-previous_x_),"radian",present&&previous_motion_&&speed>.001,confidence[2]);
    r.number("motion/balance_x",2*cx-1,"unitless",present,confidence[2],Range{-1,1});
    r.number("motion/balance_y",2*cy-1,"unitless",present,confidence[2],Range{-1,1});
    r.normalized("motion/stillness",1-std::min(1.,energy[2]*10),valid[2],confidence[2]);
    const char* region_names[]{"left","right","top","bottom","center","edge"};
    for(int j=0;j<6;++j)r.normalized(std::string("motion/activity/")+region_names[j],regional[j]/std::max(1.,regional_count[j]),valid[2],confidence[2]);
    if(occupancy<.004)onset_armed_=true;
    if(valid[2]&&occupancy>.012&&onset_armed_&&f.time-last_onset_>150'000'000){r.event("motion/onset",energy[2],confidence[2]);last_onset_=f.time;onset_armed_=false;}
    colors(r,"scene/",scene,true);const auto mean_luma=scene.luma/n;
    r.normalized("scene/contrast",std::sqrt(std::max(0.,luma_square/n-mean_luma*mean_luma))*2);
    r.number("scene/warmth",(scene.red-scene.blue)/n,"unitless",true,1,Range{-1,1});
    const auto dominant=static_cast<unsigned>(std::max_element(bins.begin(),bins.end())-bins.begin());
    r.normalized("scene/dominant_red",((dominant/16)+.5)/4);r.normalized("scene/dominant_green",((dominant/4%4)+.5)/4);
    r.normalized("scene/dominant_blue",((dominant%4)+.5)/4);
    colors(r,"moving/",moving,present,confidence[2]);
    r.normalized("temporal/fast",energy[0],valid[0],confidence[0]);r.normalized("temporal/medium",energy[2],valid[2],confidence[2]);
    r.normalized("temporal/slow",energy[4],valid[4],confidence[4]);
    r.number("temporal/fast_slow_ratio",energy[0]/std::max(energy[4],1e-6),"ratio",valid[0]&&valid[4]&&energy[4]>1e-5,std::min(confidence[0],confidence[4]));
    r.normalized("temporal/persistence",persist_sum/n,valid[2]);r.number("temporal/motion_age",age_sum/std::max(persist_sum,1.),"s",persist_sum>1);
    r.normalized("temporal/trail",trail/n,valid[2]);r.normalized("temporal/variance",variance/n*4,valid[4],confidence[4]);
    r.normalized("temporal/stability",1-std::min(1.,variance/n*16),valid[4],confidence[4]);
    r.normalized("temporal/complexity",std::min(1.,std::abs(energy[0]-energy[4])*8+variance/n*8),valid[0]&&valid[4]);
    rising/=n;falling/=n;r.normalized("temporal/rising_luminance",rising,valid[2]);r.normalized("temporal/falling_luminance",falling,valid[2]);
    if(valid[2]&&rising>.08&&f.time-last_light_>500'000'000){r.event("light/onset",rising);last_light_=f.time;}
    if(valid[2]&&falling>.08&&f.time-last_dark_>500'000'000){r.event("dark/onset",falling);last_dark_=f.time;}
    r.flag("background/ready",background_ready_);r.normalized("background/learning",learning_?background_frames_/20.:background_ready_?1:0);
    const double bg_var=std::accumulate(background_variance_.begin(),background_variance_.end(),0.)/n/std::max(1,background_frames_-1);
    r.normalized("background/stability",std::exp(-bg_var*100),background_ready_);
    r.flag("foreground/presence",foreground.count/n>.002,background_ready_);r.normalized("foreground/area",foreground.count/n,background_ready_);
    r.normalized("foreground/x",foreground.x(),background_ready_&&foreground.count>0);r.normalized("foreground/y",foreground.y(),background_ready_&&foreground.count>0);
    for(std::size_t cell=0;cell<grid.size();++cell){const auto root="grid/"+std::to_string(cell/config_.grid_columns)+"/"+std::to_string(cell%config_.grid_columns)+"/";
        const auto count=std::max(1.,grid[cell].count);r.normalized(root+"energy",grid_energy[cell]/count,valid[2]);
        r.flag(root+"presence",grid_presence[cell]/count>.01,valid[2]);r.normalized(root+"persistence",grid_persist[cell]/count,valid[2]);
        if(config_.grid_colors)colors(r,root,grid[cell],true);
    }
    // Connected regions are geometric tracks only, with a bounded eight-slot assignment.
    if(config_.spatial_data&&config_.blob_data){
    std::vector<std::uint8_t> visited(n);std::vector<int> queue;queue.reserve(n);
    std::vector<Blob> found;
    for(int seed=0;seed<static_cast<int>(n);++seed)if(out.motion.pixels[seed]&&!visited[seed]){
        queue.clear();queue.push_back(seed);visited[seed]=1;int minx=w,miny=h,maxx=0,maxy=0;double sx=0,sy=0;
        for(std::size_t p=0;p<queue.size();++p){const int i=queue[p],x=i%w,y=i/w;minx=std::min(minx,x);maxx=std::max(maxx,x);miny=std::min(miny,y);maxy=std::max(maxy,y);sx+=x+.5;sy+=y+.5;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){const int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>=w||ny>=h)continue;
                const int j=ny*w+nx;if(!visited[j]&&out.motion.pixels[j]){visited[j]=1;queue.push_back(j);}}
        }
        if(queue.size()>=std::max<std::size_t>(5,n/2000))found.push_back({true,sx/queue.size()/w,sy/queue.size()/h,
            double(maxx-minx+1)/w,double(maxy-miny+1)/h,double(queue.size())/n,0,0,f.time,f.time});
    }
    std::sort(found.begin(),found.end(),[](const Blob&a,const Blob&b){return a.area>b.area;});
    if(found.size()>static_cast<std::size_t>(config_.max_blobs))found.resize(config_.max_blobs);
    std::array<Blob,8> next{};std::array<bool,8> used{};
    for(auto blob:found){int slot=-1;double best=.25;
        for(int j=0;j<config_.max_blobs;++j)if(!used[j]&&blobs_[j].present){const auto d=std::hypot(blob.x-blobs_[j].x,blob.y-blobs_[j].y);if(d<best){best=d;slot=j;}}
        if(slot<0)for(int j=0;j<config_.max_blobs;++j)if(!used[j]&&!blobs_[j].present){slot=j;break;}
        if(slot<0)for(int j=0;j<config_.max_blobs;++j)if(!used[j]){slot=j;break;}
        if(slot<0)break;
        if(blobs_[slot].present&&std::hypot(blob.x-blobs_[slot].x,blob.y-blobs_[slot].y)<.25){blob.born=blobs_[slot].born;blob.vx=(blob.x-blobs_[slot].x)/dt;blob.vy=(blob.y-blobs_[slot].y)/dt;}
        used[slot]=true;next[slot]=blob;
    }
    blobs_=next;
    for(int j=0;j<config_.max_blobs;++j){const auto& b=blobs_[j];const auto root="blob/"+std::to_string(j)+"/";
        r.flag(root+"presence",b.present,valid[2]);r.normalized(root+"x",b.x,b.present);r.normalized(root+"y",b.y,b.present);
        r.normalized(root+"width",b.width,b.present);r.normalized(root+"height",b.height,b.present);r.normalized(root+"area",b.area,b.present);
        r.number(root+"vx",b.vx,"frame/s",b.present);r.number(root+"vy",b.vy,"frame/s",b.present);r.number(root+"speed",std::hypot(b.vx,b.vy),"frame/s",b.present);
        r.number(root+"age",(f.time-b.born)/1e9,"s",b.present);
    }
    }else blobs_={};
    if(config_.periodic_data&&(energy_history_.empty()||f.time-energy_history_.back().first>=100'000'000))energy_history_.emplace_back(f.time,energy[2]);
    while(energy_history_.size()>120)energy_history_.pop_front();
    double periodicity=0,period=0;
    if(energy_history_.size()>=50){const auto count=energy_history_.size();double mean=0;for(auto [t,e]:energy_history_)mean+=e;mean/=count;
        for(std::size_t lag=3;lag<=30&&lag<count/2;++lag){double ab=0,aa=0,bb=0;for(std::size_t i=lag;i<count;++i){const auto a=energy_history_[i].second-mean,b=energy_history_[i-lag].second-mean;ab+=a*b;aa+=a*a;bb+=b*b;}
            const auto correlation=aa*bb>1e-10?ab/std::sqrt(aa*bb):0;if(correlation>periodicity+.01){periodicity=correlation;period=(energy_history_.back().first-energy_history_[count-1-lag].first)/1e9;}}
    }
    const bool periodic=periodicity>.35;
    r.normalized("periodic/regularity",periodicity,energy_history_.size()>=50);r.normalized("periodic/irregularity",1-periodicity,energy_history_.size()>=50);
    r.flag("periodic/presence",periodic,energy_history_.size()>=50,periodicity);r.number("periodic/period",period,"s",periodic,periodicity);
    r.normalized("periodic/pulse",periodic?.5+.5*std::cos(2*std::numbers::pi*(f.time/1e9)/period):0,periodic,periodicity);
    // Optional sparse block matching on textured patches; no depth interpretation.
    double fx=0,fy=0,mag=0,rotation=0,expansion=0,matches=0;
    if(config_.optical_flow&&valid[2])for(int y=6;y<h-6;y+=12)for(int x=6;x<w-6;x+=12){
        if(std::abs(luminance[y*w+x+2]-luminance[y*w+x-2])+std::abs(luminance[(y+2)*w+x]-luminance[(y-2)*w+x])<.04)continue;
        double best=1e9;int bx=0,by=0;
        for(int dy=-3;dy<=3;++dy)for(int dx=-3;dx<=3;++dx){double error=0;for(int py=-2;py<=2;++py)for(int px=-2;px<=2;++px)
            error+=std::abs(luminance[(y+py)*w+x+px]-old_gray[2][(y+py-dy)*w+x+px-dx]);
            if(error<best){best=error;bx=dx;by=dy;}}
        if(best/25>.08)continue;const double vx=bx/double(w)/(delay[2]/1000),vy=by/double(h)/(delay[2]/1000);
        fx+=vx;fy+=vy;mag+=std::hypot(vx,vy);rotation+=(x/double(w)-.5)*vy-(y/double(h)-.5)*vx;
        expansion+=(x/double(w)-.5)*vx+(y/double(h)-.5)*vy;++matches;
    }
    const bool flow_valid=config_.optical_flow&&matches>=3;const auto flow_conf=std::min(1.,matches/20)*confidence[2];
    fx/=std::max(matches,1.);fy/=std::max(matches,1.);rotation/=std::max(matches,1.);expansion/=std::max(matches,1.);
    r.number("flow/x",fx,"frame/s",flow_valid,flow_conf);r.number("flow/y",fy,"frame/s",flow_valid,flow_conf);
    r.number("flow/speed",std::hypot(fx,fy),"frame/s",flow_valid,flow_conf);r.number("flow/direction",std::atan2(fy,fx),"radian",flow_valid&&mag>.001,flow_conf);
    r.normalized("flow/coherence",std::hypot(fx,fy)*matches/std::max(mag,1e-9),flow_valid,flow_conf);
    r.number("flow/rotation",rotation,"1/s",flow_valid,flow_conf);r.number("flow/expansion",std::max(0.,expansion),"1/s",flow_valid,flow_conf);
    r.number("flow/contraction",std::max(0.,-expansion),"1/s",flow_valid,flow_conf);
    previous_time_=f.time;previous_x_=cx;previous_y_=cy;previous_motion_=present;
    return out;
}
}



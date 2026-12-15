#pragma once
#include "activation.hpp"
#include <gyrolib/gyrolib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace gyrolib {
// Gyro gain while a trigger is pulled: pulling (and releasing) a trigger jolts
// the controller, and the gyro turns that jolt into aim. Each trigger keeps the
// time of its last activation; the gain recovers over a short tail after it.
class TriggerDamping {
public:
    static constexpr double travel=.03,soft=.10,full=.95;
    static constexpr uint64_t hold_ns=60000000,fade_ns=100000000;
    void reset(){*this=TriggerDamping{};}
    // Once per update, with the selected controller's triggers. Every mode is
    // tracked, so a view with another mode or side applies at once.
    void update(uint64_t now,uint32_t available,float left,float right){
        now_=now;
        const std::array<float,2> value{available&GL_LEFT?left:0.f,available&GL_RIGHT?right:0.f};
        const uint32_t soft_held=soft_.update(value[0],value[1],soft),full_held=full_.update(value[0],value[1],full);
        for(unsigned side=0;side<2;++side){
            auto& s=sides_[side];
            if(!(available&(1u<<side))){s={};continue;}
            // The first report is the rest position, not a movement. Travel is
            // measured from the last activation: noise and frame rate do not add up.
            if(!s.known){s.known=true;s.anchor=value[side];}
            else if(std::abs(value[side]-s.anchor)>=travel){s.anchor=value[side];s.moved=now;}
            if(soft_held&(1u<<side))s.soft=now;
            if(full_held&(1u<<side))s.full=now;
        }
    }
    // choice: GL_SIDE_OFF/LEFT/RIGHT/EITHER; mode: GL_TRIGGER_DAMPING_*; percent 0..100.
    double gain(int choice,int mode,double percent) const {
        if(choice<=GL_SIDE_OFF||choice>GL_SIDE_EITHER||percent<=0)return 1;
        double level=0;
        for(unsigned side=0;side<2;++side)if(choice==GL_SIDE_EITHER||choice==int(side+1)){
            const auto& s=sides_[side];
            level=std::max(level,envelope(mode==GL_TRIGGER_DAMPING_SOFT?s.soft:mode==GL_TRIGGER_DAMPING_FULL?s.full:s.moved));
        }
        return 1-std::clamp(percent/100,0.0,1.0)*level;
    }
private:
    struct Side {bool known{};float anchor{};uint64_t moved{},soft{},full{};};
    std::array<Side,2> sides_{};
    AnalogActivation soft_,full_;
    uint64_t now_{};
    double envelope(uint64_t time) const {
        if(!time||now_<time)return 0;
        const auto elapsed=now_-time;
        if(elapsed<=hold_ns)return 1;
        return elapsed>=hold_ns+fade_ns?0:1-double(elapsed-hold_ns)/double(fade_ns);
    }
};
}

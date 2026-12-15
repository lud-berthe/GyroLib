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
    static constexpr double rounding=1e-6; // float reports: a travel of exactly 3% counts
    static constexpr uint64_t hold_ns=60000000,fade_ns=100000000;
    void reset(){*this=TriggerDamping{};}
    // Once per update, before its reports: the selected controller's triggers.
    void update(uint64_t now,uint32_t available){
        now_=now;
        for(unsigned side=0;side<2;++side)if(!(available&(1u<<side)))sides_[side]={};
    }
    // Every report since the last update, in order: a quick press can start and
    // end between two frames. Every mode is tracked, so a view with another mode
    // or side applies at once.
    void report(unsigned side,float value){
        auto& s=sides_[side];
        // The first report is the rest position, not a movement. Travel is
        // measured from the last activation: noise and frame rate do not add up.
        if(!s.known){s.known=true;s.anchor=value;}
        else if(std::abs(value-s.anchor)>=travel-rounding){s.anchor=value;s.moved=now_;}
        if(s.soft_gate.update(value,0,soft))s.soft=now_;
        if(s.full_gate.update(value,0,full))s.full=now_;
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
    struct Side {bool known{};float anchor{};uint64_t moved{},soft{},full{};AnalogActivation soft_gate,full_gate;};
    std::array<Side,2> sides_{};
    uint64_t now_{};
    double envelope(uint64_t time) const {
        if(!time||now_<time)return 0;
        const auto elapsed=now_-time;
        if(elapsed<=hold_ns)return 1;
        return elapsed>=hold_ns+fade_ns?0:1-double(elapsed-hold_ns)/double(fade_ns);
    }
};
}

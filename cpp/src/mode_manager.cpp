#include "mode_manager.hpp"

#include <cmath>

namespace boiler {

ModeManager::ModeManager(const ModeParams& p) : p_(p) { enterStandby(); }

long ModeManager::ticksFor(double seconds) const { return static_cast<long>(std::llround(seconds / p_.Ts)); }

void ModeManager::enterStandby() {
    mode_ = Mode::Standby; ticks_ = 0;
    out_.mode = 0; out_.dhwmode = 0; out_.vcmd = 0; out_.pumpreq = 0; out_.Qreq = 0;
}
void ModeManager::enterCh(const ModeInputs& in) {
    mode_ = Mode::Ch; ticks_ = 0;
    out_.mode = 1; out_.dhwmode = 0; out_.vcmd = 0; nidle_ = 0;
    out_.pumpreq = (p_.pumpctl == 0) ? 1.0 : 0.0;
    out_.Qreq = in.Qch;
}
void ModeManager::enterDhw(const ModeInputs& in) {
    mode_ = Mode::Dhw; ticks_ = 0;
    out_.mode = 2; out_.dhwmode = 1; out_.vcmd = 1; out_.pumpreq = 1; nidle_ = 0;
    out_.Qreq = in.Qdhw;
}
void ModeManager::enterFrost() {
    mode_ = Mode::Frost; ticks_ = 0;
    out_.mode = 3; out_.dhwmode = 0; out_.vcmd = 0; out_.pumpreq = 1; nidle_ = 0;
    out_.Qreq = p_.Qmin;
}
void ModeManager::enterAntiSeize() {
    mode_ = Mode::AntiSeize; ticks_ = 0;
    out_.mode = 4; out_.dhwmode = 0; out_.vcmd = 1; out_.pumpreq = 1; nidle_ = 0;
    out_.Qreq = 0;
}

ModeOutputs ModeManager::step(const ModeInputs& in) {
    ticks_ += 1;
    const bool dhwOff = in.ftap < p_.flowoff || in.dhwen <= 0;
    switch (mode_) {
        case Mode::Standby:
            if (dhwOn(in))                           enterDhw(in);
            else if (chOn(in))                       enterCh(in);
            else if (in.Tflow <= p_.Tfron)           enterFrost();
            else if (nidle_ >= ticksFor(p_.tas))     enterAntiSeize();
            else                                     nidle_ += 1;                       // during
            break;
        case Mode::Ch:
            if (dhwOn(in))                           enterDhw(in);
            else if (!chOn(in))                      enterStandby();
            else                                     out_.Qreq = in.Qch;                // during
            break;
        case Mode::Dhw:
            if (dhwOff && chOn(in))                  enterCh(in);
            else if (dhwOff)                         enterStandby();
            else                                     out_.Qreq = in.Qdhw;               // during
            break;
        case Mode::Frost:
            if (dhwOn(in))                           enterDhw(in);
            else if (in.Tflow >= p_.Tfroff || chOn(in)) enterStandby();
            break;
        case Mode::AntiSeize:
            if (dhwOn(in))                           enterDhw(in);
            else if (ticks_ >= ticksFor(p_.tasrun))  enterStandby();
            break;
    }
    return out_;
}

}  // namespace boiler

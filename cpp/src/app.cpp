#include "app.hpp"

namespace boiler {

App::App(const AppParams& p)
    : ctrl_(p.ctrl), setpoint_(p.ctrl), ch_(p.ctrl), dhw_(p.ctrl), demand_(p.ctrl), mode_(p.mode), seq_(p.seq) {}

AppOutputs App::step(const AppInputs& in) {
    AppOutputs out;
    // application layer, in the execution order of the Simulink subsystem
    out.Tset  = setpoint_.step(in.tsetch, in.Toutdoor, in.Troom);
    out.Qch   = ch_.step(out.Tset, in.Tsens);
    out.Qdhw  = dhw_.step(in.Tdhw, in.ftap, in.Tdhwset);
    out.chdem = demand_.step(in.Toutdoor, in.Troom);

    ModeInputs mi;
    mi.ftap = in.ftap; mi.Qch = out.Qch; mi.Qdhw = out.Qdhw;
    mi.chen = in.chen; mi.dhwen = in.dhwen; mi.chdem = out.chdem; mi.Tflow = in.Tsens;
    mi.Tdhw = in.Tdhw; mi.dhwcomfort = in.dhwcomfort;
    out.mode = mode_.step(mi);

    // safety layer
    Inputs si;
    si.Qreq = out.mode.Qreq; si.Tflow = in.Tflow; si.Tret = in.Tret; si.flameok = in.flameok; si.rst = in.rst;
    si.fanrpm = in.fanrpm; si.pwater = in.pwater; si.stb = in.stb; si.flowfb = in.flowfb;
    si.pumpreq = out.mode.pumpreq; si.dhwmode = out.mode.dhwmode;
    out.seq = seq_.step(si);
    out.pumpspd = pumpSpeed(ctrl_, out.seq.pump, out.seq.Qout, out.mode.dhwmode);
    return out;
}

}  // namespace boiler

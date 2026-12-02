#include "app.hpp"

#include <cmath>

namespace boiler {

namespace {
double finiteOr(double v, double fallback) { return std::isfinite(v) ? v : fallback; }
}  // namespace

AppInputs sanitize(const AppInputs& in, const InputLimits& lim) {
    AppInputs s = in;
    const double bad = lim.Tsmin - 30.0;   // out of range: the burner sequence locks out with fault 2
    s.chen = finiteOr(in.chen, 0.0);
    s.dhwen = finiteOr(in.dhwen, 0.0);
    s.dhwcomfort = finiteOr(in.dhwcomfort, 1.0);
    s.tsetch = clamp(finiteOr(in.tsetch, lim.tsetchMin), lim.tsetchMin, lim.tsetchMax);
    s.Tdhwset = clamp(finiteOr(in.Tdhwset, lim.TdhwsetMin), lim.TdhwsetMin, lim.TdhwsetMax);
    s.Tflow = finiteOr(in.Tflow, bad);
    s.Tsens = finiteOr(in.Tsens, bad);
    s.Tret = finiteOr(in.Tret, bad);
    s.Tdhw = finiteOr(in.Tdhw, bad);
    s.Toutdoor = finiteOr(in.Toutdoor, 0.0);      // outdoor sensor lost: curve at 0 degC (heats, frost safe)
    s.Troom = finiteOr(in.Troom, 0.0);            // room sensor lost: demand stays on
    s.ftap = finiteOr(in.ftap, 0.0);
    s.flameok = finiteOr(in.flameok, 0.0);
    s.fanrpm = finiteOr(in.fanrpm, 0.0);
    s.pwater = finiteOr(in.pwater, 0.0);
    s.stb = finiteOr(in.stb, 1.0);
    s.flowfb = finiteOr(in.flowfb, 0.0);
    s.rst = finiteOr(in.rst, 0.0);
    return s;
}

App::App(const AppParams& p)
    : ctrl_(p.ctrl), setpoint_(p.ctrl), ch_(p.ctrl), dhw_(p.ctrl), demand_(p.ctrl), mode_(p.mode), seq_(p.seq), pump_(p.ctrl) {}

AppOutputs App::step(const AppInputs& raw) {
    const AppInputs in = sanitize(raw, lim_);
    const bool ctrlSensorOk = in.Tsens >= lim_.Tsmin && in.Tsens <= lim_.Tsmax;
    const bool dhwSensorOk = in.Tdhw >= lim_.Tsmin && in.Tdhw <= lim_.Tsmax;
    AppOutputs out;
    // application layer, in the execution order of the Simulink subsystem
    out.Tset  = setpoint_.step(in.tsetch, in.Toutdoor, in.Troom);
    out.Qch   = ch_.step(out.Tset, in.Tsens);
    out.Qdhw  = dhw_.step(in.Tdhw, in.ftap, in.Tdhwset);
    if (!ctrlSensorOk) out.Qch = 0.0;    // broken control NTC: no heating request (the safety NTC still supervises)
    if (!dhwSensorOk) out.Qdhw = 0.0;    // broken hot water NTC: no hot water request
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
    out.pumpspd = pump_.step(out.seq.pump, out.seq.Qout, out.mode.dhwmode, in.Tflow, in.Tret);
    return out;
}

}  // namespace boiler

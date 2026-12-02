// Back-to-back test of the whole control software: boiler::App is fed with the logged inputs of the
// Simulink subsystem "Control Software" (cpp/refdata/app_<scenario>.csv, written by export_app_ref.m) and must
// reproduce its logged outputs sample by sample: burner sequence outputs, power request, valve, mode, DHW request.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "app.hpp"

using namespace boiler;

namespace {

// std::stod throws for subnormal numbers (e.g. 1e-320 from a decaying first-order lag); strtod returns them
double num(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> v; std::stringstream ss(line); std::string s;
    while (std::getline(ss, s, ',')) v.push_back(s);
    return v;
}

std::map<std::string, double> readParams(const std::string& file) {
    std::map<std::string, double> m; std::ifstream f(file); std::string line;
    while (std::getline(f, line)) { auto v = split(line); if (v.size() == 2) m[v[0]] = num(v[1]); }
    return m;
}

AppParams toParams(const std::map<std::string, double>& m) {
    AppParams a;
    ControlParams& c = a.ctrl;
    c.Ts = m.at("Tsch"); c.Qmin = m.at("Qmin"); c.Qmax = m.at("Qmax"); c.hcmode = static_cast<int>(m.at("hcmode"));
    c.Tflowmin = m.at("Tflowmin"); c.Tflowmax = m.at("Tflowmax");
    for (int i = 0; i < 5; ++i) { c.hcx[i] = m.at("hcx" + std::to_string(i + 1)); c.hcy[i] = m.at("hcy" + std::to_string(i + 1)); }
    c.Troomset = m.at("Troomset"); c.Kpr = m.at("Kpr"); c.Kir = m.at("Kir"); c.Ktr = m.at("Ktr"); c.Tsr = m.at("Tsr");
    c.Kpch = m.at("Kpch"); c.Kich = m.at("Kich"); c.Ktch = m.at("Ktch"); c.Honch = m.at("Honch"); c.Hoffch = m.at("Hoffch");
    c.Kpdhw = m.at("Kpdhw"); c.Kidhw = m.at("Kidhw"); c.Ktdhw = m.at("Ktdhw"); c.Hon = m.at("Hon"); c.Hoff = m.at("Hoff");
    c.flowon = m.at("flowon"); c.flowoff = m.at("flowoff"); c.ffon = m.at("ffon"); c.cpw = m.at("cpw"); c.Tin = m.at("Tin");
    if (m.count("pumpmod")) { c.pumpmod = static_cast<int>(m.at("pumpmod")); c.pmin = m.at("pmin"); }
    if (m.count("dTpump")) { c.dTpump = m.at("dTpump"); c.Kppump = m.at("Kppump"); c.Kipump = m.at("Kipump"); }
    c.Tsumoff = m.at("Tsumoff"); c.Tsumon = m.at("Tsumon"); c.dTthoff = m.at("dTthoff"); c.dTthon = m.at("dTthon");

    ModeParams& mp = a.mode;
    mp.Ts = c.Ts; mp.flowon = c.flowon; mp.flowoff = c.flowoff; mp.pumpctl = static_cast<int>(m.at("pumpctl"));
    mp.Qmin = c.Qmin; mp.Tfron = m.at("Tfron"); mp.Tfroff = m.at("Tfroff"); mp.tas = m.at("tas"); mp.tasrun = m.at("tasrun");
    if (m.count("Tkeepon")) { mp.Tkeepon = m.at("Tkeepon"); mp.Tkeepoff = m.at("Tkeepoff"); mp.tpulse = m.at("tpulse"); }

    Params& p = a.seq;
    p.Ts = c.Ts; p.tprepurge = m.at("tprepurge"); p.tflame = m.at("tflame"); p.tignsafety = m.at("tignsafety");
    p.nmax = static_cast<int>(m.at("nmax")); p.tpostpurge = m.at("tpostpurge"); p.tminoff = m.at("tminoff"); p.tminon = m.at("tminon");
    p.Tstb = m.at("Tstb"); p.Tlimit = m.at("Tlimit"); p.dTmax = m.at("dTmax"); p.Tsmin = m.at("Tsmin"); p.Tsmax = m.at("Tsmax");
    p.ndeb = static_cast<int>(m.at("ndeb")); p.nrstmax = static_cast<int>(m.at("nrstmax")); p.Qmin = c.Qmin; p.Qmax = c.Qmax;
    p.rpmok = m.at("rpmok"); p.pstopmin = m.at("pstopmin"); p.pstartmin = m.at("pstartmin"); p.pstopmax = m.at("pstopmax");
    p.pstartmax = m.at("pstartmax"); p.dTpl = m.at("dTpl"); p.tpumpoverrun = m.at("tpumpoverrun"); p.tpomin = m.at("tpomin");
    p.dTpo = m.at("dTpo"); p.nflowwarn = static_cast<int>(m.at("nflowwarn"));
    return a;
}

bool near(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::max(1.0, std::fabs(b)); }

void compare(const std::string& name) {
    const std::string base = std::string(REFDATA_DIR) + "/app_" + name;
    std::ifstream f(base + ".csv");
    ASSERT_TRUE(f.good()) << "missing " << base << ".csv";
    App app(toParams(readParams(base + "_params.csv")));

    std::string line; std::getline(f, line);
    const auto head = split(line);
    std::map<std::string, size_t> col;
    for (size_t i = 0; i < head.size(); ++i) col[head[i]] = i;

    long row = 0, mismatches = 0;
    double maxdQ = 0.0;
    while (std::getline(f, line)) {
        const auto v = split(line);
        auto get = [&](const char* n) { return num(v[col.at(n)]); };
        AppInputs in;
        in.chen = get("chen"); in.dhwen = get("dhwen"); in.tsetch = get("tsetch"); in.Tdhwset = get("Tdhwset");
        in.Tflow = get("Tflow"); in.Tsens = get("Tsens"); in.Tret = get("Tret"); in.Tdhw = get("Tdhw"); in.ftap = get("ftap");
        in.Toutdoor = get("Toutdoor"); in.Troom = get("Troom"); in.flameok = get("flameok"); in.fanrpm = get("fanrpm");
        in.pwater = get("pwater"); in.stb = get("stb"); in.flowfb = get("flowfb"); in.rst = get("rst");
        if (col.count("dhwcomfort")) in.dhwcomfort = get("dhwcomfort");
        const AppOutputs o = app.step(in);
        maxdQ = std::max(maxdQ, std::fabs(o.mode.Qreq - get("Qreq")));
        const bool spdOk = col.count("pumpspd") == 0 || near(o.pumpspd, get("pumpspd"), 1e-9);
        const bool ok = near(o.mode.Qreq, get("Qreq"), 1e-6) && near(o.Qdhw, get("Qdhw"), 1e-6) &&
                        near(o.seq.Qout, get("Qout"), 1e-6) && o.mode.vcmd == get("vcmd") && o.mode.mode == get("mode") &&
                        o.seq.fan == get("fan") && o.seq.gas == get("gas") && o.seq.pump == get("pump") &&
                        o.seq.fault == static_cast<int>(get("fault")) && o.seq.stateid == static_cast<int>(get("stateid")) && spdOk;
        if (!ok && ++mismatches <= 5) {
            ADD_FAILURE() << name << ": mismatch at t = " << get("time") << " s: mode " << o.mode.mode << " vs " << get("mode")
                          << ", Qreq " << o.mode.Qreq << " vs " << get("Qreq") << ", Qdhw " << o.Qdhw << " vs " << get("Qdhw")
                          << ", Qout " << o.seq.Qout << " vs " << get("Qout") << ", state " << o.seq.stateid << " vs " << get("stateid")
                          << ", vcmd " << o.mode.vcmd << " vs " << get("vcmd") << ", pump " << o.seq.pump << " vs " << get("pump");
        }
        ++row;
    }
    EXPECT_GT(row, 100) << name << ": too few rows";
    EXPECT_EQ(mismatches, 0) << name << ": " << mismatches << " of " << row << " samples differ (max |dQreq| " << maxdQ << " W)";
}

}  // namespace

TEST(AppBackToBack, ChNormal)      { compare("chnormal"); }
TEST(AppBackToBack, ChSetpointStep) { compare("chstep"); }
TEST(AppBackToBack, ChIntelligentPump) { compare("chpumpctl"); }
TEST(AppBackToBack, ChSwitchedOff) { compare("choff"); }
TEST(AppBackToBack, DhwTapWithFlowStep) { compare("dhwtap"); }
TEST(AppBackToBack, DhwOnly)       { compare("dhwonly"); }
TEST(AppBackToBack, DhwDisabled)   { compare("dhwoff"); }
TEST(AppBackToBack, DhwLowLoad)    { compare("dhwlowload"); }
TEST(AppBackToBack, SummerSwitch)  { compare("summer"); }
TEST(AppBackToBack, HeatingCurve)  { compare("curve"); }
TEST(AppBackToBack, RoomThermostat) { compare("room"); }
TEST(AppBackToBack, FrostProtection) { compare("frost"); }
TEST(AppBackToBack, AntiSeizing)   { compare("antiseize"); }
TEST(AppBackToBack, FlameLoss)     { compare("flameloss"); }
TEST(AppBackToBack, ModulatingPump) { compare("pumpmod"); }
TEST(AppBackToBack, DeltaTPump) { compare("pumpdt"); }
TEST(AppBackToBack, ComfortPreheat) { compare("comfort"); }
TEST(AppBackToBack, EcoDemandSignal) { compare("ecodemand"); }

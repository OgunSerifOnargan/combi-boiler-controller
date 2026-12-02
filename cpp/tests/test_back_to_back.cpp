// Back-to-back test: the C++ chart is fed with the logged chart inputs of the Simulink
// model (cpp/refdata/ref_<scenario>.csv, written by export_ref.m) and must reproduce the
// logged chart outputs sample by sample.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "burner_sequence.hpp"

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

Params toParams(const std::map<std::string, double>& m) {
    Params p;
    p.Ts = m.at("Tsch"); p.tprepurge = m.at("tprepurge"); p.tflame = m.at("tflame");
    p.tignsafety = m.at("tignsafety"); p.nmax = static_cast<int>(m.at("nmax"));
    p.tpostpurge = m.at("tpostpurge"); p.tminoff = m.at("tminoff"); p.tminon = m.at("tminon");
    p.Tstb = m.at("Tstb"); p.Tlimit = m.at("Tlimit"); p.dTmax = m.at("dTmax");
    p.ndeb = static_cast<int>(m.at("ndeb")); p.nrstmax = static_cast<int>(m.at("nrstmax")); p.Tsmin = m.at("Tsmin"); p.Tsmax = m.at("Tsmax"); p.Qmin = m.at("Qmin"); p.Qmax = m.at("Qmax"); p.rpmok = m.at("rpmok");
    p.pstopmin = m.at("pstopmin"); p.pstartmin = m.at("pstartmin"); p.pstopmax = m.at("pstopmax"); p.pstartmax = m.at("pstartmax"); p.dTpl = m.at("dTpl"); p.tpumpoverrun = m.at("tpumpoverrun"); p.tpomin = m.at("tpomin"); p.dTpo = m.at("dTpo"); p.nflowwarn = static_cast<int>(m.at("nflowwarn"));
    return p;
}

// returns the number of compared samples, fails the test on the first mismatch
void compare(const std::string& name) {
    const std::string base = std::string(REFDATA_DIR) + "/ref_" + name;
    std::ifstream f(base + ".csv");
    ASSERT_TRUE(f.good()) << "missing " << base << ".csv";
    BurnerSequence seq(toParams(readParams(base + "_params.csv")));

    std::string line; std::getline(f, line);
    const auto head = split(line);
    std::map<std::string, size_t> col;
    for (size_t i = 0; i < head.size(); ++i) col[head[i]] = i;

    long row = 0, mismatches = 0;
    while (std::getline(f, line)) {
        const auto v = split(line);
        auto get = [&](const char* n) { return num(v[col.at(n)]); };
        Inputs in; in.Qreq = get("Qreq"); in.Tflow = get("Tflow"); in.Tret = get("Tret");
        in.flameok = get("flameok"); in.rst = get("rst"); in.fanrpm = get("fanrpm"); in.pwater = get("pwater"); in.stb = get("stb"); in.flowfb = get("flowfb"); in.pumpreq = get("pumpreq"); in.dhwmode = get("dhwmode");
        const Outputs o = seq.step(in);
        const bool ok = std::fabs(o.Qout - get("Qout")) < 1e-6 && std::fabs(o.fan - get("fan")) < 1e-9 &&
                        std::fabs(o.gas - get("gas")) < 1e-9 && std::fabs(o.ignitor - get("ignitor")) < 1e-9 && std::fabs(o.pump - get("pump")) < 1e-9 &&
                        o.fault == static_cast<int>(get("fault")) && o.stateid == static_cast<int>(get("stateid"));
        if (!ok && ++mismatches <= 5) {
            ADD_FAILURE() << name << ": mismatch at row " << row << " (t = " << get("time") << " s): "
                          << "state " << o.stateid << " vs " << get("stateid")
                          << ", Qout " << o.Qout << " vs " << get("Qout")
                          << ", fault " << o.fault << " vs " << get("fault")
                          << ", pump " << o.pump << " vs " << get("pump");
        }
        ++row;
    }
    EXPECT_GT(row, 100) << name << ": too few rows";
    EXPECT_EQ(mismatches, 0) << name << ": " << mismatches << " of " << row << " samples differ";
}

}  // namespace

TEST(BackToBack, Normal)    { compare("normal"); }
TEST(BackToBack, IgnFail)   { compare("ignfail"); }
TEST(BackToBack, FlameLost) { compare("flamelost"); }
TEST(BackToBack, Cycling)   { compare("cycling"); }
TEST(BackToBack, OverTemp)  { compare("overtemp"); }
TEST(BackToBack, SensorRng) { compare("sensorrng"); }
TEST(BackToBack, ResetHeld)  { compare("resetheld"); }
TEST(BackToBack, ResetCount) { compare("resetcount"); }
TEST(BackToBack, FalseFlame) { compare("falseflame"); }
TEST(BackToBack, FanStopped)  { compare("fanstop"); }
TEST(BackToBack, FanStopsInRun) { compare("fanrun"); }
TEST(BackToBack, FlameInIdle) { compare("flameidle"); }
TEST(BackToBack, PressureLowFromStart) { compare("presslow0"); }
TEST(BackToBack, PressureLowInRun) { compare("presslowrun"); }
TEST(BackToBack, PressureHighInRun) { compare("presshighrun"); }
TEST(BackToBack, StbOpens) { compare("stbopen"); }
TEST(BackToBack, StbBlocksReset) { compare("stbreset"); }
TEST(BackToBack, TflowPlausibility) { compare("tflowfault"); }
TEST(BackToBack, PumpFailsInRun) { compare("pumpfailrun"); }
TEST(BackToBack, PumpDeadFromStart) { compare("pumpdead"); }
TEST(BackToBack, PumpFailsInOverrun) { compare("pumpoverrun"); }
TEST(BackToBack, OverrunMaximum) { compare("overrunmax"); }
TEST(BackToBack, OverrunAfterFlameLossLockout) { compare("flameoverrun"); }
TEST(BackToBack, OverrunAfterStbLockout) { compare("stboverrun"); }

// infinit — adaptive numerical ODE/DAE workbench topics (Phase 1).
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

#include "differential_equations/numerical/ode_numeric.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "foundation/numeric/numeric.hpp"

#include <cmath>
#include <optional>
#include <sstream>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

namespace {

PreparedReal compileOrEmpty(const Ex& e) { return PreparedReal(e); }

std::vector<std::string> splitExpressionList(const std::string& raw) {
    std::vector<std::string> out;
    const char sep = raw.find(';') != std::string::npos ? ';' : ',';
    std::string cur;
    int depth = 0;
    for (char c : raw) {
        if (c == '(' || c == '[' || c == '{') ++depth;
        else if (c == ')' || c == ']' || c == '}') --depth;
        if (c == sep && depth == 0) {
            out.push_back(trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(trim(cur));
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

bool parseNumberList(const std::string& raw, std::vector<double>& out) {
    out.clear();
    const auto parts = splitExpressionList(raw);
    if (parts.empty()) return false;
    for (const auto& part : parts) {
        bool ok = false;
        try {
            const Ex e = parseExpr(part);
            const double v = evalReal(e, {}, &ok);
            if (!ok || !std::isfinite(v)) return false;
            out.push_back(v);
        } catch (...) {
            return false;
        }
    }
    return !out.empty();
}

bool parseMatrix2(const std::string& text, std::vector<std::vector<double>>& M) {
    M.clear();
    std::string s = text;
    for (char& c : s)
        if (c == ';' || c == '\n') c = ',';
    std::vector<double> vals;
    std::string cur;
    auto flush = [&]() {
        const std::string t = trim(cur);
        if (t.empty()) return false;
        bool ok = false;
        Ex e;
        try {
            e = parseExpr(t);
            const double v = evalReal(e, {}, &ok);
            if (!ok || !std::isfinite(v)) return false;
            vals.push_back(v);
        } catch (...) {
            return false;
        }
        return true;
    };
    for (char c : s) {
        if (c == ',') {
            if (!flush()) return false;
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!flush()) return false;
    const int n = (int)std::llround(std::sqrt((double)vals.size()));
    if (n <= 0 || n * n != (int)vals.size()) return false;
    M.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) M[i][j] = vals[i * n + j];
    return true;
}

void fillTrajectory(Result& r, const numeric::OdeTrajectory& tr) {
    if (!tr.sampleT.empty() && tr.sampleT.size() == tr.sampleY.size()) {
        r.trajectoryX = tr.sampleT;
        r.trajectoryY = tr.sampleY;
    } else {
        r.trajectoryX = tr.t;
        r.trajectoryY = tr.y;
    }
    r.eventX = tr.eventT;
    r.eventY = tr.eventY;
    r.eventName = tr.eventName;
    r.numericMethod = tr.method;
    r.numericSteps = tr.steps;
    r.numericRejected = tr.rejected;
    r.numericError = tr.errorEstimate;
    r.numericStiff = tr.stiff;
}

void addRawCheck(Result& r, const std::string& name, bool ok,
                 const std::string& detail) {
    Check c;
    c.name = name;
    c.ok = ok;
    c.detail = detail;
    r.checks.push_back(c);
    if (!ok) r.verified = false;
}

} // namespace

Result numericOdeTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "ode_numeric", "x");
    const std::string fText = req.text("f", "x + y");
    const std::string gText = req.text("g", "");
    Ex f, g;
    try {
        f = parseExpr(fText);
        if (!gText.empty()) g = parseExpr(gText);
    } catch (const std::exception& e) {
        failFrom(r, e, "adaptive ode");
        return r;
    }
    const std::string &xf = "x";
    (void)xf;
    const double x0 = req.number("x0", 0.0);
    const double xend = req.number("xend", req.number("x1", 1.0));
    const double y0 = req.number("y0", 1.0);
    const double z0 = req.number("z0", 0.0);
    if (!std::isfinite(x0) || !std::isfinite(xend) || !std::isfinite(y0) ||
        xend == x0) {
        failCode(r, "bad_interval");
        return r;
    }
    numeric::OdeNumOptions opt;
    const double rtolIn = req.number("rtol", 1e-6);
    const double atolIn = req.number("atol", 1e-9);
    if (!std::isfinite(rtolIn) || !std::isfinite(atolIn) || rtolIn <= 0.0 ||
        atolIn <= 0.0) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.rtol = rtolIn;
    opt.atol = atolIn;
    const std::string method = req.text("method", "auto");
    if (!(method == "auto" || method == "dopri5" || method == "dop853" ||
          method == "bdf" || method == "bdf2" || method == "stiff" ||
          method == "radau")) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.method = method == "stiff" ? "bdf" : method;
    if (req.nums.count("hinit")) opt.hInit = req.number("hinit", 0.0);
    if (req.nums.count("hmax")) opt.hMax = req.number("hmax", 0.0);
    opt.denseSamples = clampedInt(req.number("dense", 80.0), 0, 4000);

    PreparedReal pf(f);
    if (!pf.ok()) {
        failCode(r, "bad_expression");
        return r;
    }
    std::optional<PreparedReal> pg;
    bool system = (bool)g;
    if (system) {
        pg.emplace(g);
        if (!pg->ok()) {
            failCode(r, "bad_expression");
            return r;
        }
    }
    std::vector<double> y0vec = system ? std::vector<double>{y0, z0}
                                       : std::vector<double>{y0};
    numeric::RhsFn rhs = [&](double t, const std::vector<double>& y,
                             std::vector<double>& dy) {
        dy.assign(y.size(), 0.0);
        bool ok = false;
        pf.set("x", t);
        pf.set("t", t);
        pf.set("y", y[0]);
        if (system) {
            pf.set("z", y[1]);
            const double v = pf.eval(&ok);
            if (!ok) return false;
            dy[0] = v;
            pg->set("x", t);
            pg->set("t", t);
            pg->set("y", y[0]);
            pg->set("z", y[1]);
            const double w = pg->eval(&ok);
            if (!ok) return false;
            dy[1] = w;
        } else {
            const double v = pf.eval(&ok);
            if (!ok) return false;
            dy[0] = v;
        }
        return true;
    };

    std::vector<numeric::EventSpec> events;
    std::optional<PreparedReal> eventProgram;
    const std::string eventText = req.text("event", "");
    if (!eventText.empty()) {
        Ex ev;
        try {
            ev = parseExpr(eventText);
        } catch (const std::exception& e) {
            failFrom(r, e, "event");
            return r;
        }
        eventProgram.emplace(ev);
        if (!eventProgram->ok()) {
            failCode(r, "invalid_expression");
            return r;
        }
        numeric::EventSpec spec;
        spec.g = [&](double t, const std::vector<double>& y) {
            eventProgram->set("x", t);
            eventProgram->set("t", t);
            eventProgram->set("y", y[0]);
            if (system) eventProgram->set("z", y[1]);
            bool ok = false;
            const double v = eventProgram->eval(&ok);
            return ok ? v : std::numeric_limits<double>::quiet_NaN();
        };
        spec.direction = clampedInt(req.number("event_dir", 0.0), -1, 1);
        spec.terminal = req.number("event_terminal", 0.0) != 0.0;
        spec.name = "g";
        events.push_back(spec);
    }

    numeric::OdeTrajectory tr = numeric::integrateOde(rhs, x0, y0vec, xend, opt, events);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        if (tr.errorCode.empty())
            r.errorCode = "evaluation_failed";
        else if (tr.errorCode == "bad_interval" || tr.errorCode == "bad_arguments")
            r.errorCode = tr.errorCode;
        else
            r.errorCode = "evaluation_failed";
        r.errorDetail = tr.errorDetail;
        return r;
    }
    fillTrajectory(r, tr);
    const double tFinal = tr.t.empty() ? xend : tr.t.back();
    r.normalized = Sym((system ? "y' = " + fText + ", z' = " + gText
                               : "y' = " + fText));
    r.solution = system
                     ? Sym("y(" + numStr(tFinal) + ") = " + numStr(tr.y.back()[0]) +
                           ", z(" + numStr(tFinal) + ") = " + numStr(tr.y.back()[1]))
                     : smartNum(tr.y.back()[0]);
    r.hasNumeric = true;
    r.numericValue = tr.y.back()[0];
    r.point = "x=" + numStr(tFinal);
    r.closedForm = false;
    r.numericOnly = true;
    r.method = tr.method;
    r.numericNote = "Adaptive numerical integration; the plotted trajectory is the computed approximation.";

    addStep(r, "step.title.write_the_update_rule",
            Sym("y' = " + fText + (system ? ",  z' = " + gText : "")),
            "step.note.start_from_x0_y0_and_advance_one_step_at_a_time");
    addStep(r, "step.title.read_the_final_value", smartNum(tr.y.back()[0]), "", "",
            "y(" + numStr(tFinal) + ") = " + numStr(tr.y.back()[0], 10));

    // Independent refinement check: rerun with a ten times tighter tolerance.
    numeric::OdeNumOptions fine = opt;
    fine.rtol *= 0.1;
    fine.atol *= 0.1;
    fine.denseSamples = 0;
    numeric::OdeTrajectory ref = numeric::integrateOde(rhs, x0, y0vec, xend, fine, events);
    double diff = std::numeric_limits<double>::infinity();
    if (ref.ok && !ref.y.empty() && ref.y.back().size() == tr.y.back().size()) {
        diff = 0.0;
        for (size_t i = 0; i < tr.y.back().size(); ++i) {
            const double scale = 1.0 + std::fabs(tr.y.back()[i]);
            diff = std::max(diff, std::fabs(tr.y.back()[i] - ref.y.back()[i]) / scale);
        }
    }
    const bool refineOk = std::isfinite(diff) && diff < 100.0 * opt.rtol + 1e-9;
    addRawCheck(r, "refinement agreement", refineOk,
                "endpoint difference = " + numStr(diff, 6));
    addRawCheck(r, "initial condition matches",
                !tr.t.empty() && tr.t.front() == x0,
                "x(0) = " + numStr(tr.t.empty() ? 0.0 : tr.t.front()));
    bool finiteOk = !tr.y.empty();
    for (const auto& st : tr.y)
        for (double v : st)
            if (!std::isfinite(v)) finiteOk = false;
    addRawCheck(r, "trajectory is finite", finiteOk,
                "finite state at every accepted step");
    if (opt.method == "bdf2" || opt.method == "bdf" || tr.stiff)
        r.warnings.push_back("ode.w2");
    return r;
}

// General n-dimensional adaptive ODE system workbench.  The vector field is
// given either as a semicolon/comma list in `f` or as `f1, f2, ...`; the
// initial state is a list in `y0` or individual `y0_1, ...` fields.
Result numericOdeSystemTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "ode_numeric_system", "x");

    std::vector<std::string> fTexts;
    bool indexed = req.strs.count("f1") > 0 || req.nums.count("f1") > 0;
    int nHint = 0;
    if (req.nums.count("n")) {
        const double nv = req.number("n", 0.0);
        if (!std::isfinite(nv) || nv < 1 || nv > 50) {
            failCode(r, "bad_arguments");
            return r;
        }
        nHint = static_cast<int>(std::llround(nv));
    }
    if (indexed) {
        const int limit = nHint > 0 ? nHint : 50;
        for (int i = 1; i <= limit; ++i) {
            const std::string key = "f" + std::to_string(i);
            if (!req.strs.count(key) && !req.nums.count(key)) break;
            fTexts.push_back(req.text(key, "0"));
        }
    }
    if (fTexts.empty()) {
        const std::string raw = req.listText("f", "");
        if (raw.empty()) {
            failCode(r, "bad_expression");
            return r;
        }
        fTexts = splitExpressionList(raw);
    }
    if (fTexts.empty() || fTexts.size() > 50) {
        failCode(r, "bad_arguments");
        return r;
    }
    const int n = static_cast<int>(fTexts.size());
    if (nHint > 0 && nHint != n) {
        failCode(r, "bad_arguments");
        return r;
    }

    std::vector<double> y0vec;
    const std::string y0Raw = req.listText("y0", "");
    if (!y0Raw.empty()) {
        if (!parseNumberList(y0Raw, y0vec)) {
            failCode(r, "bad_arguments");
            return r;
        }
    }
    if (y0vec.empty()) {
        for (int i = 1; i <= n; ++i) {
            const char* keys[] = {"y0_", "y", "v"};
            bool found = false;
            double value = 0.0;
            {
                const std::string k = "y0_" + std::to_string(i);
                if (req.nums.count(k)) { value = req.number(k, 0.0); found = true; }
            }
            if (!found) {
                const std::string k = "y" + std::to_string(i) + "0";
                if (req.nums.count(k)) { value = req.number(k, 0.0); found = true; }
            }
            if (!found) {
                const std::string k = "y" + std::to_string(i) + "_0";
                if (req.nums.count(k)) { value = req.number(k, 0.0); found = true; }
            }
            (void)keys;
            if (!found || !std::isfinite(value)) {
                failCode(r, "bad_arguments");
                return r;
            }
            y0vec.push_back(value);
        }
    }
    if (static_cast<int>(y0vec.size()) != n) {
        failCode(r, "bad_arguments");
        return r;
    }

    std::vector<Ex> fields;
    fields.reserve(n);
    try {
        for (const auto& text : fTexts) fields.push_back(parseExpr(text));
    } catch (const std::exception& e) {
        failFrom(r, e, "ode system");
        return r;
    }
    std::vector<PreparedReal> programs;
    programs.reserve(n);
    for (const auto& field : fields) {
        PreparedReal p(field);
        if (!p.ok()) {
            failCode(r, "bad_expression");
            return r;
        }
        programs.push_back(std::move(p));
    }

    const double x0 = req.number("x0", 0.0);
    const double xend = req.number("xend", req.number("x1", 1.0));
    if (!std::isfinite(x0) || !std::isfinite(xend) || xend == x0) {
        failCode(r, "bad_interval");
        return r;
    }
    numeric::OdeNumOptions opt;
    const double rtolIn = req.number("rtol", 1e-6);
    const double atolIn = req.number("atol", 1e-9);
    if (!std::isfinite(rtolIn) || !std::isfinite(atolIn) || rtolIn <= 0.0 ||
        atolIn <= 0.0) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.rtol = rtolIn;
    opt.atol = atolIn;
    const std::string method = req.text("method", "auto");
    if (!(method == "auto" || method == "dopri5" || method == "dop853" ||
          method == "bdf" || method == "bdf2" || method == "stiff" ||
          method == "radau")) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.method = method == "stiff" ? "bdf" : method;
    if (req.nums.count("hinit")) opt.hInit = req.number("hinit", 0.0);
    if (req.nums.count("hmax")) opt.hMax = req.number("hmax", 0.0);
    opt.denseSamples = clampedInt(req.number("dense", 80.0), 0, 4000);

    auto bindProgram = [&](PreparedReal& p, double t,
                           const std::vector<double>& state) {
        p.set("x", t);
        p.set("t", t);
        p.set("y", state.empty() ? 0.0 : state[0]);
        p.set("z", state.size() > 1 ? state[1] : 0.0);
        for (size_t i = 0; i < state.size(); ++i)
            p.set("y" + std::to_string(i + 1), state[i]);
    };
    numeric::RhsFn rhs = [&](double t, const std::vector<double>& state,
                             std::vector<double>& dy) {
        if (state.size() != static_cast<size_t>(n))
            return false;
        dy.assign(n, 0.0);
        for (int i = 0; i < n; ++i) {
            bindProgram(programs[i], t, state);
            bool ok = false;
            const double v = programs[i].eval(&ok);
            if (!ok || !std::isfinite(v)) return false;
            dy[i] = v;
        }
        return true;
    };

    std::vector<numeric::EventSpec> events;
    std::optional<PreparedReal> eventProgram;
    const std::string eventText = req.text("event", "");
    if (!eventText.empty()) {
        Ex ev;
        try {
            ev = parseExpr(eventText);
        } catch (const std::exception& e) {
            failFrom(r, e, "event");
            return r;
        }
        eventProgram.emplace(ev);
        if (!eventProgram->ok()) {
            failCode(r, "invalid_expression");
            return r;
        }
        numeric::EventSpec spec;
        spec.g = [&](double t, const std::vector<double>& state) {
            bindProgram(*eventProgram, t, state);
            bool ok = false;
            const double v = eventProgram->eval(&ok);
            return ok ? v : std::numeric_limits<double>::quiet_NaN();
        };
        spec.direction = clampedInt(req.number("event_dir", 0.0), -1, 1);
        spec.terminal = req.number("event_terminal", 0.0) != 0.0;
        spec.name = "g";
        events.push_back(spec);
    }

    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, x0, y0vec, xend, opt, events);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        if (tr.errorCode == "bad_interval" || tr.errorCode == "bad_arguments")
            r.errorCode = tr.errorCode;
        else
            r.errorCode = "evaluation_failed";
        r.errorDetail = tr.errorDetail;
        return r;
    }
    fillTrajectory(r, tr);
    const double tFinal = tr.t.empty() ? xend : tr.t.back();
    r.normalized = Sym("y' = F(x, y),  n = " + std::to_string(n));
    std::ostringstream finalText;
    for (int i = 0; i < n; ++i) {
        if (i) finalText << ", ";
        finalText << "y" << (i + 1) << "(" << numStr(tFinal) << ") = "
                   << numStr(tr.y.back()[i], 10);
    }
    r.solution = Sym(finalText.str());
    r.hasNumeric = true;
    r.numericValue = tr.y.back()[0];
    r.point = "x=" + numStr(tFinal);
    r.closedForm = false;
    r.numericOnly = true;
    r.method = tr.method;
    r.numericNote =
        "Adaptive numerical integration of an n-dimensional ODE system; the "
        "trajectory is the computed approximation.";
    addStep(r, "step.title.write_the_update_rule",
            Sym("y' = F(x, y),  n = " + std::to_string(n)),
            "step.note.start_from_x0_y0_and_advance_one_step_at_a_time");
    addStep(r, "step.title.read_the_final_value", Sym(finalText.str()), "", "",
            finalText.str());

    numeric::OdeNumOptions fine = opt;
    fine.rtol *= 0.1;
    fine.atol *= 0.1;
    fine.denseSamples = 0;
    numeric::OdeTrajectory ref =
        numeric::integrateOde(rhs, x0, y0vec, xend, fine, events);
    double diff = std::numeric_limits<double>::infinity();
    if (ref.ok && !ref.y.empty() && ref.y.back().size() == tr.y.back().size()) {
        diff = 0.0;
        for (int i = 0; i < n; ++i) {
            const double scale = 1.0 + std::fabs(tr.y.back()[i]);
            diff = std::max(diff, std::fabs(tr.y.back()[i] - ref.y.back()[i]) / scale);
        }
    }
    const bool refineOk = std::isfinite(diff) && diff < 100.0 * opt.rtol + 1e-9;
    addRawCheck(r, "refinement agreement", refineOk,
                "endpoint difference = " + numStr(diff, 6));
    addRawCheck(r, "initial condition matches",
                !tr.t.empty() && tr.t.front() == x0,
                "x(0) = " + numStr(tr.t.empty() ? 0.0 : tr.t.front()));
    bool finiteOk = !tr.y.empty();
    for (const auto& st : tr.y)
        for (double v : st)
            if (!std::isfinite(v)) finiteOk = false;
    addRawCheck(r, "trajectory is finite", finiteOk,
                "finite state at every accepted step");
    if (opt.method == "bdf2" || opt.method == "bdf" || tr.stiff)
        r.warnings.push_back("ode.w2");
    return r;
}

// Complex-valued ODE system z' = f(x, z) reduced to the real 2n-dimensional
// system (Re z, Im z) and integrated with the adaptive DOPRI5 core.  The
// answer is inherently numerical (closedForm = false, numericOnly = true).
Result numericOdeComplexTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "ode_complex", "x");
    std::vector<std::string> fTexts;
    if (req.strs.count("f1") || req.nums.count("f1")) {
        for (int i = 1; i <= 50; ++i) {
            const std::string key = "f" + std::to_string(i);
            if (!req.strs.count(key) && !req.nums.count(key)) break;
            fTexts.push_back(req.text(key, "0"));
        }
    } else {
        const std::string raw = req.listText("f", "");
        if (raw.empty()) {
            failCode(r, "bad_expression");
            return r;
        }
        fTexts = splitExpressionList(raw);
    }
    if (fTexts.empty() || fTexts.size() > 25) {
        failCode(r, "bad_arguments");
        return r;
    }
    const int n = (int)fTexts.size();
    std::vector<Ex> fields;
    fields.reserve(n);
    try {
        for (const auto& text : fTexts) fields.push_back(parseExpr(text));
    } catch (const std::exception& e) {
        failFrom(r, e, "complex ode");
        return r;
    }
    auto parseComplexList = [&](const std::string& raw,
                                std::vector<std::complex<double>>& out) {
        out.clear();
        std::string s = trim(raw);
        while (s.size() >= 2 && s.front() == '[' && s.back() == ']')
            s = trim(s.substr(1, s.size() - 2));
        const auto parts = splitExpressionList(s);
        for (const auto& part : parts) {
            if (part.empty()) continue;
            bool ok = false;
            try {
                const Ex e = parseExpr(part);
                const auto z = evalComplex(e, {}, &ok);
                if (!ok || !std::isfinite(z.real()) || !std::isfinite(z.imag()))
                    return false;
                out.push_back(z);
            } catch (...) {
                return false;
            }
        }
        return !out.empty();
    };
    std::string z0Text = req.listText("z0", "");
    if (z0Text.empty()) z0Text = req.listText("y0", "1");
    std::vector<std::complex<double>> z0;
    if (!parseComplexList(z0Text, z0)) {
        failCode(r, "bad_arguments");
        return r;
    }
    if ((int)z0.size() != n) {
        failCode(r, "bad_arguments");
        return r;
    }
    const double x0 = req.number("x0", req.number("t0", 0.0));
    const double xend = req.number("xend", req.number("tend",
                    req.number("x1", req.number("t1", 1.0))));
    if (!std::isfinite(x0) || !std::isfinite(xend) || xend == x0) {
        failCode(r, "bad_interval");
        return r;
    }
    numeric::OdeNumOptions opt;
    const double rtolIn = req.number("rtol", 1e-6);
    const double atolIn = req.number("atol", 1e-9);
    if (!std::isfinite(rtolIn) || !std::isfinite(atolIn) || rtolIn <= 0.0 ||
        atolIn <= 0.0) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.rtol = rtolIn;
    opt.atol = atolIn;
    const std::string method = req.text("method", "auto");
    if (!(method == "auto" || method == "dopri5" || method == "dop853" ||
          method == "bdf" || method == "bdf2" || method == "stiff" ||
          method == "radau")) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.method = method == "stiff" ? "bdf" : method;
    opt.denseSamples = clampedInt(req.number("dense", 0.0), 0, 4000);

    std::vector<double> y0Real(2 * n, 0.0);
    for (int k = 0; k < n; ++k) {
        y0Real[2 * k] = z0[k].real();
        y0Real[2 * k + 1] = z0[k].imag();
    }
    auto rhs = [&](double t, const std::vector<double>& state,
                   std::vector<double>& dy) {
        if ((int)state.size() != 2 * n) return false;
        dy.assign(2 * n, 0.0);
        std::map<std::string, std::complex<double>> vars;
        vars["x"] = std::complex<double>(t, 0.0);
        vars["t"] = std::complex<double>(t, 0.0);
        for (int k = 0; k < n; ++k) {
            const std::complex<double> zk(state[2 * k], state[2 * k + 1]);
            vars["z" + std::to_string(k + 1)] = zk;
            vars["y" + std::to_string(k + 1)] = zk;
            if (n == 1) {
                vars["z"] = zk;
                vars["y"] = zk;
            }
        }
        for (int i = 0; i < n; ++i) {
            bool ok = false;
            const auto value = evalComplex(fields[i], vars, &ok);
            if (!ok || !std::isfinite(value.real()) ||
                !std::isfinite(value.imag()))
                return false;
            dy[2 * i] = value.real();
            dy[2 * i + 1] = value.imag();
        }
        return true;
    };
    numeric::OdeTrajectory tr =
        numeric::integrateOde(rhs, x0, y0Real, xend, opt);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        r.errorCode = (tr.errorCode == "bad_interval" ||
                       tr.errorCode == "bad_arguments")
                          ? tr.errorCode
                          : "evaluation_failed";
        r.errorDetail = tr.errorDetail;
        return r;
    }
    fillTrajectory(r, tr);
    const double tFinal = tr.t.empty() ? xend : tr.t.back();
    const auto complexAt = [&](const std::vector<double>& st, int k) {
        return std::complex<double>(st[2 * k], st[2 * k + 1]);
    };
    std::ostringstream finalText;
    for (int k = 0; k < n; ++k) {
        if (k) finalText << ",  ";
        finalText << (n == 1 ? "z" : "z" + std::to_string(k + 1)) << "("
                   << numStr(tFinal, 8) << ") = "
                   << linalg_adv::complexNumberText(
                          complexAt(tr.y.back(), k), 8, 0.0);
    }
    r.solution = Sym(finalText.str());
    r.hasNumeric = true;
    r.numericValue = tr.y.back()[0];
    r.point = "x=" + numStr(tFinal);
    r.closedForm = false;
    r.numericOnly = true;
    r.method = tr.method;
    r.numericNote =
        "Adaptive numerical integration of the complex ODE system split into "
        "real and imaginary parts.";
    addStep(r, "step.title.write_the_complex_system",
            Sym("z' = f(x, z),  n = " + std::to_string(n)),
            "step.note.complex_system_is_split_into_real_and_imaginary_parts");
    addStep(r, "step.title.read_the_final_value", Sym(finalText.str()));

    // Initial state check.
    bool initOk = !tr.y.empty() && tr.t.front() == x0;
    double initErr = 0.0;
    if (initOk && (int)tr.y.front().size() == 2 * n) {
        for (int i = 0; i < 2 * n; ++i)
            initErr = std::max(initErr, std::fabs(tr.y.front()[i] - y0Real[i]));
        initOk = initErr <= 1e-12;
    } else {
        initOk = false;
    }
    addCheck(r, "check.complex_initial_state_matches", initOk, "", "",
             "||z(t0) - z0|| = " + numStr(initErr, 6));

    // Trajectory finiteness check.
    bool finiteOk = !tr.y.empty();
    for (const auto& st : tr.y)
        for (double v : st)
            if (!std::isfinite(v)) finiteOk = false;
    addCheck(r, "check.complex_trajectory_is_finite", finiteOk, "", "",
             "all accepted states are finite");

    // Refinement check: halve the tolerance and compare endpoints.
    numeric::OdeNumOptions fine = opt;
    fine.rtol *= 0.1;
    fine.atol *= 0.1;
    fine.denseSamples = 0;
    numeric::OdeTrajectory ref =
        numeric::integrateOde(rhs, x0, y0Real, xend, fine);
    double diff = std::numeric_limits<double>::infinity();
    if (ref.ok && !ref.y.empty() && ref.y.back().size() == tr.y.back().size()) {
        diff = 0.0;
        for (int i = 0; i < 2 * n; ++i) {
            const double scale = 1.0 + std::fabs(tr.y.back()[i]);
            diff = std::max(diff, std::fabs(tr.y.back()[i] - ref.y.back()[i]) /
                                      scale);
        }
    }
    const bool refineOk = std::isfinite(diff) && diff < 100.0 * opt.rtol + 1e-9;
    addCheck(r, "check.complex_refinement_agrees", refineOk, "", "",
             "endpoint relative difference = " + numStr(diff, 6));
    if (opt.method == "bdf2" || opt.method == "bdf" || tr.stiff)
        r.warnings.push_back("ode.w2");
    return r;
}

Result numericDaeTopic(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "ode_dae", "x");
    std::vector<std::string> fTexts;
    if (req.strs.count("f1") || req.nums.count("f1")) {
        for (int i = 1; i <= 50; ++i) {
            const std::string key = "f" + std::to_string(i);
            if (!req.strs.count(key) && !req.nums.count(key)) break;
            fTexts.push_back(req.text(key, "0"));
        }
    } else if (req.strs.count("f") || req.nums.count("f")) {
        fTexts = splitExpressionList(req.listText("f", ""));
    } else {
        fTexts = {"cos(x) - y", "z - sin(x)"};
    }
    if (fTexts.empty() || fTexts.size() > 50) {
        failCode(r, "bad_arguments");
        return r;
    }
    const int n = static_cast<int>(fTexts.size());
    std::vector<Ex> fields;
    fields.reserve(n);
    try {
        for (const auto& text : fTexts) fields.push_back(parseExpr(text));
    } catch (const std::exception& e) {
        failFrom(r, e, "dae");
        return r;
    }
    std::vector<PreparedReal> programs;
    programs.reserve(n);
    for (const auto& field : fields) {
        PreparedReal p(field);
        if (!p.ok()) {
            failCode(r, "bad_expression");
            return r;
        }
        programs.push_back(std::move(p));
    }

    std::vector<std::vector<double>> M;
    const std::string massDefault = n == 2 ? "1,0;0,0" : "";
    if (!parseMatrix2(req.matrixText("mass", massDefault), M) ||
        static_cast<int>(M.size()) != n) {
        failCode(r, "bad_matrix");
        return r;
    }
    for (const auto& row : M) {
        if (static_cast<int>(row.size()) != n) {
            failCode(r, "bad_matrix");
            return r;
        }
    }

    const double x0 = req.number("x0", 0.0);
    const double xend = req.number("xend", 2.0);
    std::vector<double> y0vec;
    {
        const std::string y0Raw = req.listText("y0", "");
        if (!y0Raw.empty()) {
            std::vector<double> parsed;
            if (!parseNumberList(y0Raw, parsed)) {
                failCode(r, "bad_arguments");
                return r;
            }
            if (static_cast<int>(parsed.size()) == n) y0vec = parsed;
            else if (!(n == 2 && parsed.size() == 1)) {
                failCode(r, "bad_arguments");
                return r;
            }
        }
        if (y0vec.empty()) {
            std::vector<double> indexed;
            bool allIndexed = true;
            for (int i = 1; i <= n; ++i) {
                bool found = false;
                double value = 0.0;
                const std::string keys[] = {"y0_" + std::to_string(i),
                                            "y" + std::to_string(i) + "_0"};
                for (const auto& key : keys) {
                    if (req.nums.count(key)) {
                        value = req.number(key, 0.0);
                        found = true;
                        break;
                    }
                }
                if (!found || !std::isfinite(value)) {
                    allIndexed = false;
                    break;
                }
                indexed.push_back(value);
            }
            if (allIndexed && static_cast<int>(indexed.size()) == n) {
                y0vec = indexed;
            } else if (n == 2) {
                y0vec = {req.number("y0", 0.0), req.number("z0", 0.0)};
            } else if (n == 1) {
                y0vec = {req.number("y0", 0.0)};
            } else {
                failCode(r, "bad_arguments");
                return r;
            }
        }
    }
    for (double v : y0vec) {
        if (!std::isfinite(v)) {
            failCode(r, "bad_arguments");
            return r;
        }
    }
    if (!std::isfinite(x0) || !std::isfinite(xend) || xend == x0) {
        failCode(r, "bad_interval");
        return r;
    }

    auto bindProgram = [&](PreparedReal& p, double t,
                           const std::vector<double>& state) {
        p.set("x", t);
        p.set("t", t);
        p.set("y", state.empty() ? 0.0 : state[0]);
        p.set("z", state.size() > 1 ? state[1] : 0.0);
        for (size_t i = 0; i < state.size(); ++i)
            p.set("y" + std::to_string(i + 1), state[i]);
    };
    numeric::RhsFn rhs = [&](double t, const std::vector<double>& y,
                             std::vector<double>& out) {
        if (static_cast<int>(y.size()) != n) return false;
        out.assign(n, 0.0);
        for (int i = 0; i < n; ++i) {
            bindProgram(programs[i], t, y);
            bool ok = false;
            const double v = programs[i].eval(&ok);
            if (!ok || !std::isfinite(v)) return false;
            out[i] = v;
        }
        return true;
    };
    numeric::OdeNumOptions opt;
    const double drtol = req.number("rtol", 1e-6);
    const double datol = req.number("atol", 1e-9);
    if (!std::isfinite(drtol) || !std::isfinite(datol) || drtol <= 0.0 ||
        datol <= 0.0) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.rtol = drtol;
    opt.atol = datol;
    const std::string dmethod = req.text("method", "bdf");
    if (!(dmethod == "auto" || dmethod == "bdf" || dmethod == "bdf2" ||
          dmethod == "stiff" || dmethod == "radau")) {
        failCode(r, "bad_arguments");
        return r;
    }
    opt.method = dmethod == "stiff" ? "bdf" : dmethod;
    opt.denseSamples = clampedInt(req.number("dense", 80.0), 0, 4000);
    numeric::OdeTrajectory tr =
        numeric::integrateDae(M, rhs, x0, y0vec, xend, opt);
    if (!tr.ok) {
        r.ok = false;
        r.verified = false;
        if (tr.errorCode.empty())
            r.errorCode = "evaluation_failed";
        else if (tr.errorCode == "bad_mass_matrix")
            r.errorCode = "bad_matrix";
        else if (tr.errorCode == "bad_interval" ||
                 tr.errorCode == "bad_arguments")
            r.errorCode = tr.errorCode;
        else
            r.errorCode = "evaluation_failed";
        r.errorDetail = tr.errorDetail;
        return r;
    }
    auto componentName = [](int i) {
        if (i == 0) return std::string("y");
        if (i == 1) return std::string("z");
        return "y" + std::to_string(i + 1);
    };
    fillTrajectory(r, tr);
    const std::vector<double>& last = tr.y.back();
    std::string finalText;
    for (int i = 0; i < n; ++i) {
        if (i) finalText += ", ";
        finalText += componentName(i) + "(" + numStr(xend) + ") = " +
                     numStr(last[i]);
    }
    r.normalized = Sym("M y' = F(x, y)");
    r.solution = Sym(finalText);
    r.hasNumeric = true;
    r.numericValue = last[0];
    r.closedForm = false;
    r.numericOnly = true;
    r.method = tr.method;
    r.numericNote = tr.method == "radau"
                        ? "Index-1 DAE integrated with adaptive Radau IIA."
                        : "Index-1 DAE integrated with adaptive BDF1-5.";
    r.point = "x=" + numStr(xend);
    addStep(r, "step.title.write_the_system",
            Sym("M y' = F,  M = [" + req.matrixText("mass", massDefault) + "]"));
    addStep(r, "step.title.read_the_final_value", Sym(finalText));
    addRawCheck(r, "initial condition matches",
                !tr.t.empty() && tr.t.front() == x0,
                "x = " + numStr(tr.t.empty() ? 0.0 : tr.t.front()));
    // Algebraic residual on every row where the mass matrix has a zero row.
    for (int row = 0; row < n; ++row) {
        bool zeroRow = true;
        for (int col = 0; col < n; ++col) {
            if (std::fabs(M[row][col]) > 1e-14) zeroRow = false;
        }
        if (!zeroRow) continue;
        bindProgram(programs[row], xend, last);
        bool evalOk = false;
        const double alg = programs[row].eval(&evalOk);
        const bool algOk =
            evalOk && std::isfinite(alg) && std::fabs(alg) < 1e-5;
        addRawCheck(r, "algebraic constraint holds", algOk,
                    "f" + std::to_string(row + 1) + " at endpoint = " +
                        numStr(alg, 6));
    }
    addRawCheck(r, "trajectory is finite",
                std::all_of(last.begin(), last.end(),
                            [](double v) { return std::isfinite(v); }),
                "finite endpoint state");
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode

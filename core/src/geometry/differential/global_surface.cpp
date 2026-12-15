// Infinit Lab — surface geometry workbenches: global_surface implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/differential/internal.hpp"

namespace ode {

using namespace geometry_surf_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_surf_detail {

// ------------------------------------------------- global surface theory
Result geomGlobalSurfaceTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const std::string mode = req.text("case", "gauss_bonnet");

    if (mode == "gauss_bonnet") {
        const Ex u1 = geom::parseCoord(req, "u1", "0");
        const Ex u2 = geom::parseCoord(req, "u2", "pi");
        const Ex v1 = geom::parseCoord(req, "v1", "0");
        const Ex v2 = geom::parseCoord(req, "v2", "2*pi");
        bool ok = false;
        const int chi =
            geom::integerValue(geom::parseCoord(req, "chi", "2"), &ok);
        if (!ok) {
            geom::failCode(r, "geom_bad_parameter", "chi");
            return r;
        }
        int samples = geom::integerValue(
            geom::parseCoord(req, "samples", "64"), &ok);
        if (!ok || samples < 4 || samples > 4000) {
            geom::failCode(r, "geom_bad_parameter", "samples");
            return r;
        }
        if (samples % 2 != 0) ++samples;

        Local L;
        if (!buildLocalSymbolic(s, &L, r)) return r;
        const Ex K = gaussianCurvature(L);
        const Ex integrand = simplifyStrong(Mul(K, Sqrt(L.W)));
        CompiledUV f;
        if (!f.compile(integrand)) {
            geom::failCode(r, "geom_bad_expression", "curvature integrand");
            return r;
        }

        bool okU1 = false, okU2 = false, okV1 = false, okV2 = false;
        const double a = geom::realValue(u1, &okU1);
        const double b = geom::realValue(u2, &okU2);
        const double c = geom::realValue(v1, &okV1);
        const double d = geom::realValue(v2, &okV2);
        if (!okU1 || !okU2 || !okV1 || !okV2 || !(b > a) || !(d > c)) {
            geom::failCode(r, "geom_bad_parameter", "parameter domain");
            return r;
        }

        double total = 0.0;
        if (!simpson2d(f, a, b, c, d, samples, &total)) {
            geom::failCode(r, "geom_gauss_bonnet_numeric_failure",
                           "curvature integrand");
            return r;
        }

        const double expected =
            2.0 * geom::kPi * static_cast<double>(chi);
        const double tolerance =
            1e-4 * std::max(1.0, std::fabs(expected));
        const bool matches = std::fabs(total - expected) <= tolerance;

        geom::addStep(
            r, "step.title.geom_gauss_bonnet",
            Sym("K = " + toPlain(K) + ", dA = sqrt(EG - F^2) du dv"),
            "step.note.geom_gauss_bonnet");
        geom::addStep(
            r, "step.title.geom_gauss_bonnet_integral",
            Sym("integral = " + geom::decimalText(total, 8)),
            "step.note.geom_gauss_bonnet_integral");

        r.solution =
            Sym("total_curvature = " + geom::decimalText(total, 8));
        r.functions.push_back("total_curvature ~ " +
                              geom::decimalText(total, 8));
        r.functions.push_back(
            "expected = " + toPlain(Mul(Num(2 * chi), Sym("pi"))));
        r.functions.push_back("difference ~ " +
                              geom::decimalText(total - expected, 8));
        r.functions.push_back("chi = " + std::to_string(chi));
        r.functions.push_back("K = " + toPlain(K));
        r.functions.push_back("samples = " + std::to_string(samples));
        r.closedForm = false;
        r.warnings.push_back("warning.geom_gauss_bonnet_numeric");
        addCheck(r, "check.geom_gauss_bonnet", matches, "", "",
                 "integral K dA = 2 pi chi");
        return r;
    }

    if (mode == "parallel_transport") {
        bool ok = true;
        bool foreignSymbol = false;
        const Ex cu =
            parseCurveExpr(req, "curve_u", "pi/3", &ok, &foreignSymbol);
        if (!ok) {
            geom::failCode(r,
                           foreignSymbol ? "geom_curve_parameter"
                                         : "geom_bad_expression",
                           req.text("curve_u"));
            return r;
        }
        const Ex cv =
            parseCurveExpr(req, "curve_v", "t", &ok, &foreignSymbol);
        if (!ok) {
            geom::failCode(r,
                           foreignSymbol ? "geom_curve_parameter"
                                         : "geom_bad_expression",
                           req.text("curve_v"));
            return r;
        }
        const Ex t0 = geom::parseCoord(req, "t0", "0");
        const Ex t1 = geom::parseCoord(req, "t1", "2*pi");
        const Ex au = geom::parseCoord(req, "vector_u", "0");
        const Ex av = geom::parseCoord(req, "vector_v", "1");
        int steps = geom::integerValue(
            geom::parseCoord(req, "steps", "480"), &ok);
        if (!ok || steps < 8 || steps > 20000) {
            geom::failCode(r, "geom_bad_parameter", "steps");
            return r;
        }

        bool okA = false, okB = false, okT0 = false, okT1 = false;
        const double a0 = geom::realValue(au, &okA);
        const double b0 = geom::realValue(av, &okB);
        const double t0v = geom::realValue(t0, &okT0);
        const double t1v = geom::realValue(t1, &okT1);
        if (!okA || !okB || !okT0 || !okT1 || !(t1v > t0v)) {
            geom::failCode(r, "geom_bad_parameter", "transport data");
            return r;
        }
        if (std::fabs(a0) <= 1e-14 && std::fabs(b0) <= 1e-14) {
            geom::failCode(r, "geom_degenerate_direction", "initial vector");
            return r;
        }

        Metric m;
        buildMetric(s, &m);
        CompiledUV g000, g001, g011, g100, g101, g111;
        CompiledUV Ef, Ff, Gf, Wf;
        CompiledUV rux, ruy, ruz, rvx, rvy, rvz, px, py, pz;
        CompiledT cuF, cvF, duF, dvF;
        const Ex du = simplifyStrong(diff(cu, "t"));
        const Ex dv = simplifyStrong(diff(cv, "t"));
        const bool compiled =
            g000.compile(m.gamma[0][0][0]) &&
            g001.compile(m.gamma[0][0][1]) &&
            g011.compile(m.gamma[0][1][1]) &&
            g100.compile(m.gamma[1][0][0]) &&
            g101.compile(m.gamma[1][0][1]) &&
            g111.compile(m.gamma[1][1][1]) && Ef.compile(m.E) &&
            Ff.compile(m.F) && Gf.compile(m.G) && Wf.compile(m.W) &&
            rux.compile(diff(s.x, kU)) && ruy.compile(diff(s.y, kU)) &&
            ruz.compile(diff(s.z, kU)) && rvx.compile(diff(s.x, kV)) &&
            rvy.compile(diff(s.y, kV)) && rvz.compile(diff(s.z, kV)) &&
            px.compile(s.x) && py.compile(s.y) && pz.compile(s.z) &&
            cuF.compile(cu) && cvF.compile(cv) && duF.compile(du) &&
            dvF.compile(dv);
        if (!compiled) {
            geom::failCode(r, "geom_bad_expression", "transport data");
            return r;
        }

        struct TransportResult {
            bool ok = false;
            double drift = 0.0;
            std::array<double, 2> final{};
        };
        auto transport = [&](double xu, double xv) -> TransportResult {
            TransportResult out;
            const double h = (t1v - t0v) / static_cast<double>(steps);
            std::array<double, 2> x{xu, xv};
            bool valid = true;
            const double u0c = cuF.eval(t0v, &valid);
            const double v0c = cvF.eval(t0v, &valid);
            const double E0 = Ef.eval(u0c, v0c, &valid);
            const double F0 = Ff.eval(u0c, v0c, &valid);
            const double G0 = Gf.eval(u0c, v0c, &valid);
            if (!valid) return out;
            const double norm0 = E0 * x[0] * x[0] +
                                 2.0 * F0 * x[0] * x[1] +
                                 G0 * x[1] * x[1];
            if (!(norm0 > 0.0) || !std::isfinite(norm0)) return out;
            for (int step = 0; step < steps; ++step) {
                const double t = t0v + h * step;
                auto rhs = [&](double tt, const std::array<double, 2>& y,
                               std::array<double, 2>* dy) {
                    bool good = true;
                    const double uu = cuF.eval(tt, &good);
                    const double vv = cvF.eval(tt, &good);
                    const double ud = duF.eval(tt, &good);
                    const double vd = dvF.eval(tt, &good);
                    const double g0 = g000.eval(uu, vv, &good);
                    const double g1 = g001.eval(uu, vv, &good);
                    const double g2 = g011.eval(uu, vv, &good);
                    const double g3 = g100.eval(uu, vv, &good);
                    const double g4 = g101.eval(uu, vv, &good);
                    const double g5 = g111.eval(uu, vv, &good);
                    if (!good) return false;
                    (*dy)[0] = -(g0 * ud + g1 * vd) * y[0] -
                               (g1 * ud + g2 * vd) * y[1];
                    (*dy)[1] = -(g3 * ud + g4 * vd) * y[0] -
                               (g4 * ud + g5 * vd) * y[1];
                    return std::isfinite((*dy)[0]) &&
                           std::isfinite((*dy)[1]);
                };
                std::array<double, 2> k1{}, k2{}, k3{}, k4{}, yt{};
                if (!rhs(t, x, &k1)) return out;
                for (int i = 0; i < 2; ++i) yt[i] = x[i] + 0.5 * h * k1[i];
                if (!rhs(t + 0.5 * h, yt, &k2)) return out;
                for (int i = 0; i < 2; ++i) yt[i] = x[i] + 0.5 * h * k2[i];
                if (!rhs(t + 0.5 * h, yt, &k3)) return out;
                for (int i = 0; i < 2; ++i) yt[i] = x[i] + h * k3[i];
                if (!rhs(t + h, yt, &k4)) return out;
                for (int i = 0; i < 2; ++i) {
                    x[i] += h * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] +
                                 k4[i]) / 6.0;
                }
                if (!std::isfinite(x[0]) || !std::isfinite(x[1])) return out;
                const double tt = t0v + h * (step + 1);
                const double uu = cuF.eval(tt, &valid);
                const double vv = cvF.eval(tt, &valid);
                const double E = Ef.eval(uu, vv, &valid);
                const double F = Ff.eval(uu, vv, &valid);
                const double G = Gf.eval(uu, vv, &valid);
                if (!valid) return out;
                const double norm = E * x[0] * x[0] +
                                    2.0 * F * x[0] * x[1] +
                                    G * x[1] * x[1];
                if (!(norm > 0.0) || !std::isfinite(norm)) return out;
                out.drift = std::max(out.drift,
                                     std::fabs(norm - norm0) / norm0);
            }
            out.ok = true;
            out.final = x;
            return out;
        };

        const TransportResult first = transport(a0, b0);
        const TransportResult second = transport(-b0, a0);
        if (!first.ok || !second.ok) {
            geom::failCode(r, "geom_transport_numeric_failure", "RK4");
            return r;
        }

        auto pointAt = [&](double t, std::array<double, 3>* out) {
            bool valid = true;
            const double uu = cuF.eval(t, &valid);
            const double vv = cvF.eval(t, &valid);
            (*out)[0] = px.eval(uu, vv, &valid);
            (*out)[1] = py.eval(uu, vv, &valid);
            (*out)[2] = pz.eval(uu, vv, &valid);
            return valid && std::isfinite((*out)[0]) &&
                   std::isfinite((*out)[1]) && std::isfinite((*out)[2]);
        };
        auto vectorAt = [&](double t, double xu, double xv,
                            std::array<double, 3>* out) {
            bool valid = true;
            const double uu = cuF.eval(t, &valid);
            const double vv = cvF.eval(t, &valid);
            const double ax = rux.eval(uu, vv, &valid);
            const double ay = ruy.eval(uu, vv, &valid);
            const double az = ruz.eval(uu, vv, &valid);
            const double bx = rvx.eval(uu, vv, &valid);
            const double by = rvy.eval(uu, vv, &valid);
            const double bz = rvz.eval(uu, vv, &valid);
            if (!valid) return false;
            (*out)[0] = xu * ax + xv * bx;
            (*out)[1] = xu * ay + xv * by;
            (*out)[2] = xu * az + xv * bz;
            return std::isfinite((*out)[0]) &&
                   std::isfinite((*out)[1]) &&
                   std::isfinite((*out)[2]);
        };

        std::array<double, 3> p0{}, p1{}, v0{}, v1{};
        if (!pointAt(t0v, &p0) || !pointAt(t1v, &p1) ||
            !vectorAt(t0v, a0, b0, &v0) ||
            !vectorAt(t1v, first.final[0], first.final[1], &v1)) {
            geom::failCode(r, "geom_transport_numeric_failure", "endpoint");
            return r;
        }
        const double dx = p1[0] - p0[0];
        const double dy = p1[1] - p0[1];
        const double dz = p1[2] - p0[2];
        const double closure = std::sqrt(dx * dx + dy * dy + dz * dz);
        const double scale =
            std::max(1.0, std::sqrt(p0[0] * p0[0] + p0[1] * p0[1] +
                                    p0[2] * p0[2]));
        const bool closed = closure <= 1e-7 * scale;

        double holonomy = 0.0;
        bool holonomyOk = true;
        if (closed) {
            // The transported vector lives in the tangent basis at the end of
            // the loop; a periodic parametrisation identifies that basis with
            // the one at t0, so the final metric measures both vectors.
            bool valid = true;
            const double uu = cuF.eval(t1v, &valid);
            const double vv = cvF.eval(t1v, &valid);
            const double E = Ef.eval(uu, vv, &valid);
            const double F = Ff.eval(uu, vv, &valid);
            const double G = Gf.eval(uu, vv, &valid);
            const double W = Wf.eval(uu, vv, &valid);
            if (!valid || !(W > 0.0)) {
                geom::failCode(r, "geom_singular_surface",
                               "holonomy base point");
                return r;
            }
            const double rootW = std::sqrt(W);
            auto angle = [&](double a, double b, double aT, double bT) {
                const double cross = a * bT - b * aT;
                const double dot = E * a * aT +
                                   F * (a * bT + b * aT) +
                                   G * b * bT;
                return std::atan2(cross * rootW, dot);
            };
            holonomy = angle(a0, b0, first.final[0], first.final[1]);
            const double secondAngle =
                angle(-b0, a0, second.final[0], second.final[1]);
            double difference = holonomy - secondAngle;
            while (difference > geom::kPi) difference -= 2.0 * geom::kPi;
            while (difference < -geom::kPi) difference += 2.0 * geom::kPi;
            holonomyOk = std::fabs(difference) <= 1e-4;
        }

        auto triple = [](const std::array<double, 3>& p) {
            return "(" + geom::decimalText(p[0], 6) + ", " +
                   geom::decimalText(p[1], 6) + ", " +
                   geom::decimalText(p[2], 6) + ")";
        };
        auto length = [](const std::array<double, 3>& p) {
            return std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        };

        geom::addStep(
            r, "step.title.geom_parallel_transport",
            Sym("dX^k/dt + Gamma^k_ij (d gamma^i/dt) X^j = 0"),
            "step.note.geom_parallel_transport");
        geom::addStep(
            r, "step.title.geom_parallel_transport_path",
            Sym("gamma(t) = (u(t), v(t)), t in [t0, t1]"),
            "step.note.geom_parallel_transport_path");

        r.solution =
            Sym(closed
                    ? "holonomy = " +
                          geom::decimalText(holonomy * 180.0 / geom::kPi,
                                            6) +
                          " deg"
                    : "transport = numeric");
        r.functions.push_back("closed = " +
                              std::string(closed ? "yes" : "no"));
        r.functions.push_back("vector_initial = " + triple(v0));
        r.functions.push_back("vector_final = " + triple(v1));
        r.functions.push_back("norm_initial ~ " +
                              geom::decimalText(length(v0), 8));
        r.functions.push_back("norm_final ~ " +
                              geom::decimalText(length(v1), 8));
        r.functions.push_back(
            "norm_drift ~ " + geom::decimalText(first.drift, 8));
        if (closed) {
            r.functions.push_back(
                "holonomy ~ " +
                geom::decimalText(holonomy * 180.0 / geom::kPi, 6) +
                " deg");
        }
        r.closedForm = false;
        r.warnings.push_back("warning.geom_transport_numeric");
        addCheck(r, "check.geom_transport_norm",
                 std::max(first.drift, second.drift) <= 1e-4, "", "",
                 "max relative norm drift = " +
                     geom::decimalText(std::max(first.drift, second.drift),
                                       3));
        if (closed) {
            addCheck(r, "check.geom_transport_holonomy", holonomyOk, "", "",
                     "two independent initial vectors agree");
        }
        return r;
    }

    if (mode == "minimal_surface") {
        const Ex u1 = geom::parseCoord(req, "u1", "0");
        const Ex u2 = geom::parseCoord(req, "u2", "pi");
        const Ex v1 = geom::parseCoord(req, "v1", "0");
        const Ex v2 = geom::parseCoord(req, "v2", "2*pi");
        bool okU1 = false, okU2 = false, okV1 = false, okV2 = false;
        const double a = geom::realValue(u1, &okU1);
        const double b = geom::realValue(u2, &okU2);
        const double c = geom::realValue(v1, &okV1);
        const double d = geom::realValue(v2, &okV2);
        if (!okU1 || !okU2 || !okV1 || !okV2 || !(b > a) || !(d > c)) {
            geom::failCode(r, "geom_bad_parameter", "parameter domain");
            return r;
        }

        Local L;
        if (!buildLocalSymbolic(s, &L, r)) return r;
        const Ex K = gaussianCurvature(L);
        const Ex H = meanCurvature(L);
        CompiledUV Hf;
        if (!Hf.compile(H)) {
            geom::failCode(r, "geom_bad_expression", "mean curvature");
            return r;
        }

        const int grid = 9;
        double maxAbsH = 0.0;
        int finite = 0;
        bool foundNonzero = false;
        for (int i = 1; i < grid; ++i) {
            const double uu = a + (b - a) * i / grid;
            for (int j = 1; j < grid; ++j) {
                const double vv = c + (d - c) * j / grid;
                bool valid = false;
                const double value = Hf.eval(uu, vv, &valid);
                if (!valid) continue;
                ++finite;
                maxAbsH = std::max(maxAbsH, std::fabs(value));
                if (std::fabs(value) > 1e-7) foundNonzero = true;
            }
        }
        if (finite == 0) {
            geom::failCode(r, "geom_minimal_numeric_failure", "H samples");
            return r;
        }
        const bool exactZero = geom::isZeroEx(H);
        const bool minimal = exactZero || !foundNonzero;
        r.closedForm = exactZero || foundNonzero;
        if (!r.closedForm) {
            r.warnings.push_back("warning.geom_minimal_numeric");
        }

        const Ex numerator =
            simplifyStrong(Add({Mul(L.A, L.G),
                                Mul(Num(-2), Mul(L.B, L.F)),
                                Mul(L.C, L.E)}));
        const Ex scaled =
            simplifyStrong(Mul(Mul(Num(2),
                                   Pow(L.W, Num(Rational(3, 2)))),
                               H));
        const Ex definitionResidual =
            simplifyStrong(Add({scaled, Mul(Num(-1), numerator)}));
        const bool definitionOk =
            geom::isZeroEx(definitionResidual) ||
            numericallyZero(definitionResidual, {kU, kV}, 12, 1e-7);

        geom::addStep(r, "step.title.geom_minimal_surface",
                      Sym("H = (A G - 2 B F + C E) / (2 W^(3/2))"),
                      "step.note.geom_minimal_surface");
        if (s.graph) {
            const Ex fu = simplifyStrong(diff(s.z, kU));
            const Ex fv = simplifyStrong(diff(s.z, kV));
            const Ex fuu = simplifyStrong(diff(fu, kU));
            const Ex fuv = simplifyStrong(diff(fu, kV));
            const Ex fvv = simplifyStrong(diff(fv, kV));
            const Ex pde = simplifyStrong(
                Add({Mul(Add({Num(1), Mul(fv, fv)}), fuu),
                     Mul(Num(-2), Mul(Mul(fu, fv), fuv)),
                     Mul(Add({Num(1), Mul(fu, fu)}), fvv)}));
            geom::addStep(
                r, "step.title.geom_minimal_equation",
                Sym("(1 + f_v^2) f_uu - 2 f_u f_v f_uv + (1 + f_u^2) f_vv = 0"),
                "step.note.geom_minimal_equation");
            r.functions.push_back("minimal_equation = " + toPlain(pde) +
                                  " = 0");
            const Ex scale = Mul(
                Num(2),
                Pow(Add({Num(1), Mul(fu, fu), Mul(fv, fv)}),
                    Num(Rational(3, 2))));
            const Ex graphResidual =
                simplifyStrong(Add({Mul(scale, H), Mul(Num(-1), pde)}));
            const bool graphOk =
                geom::isZeroEx(graphResidual) ||
                numericallyZero(graphResidual, {kU, kV}, 12, 1e-7);
            addCheck(r, "check.geom_minimal_equation", graphOk, "", "",
                     "2 (1 + f_u^2 + f_v^2)^(3/2) H = "
                     "(1 + f_v^2) f_uu - 2 f_u f_v f_uv + "
                     "(1 + f_u^2) f_vv");
        } else {
            r.functions.push_back("minimal_equation = " +
                                  toPlain(numerator) + " = 0");
        }

        r.solution =
            Sym(std::string("minimal = ") + (minimal ? "yes" : "no"));
        r.functions.push_back("minimal = " +
                              std::string(minimal ? "yes" : "no"));
        r.functions.push_back("H = " + toPlain(H));
        r.functions.push_back("K = " + toPlain(K));
        r.functions.push_back("max_abs_H ~ " +
                              geom::decimalText(maxAbsH, 8));
        addCheck(r, "check.geom_minimal_definition", definitionOk, "", "",
                 "2 W^(3/2) H = A G - 2 B F + C E");
        const bool classificationConsistent =
            minimal ? (maxAbsH <= 1e-6) : (maxAbsH > 1e-9);
        addCheck(r, "check.geom_minimal_classification",
                 classificationConsistent, "", "",
                 minimal ? "all sampled H are zero"
                         : "a sampled H is nonzero");
        return r;
    }

    geom::failCode(r, "geom_unknown_case", mode);
    return r;
}

} // namespace geometry_surf_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode

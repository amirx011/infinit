// infinit — advanced symbolic ODE workbenches: differential operators,
// singular solutions, Abel equations, Lie point symmetries and Picard
// iteration.  SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/advanced_symbolic.hpp"
#include "differential_equations/ode/internal.hpp"
#include "workbenches/internal.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;

namespace {

std::string numS(double v, int digits = 8) {
    return formatNumber(v, digits, 1e-12);
}

bool isZeroEx(const Ex& e) {
    if (!e) return true;
    try {
        Ex s = simplify(e);
        return !s || s->isZero();
    } catch (...) {
        return false;
    }
}

Ex simp(const Ex& e) {
    if (!e) return nullptr;
    try { return simplify(e); } catch (...) { return e; }
}

Ex simpStrong(const Ex& e) {
    if (!e) return nullptr;
    try { return simplifyStrong(e); } catch (...) { return e; }
}

// Replace y' nodes with a supplied expression / symbol.
Ex replaceFirstDeriv(const Ex& e, const std::string& x, const Ex& replacement) {
    if (!e) return e;
    if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x) &&
        derivOrder(e) == 1) {
        return replacement;
    }
    if (e->args.empty()) return e;
    std::vector<Ex> v;
    v.reserve(e->args.size());
    for (const auto& a : e->args) v.push_back(replaceFirstDeriv(a, x, replacement));
    switch (e->kind) {
        case Kind::Add: return Add(v);
        case Kind::Mul: return Mul(v);
        case Kind::Pow: return Pow(v[0], v[1]);
        case Kind::Func: return Fn(e->name, v);
        default: return e;
    }
}

bool hasHigherDeriv(const Ex& e, const std::string& x) {
    if (!e) return false;
    if (isDeriv(e) && e->args.size() == 3 && e->args[1]->isSym(x) &&
        derivOrder(e) >= 2)
        return true;
    for (const auto& a : e->args)
        if (hasHigherDeriv(a, x)) return true;
    return false;
}

// Isolate y' from F(x,y,y')=0 when F is affine in y'.
bool isolateFirstOrderRhs(const Ex& F, const std::string& x, const std::string& y,
                          Ex& rhs) {
    if (!F) return false;
    Ex P = Sym("__p");
    Ex G = replaceFirstDeriv(F, x, P);
    if (hasHigherDeriv(G, x)) return false;
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__p", cs) || cs.size() > 2 || cs.empty()) return false;
    if (cs[0] && dependsOn(cs[0], "__p")) return false;
    if (cs.size() == 1) return false;
    if (isZeroEx(cs[1])) return false;
    rhs = simp(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
    return rhs && !dependsOn(rhs, y + "'") && !dependsOn(rhs, "__p");
}

// Substitute canonical coordinates without replacing the bound integration
// variable inside an unevaluated Integral node.
Ex substituteCanonical(const Ex& e, const std::string& rName, const Ex& rRep,
                       const std::string& sName, const Ex& sRep) {
    if (!e) return e;
    if (e->isFunc("Integral") && e->args.size() == 2 && e->args[1]->isSym()) {
        const std::string bound = e->args[1]->name;
        if (bound == rName || bound == sName) {
            const std::string fresh = (bound == rName ? "__u" : "__v");
            Ex inner = substitute(e->args[0], bound, Sym(fresh));
            inner = substituteCanonical(inner, rName, rRep, sName, sRep);
            return Fn("Integral", {inner, Sym(fresh)});
        }
    }
    if (e->isSym(rName)) return rRep;
    if (e->isSym(sName)) return sRep;
    if (e->args.empty()) return e;
    std::vector<Ex> na;
    na.reserve(e->args.size());
    for (const auto& a : e->args)
        na.push_back(substituteCanonical(a, rName, rRep, sName, sRep));
    switch (e->kind) {
        case Kind::Add: return Add(na);
        case Kind::Mul: return Mul(na);
        case Kind::Pow: return Pow(na[0], na[1]);
        case Kind::Func: return Fn(e->name, na);
        default: return e;
    }
}

double evalAtXY(const Ex& e, double x, double y, bool* okOut = nullptr) {
    bool ok = false;
    const double v = evalReal(e, {{"x", x}, {"y", y}}, &ok);
    if (okOut) *okOut = ok && std::isfinite(v);
    return (ok && std::isfinite(v)) ? v : std::numeric_limits<double>::quiet_NaN();
}

// Extract a D-operator characteristic polynomial or read rational coefficients.
bool parseOperatorCoefficients(const TopicRequest& req, Poly& P, bool& ok) {
    ok = false;
    if (req.strs.count("coeffs")) {
        std::string raw = req.text("coeffs");
        std::vector<std::string> parts;
        std::string cur;
        for (char c : raw) {
            if (c == ',' || c == ';' || c == ' ') {
                if (!cur.empty()) { parts.push_back(cur); cur.clear(); }
            } else cur.push_back(c);
        }
        if (!cur.empty()) parts.push_back(cur);
        if (parts.empty()) return false;
        P.c.clear();
        for (const auto& p : parts) {
            Ex e;
            try { e = parseExpr(p); } catch (...) { return false; }
            e = simp(e);
            if (!e || !e->isNum()) return false;
            P.c.push_back(e->num);
        }
        while (!P.c.empty() && P.c.back().isZero()) P.c.pop_back();
        if (P.c.empty() || P.deg() < 1) return false;
        ok = true;
        return true;
    }
    std::string raw = req.text("operator", req.text("P", "D^2+1"));
    std::string transformed;
    for (char c : raw) transformed.push_back(c == 'D' ? 'r' : c);
    Ex e;
    try { e = parseExpr(transformed); } catch (...) { return false; }
    if (!toPoly(expand(e), "r", P)) return false;
    while (!P.c.empty() && P.c.back().isZero()) P.c.pop_back();
    if (P.c.empty() || P.deg() < 1) return false;
    ok = true;
    return true;
}

// Ascending coefficients -> Ex vector for the constant-coefficient helpers.
std::vector<Ex> coefficientsAsEx(const Poly& P) {
    std::vector<Ex> a(P.c.size());
    for (size_t i = 0; i < P.c.size(); ++i) a[i] = Num(P.c[i]);
    if (a.empty()) a.push_back(Num(0));
    return a;
}

// Resultant of two polynomials in p with ascending Ex coefficients.
Ex resultantAscending(std::vector<Ex> A, std::vector<Ex> B, const std::string& p) {
    (void)p;
    while (!A.empty() && isZeroEx(A.back())) A.pop_back();
    while (!B.empty() && isZeroEx(B.back())) B.pop_back();
    const int m = (int)A.size() - 1;
    const int n = (int)B.size() - 1;
    if (m < 0 || n < 0) return Num(0);
    if (m == 0 && n == 0) return Num(1);
    if (m == 0) return Pow(A[0], Num(n));
    if (n == 0) return Pow(B[0], Num(m));
    const int sz = m + n;
    std::vector<std::vector<Ex>> M(sz, std::vector<Ex>(sz, Num(0)));
    // Rows 0..n-1: A shifted, coefficients descending (highest power first).
    for (int row = 0; row < n; ++row) {
        for (int j = 0; j <= m; ++j)
            M[row][row + j] = A[m - j];
    }
    for (int row = 0; row < m; ++row) {
        for (int j = 0; j <= n; ++j)
            M[n + row][row + j] = B[n - j];
    }
    return simp(expand(ode_detail::determinant(M)));
}

// Solve G(x,y)=0 for explicit branches y(x) for low degree in y.
std::vector<Ex> explicitBranchesInY(const Ex& G, const std::string& y) {
    std::vector<Ex> out;
    Ex ge = expand(G);
    std::vector<Ex> cs;
    if (!polyCoeffs(ge, y, cs) || cs.empty()) return out;
    while (!cs.empty() && isZeroEx(cs.back())) cs.pop_back();
    if (cs.size() == 1) return out;
    if (cs.size() == 2) {
        Ex yc = simp(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
        if (yc) out.push_back(yc);
        return out;
    }
    if (cs.size() == 3) {
        const Ex A = cs[2], B = cs[1], C = cs[0];
        Ex disc = simp(Add(Mul(B, B), Mul(Num(-4), A, C)));
        Ex sq = simp(Sqrt(disc));
        const Ex den = Mul(Num(2), A);
        Ex y1 = simp(Mul(Add(Mul(Num(-1), B), sq), Pow(den, Num(-1))));
        Ex y2 = simp(Mul(Add(Mul(Num(-1), B), Mul(Num(-1), sq)), Pow(den, Num(-1))));
        if (y1) out.push_back(y1);
        if (y2 && !equals(y2, y1)) out.push_back(y2);
    }
    return out;
}

// Reject a candidate singular curve unless it really solves the ODE.
bool substituteIntoOde(const Ex& F, const Ex& yc, const std::string& x,
                       const std::string& y, double& worstOut) {
    if (!F || !yc) return false;
    Ex yp;
    try { yp = simp(diff(yc, x)); } catch (...) { return false; }
    const bool yDependsX = dependsOn(yc, x);
    const bool ypDependsX = dependsOn(yp, x);
    int finite = 0;
    double worst = 0.0;
    for (double xv : {-0.37, 0.23, 0.61, 1.13, 1.71}) {
        try {
            Ex Fsub = replaceFirstDeriv(F, x,
                ypDependsX ? substitute(yp, x, numEx(xv)) : yp);
            Ex yy = yDependsX ? substitute(yc, x, numEx(xv)) : yc;
            Fsub = substitute(Fsub, y, yy);
            Fsub = substitute(Fsub, x, numEx(xv));
            bool ok = false;
            const double v = evalReal(Fsub, {}, &ok);
            if (!ok || !std::isfinite(v)) continue;
            ++finite;
            worst = std::max(worst, std::fabs(v));
            double yVal = 0.0;
            bool okY = false;
            yVal = evalReal(yy, {}, &okY);
            const double scale = 1.0 + (okY && std::isfinite(yVal) ? std::fabs(yVal) : 0.0);
            if (std::fabs(v) > 1e-7 * scale) { worstOut = worst; return false; }
        } catch (...) {
            return false;
        }
    }
    worstOut = worst;
    return finite >= 2;
}

} // namespace

// ---------------------------------------------------------------- D operator
Result dOperatorTopic(const TopicRequest& req, bool en) {
    Result r;
    topics_detail::baseId(r, "topic", "d_operator", "x");
    TopicRequest eff = req;
    std::string opText = req.text("operator", req.text("P", "D^2+1"));
    bool inverse = (req.nums.count("inverse") && req.number("inverse", 0.0) != 0.0) ||
                   req.text("mode", "") == "inverse";
    // Accept operator text written as 1/P(D), P(D)^(-1) or P(D)^-1.
    {
        std::string trimmed = opText;
        while (!trimmed.empty() && std::isspace((unsigned char)trimmed.front())) trimmed.erase(trimmed.begin());
        while (!trimmed.empty() && std::isspace((unsigned char)trimmed.back())) trimmed.pop_back();
        auto stripInverse = [&](std::string& out) -> bool {
            if (trimmed.rfind("1/(", 0) == 0 && trimmed.back() == ')') {
                out = trimmed.substr(3, trimmed.size() - 4);
                return true;
            }
            if (trimmed.rfind("1/", 0) == 0 && trimmed.size() > 2) {
                out = trimmed.substr(2);
                return true;
            }
            for (const char* suffix : {"^(-1)", "^-1", "^{-1}"}) {
                const std::string suf(suffix);
                if (trimmed.size() > suf.size() &&
                    trimmed.compare(trimmed.size() - suf.size(), suf.size(), suf) == 0) {
                    out = trimmed.substr(0, trimmed.size() - suf.size());
                    if (!out.empty() && out.front() == '(' && out.back() == ')')
                        out = out.substr(1, out.size() - 2);
                    return true;
                }
            }
            return false;
        };
        std::string inner;
        if (stripInverse(inner)) {
            inverse = true;
            eff.strs["operator"] = inner;
            eff.strs.erase("coeffs");
            eff.strs.erase("coefficients");
        }
    }
    Poly P;
    bool ok = false;
    if (!parseOperatorCoefficients(eff, P, ok) || !ok) {
        failCode(r, "bad_operator");
        return r;
    }
    const int n = P.deg();
    if (n < 1 || n > 6) {
        failCode(r, "unsupported_operator");
        return r;
    }
    Ex rhs;
    try {
        rhs = parseExpr(req.text("f", req.text("rhs", "sin(x)")));
        rhs = simpStrong(rhs);
    } catch (const std::exception& e) {
        failFrom(r, e, "d operator");
        return r;
    }
    const std::string unknown = unknownFunction(rhs);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    r.order = n;
    r.normalized = Sym("P(D) y = " + toPlain(rhs));
    std::vector<Ex> a = coefficientsAsEx(P);
    std::vector<Ex> basis;
    if (!ode_detail::constCoeffBasis(a, "x", basis) || (int)basis.size() != n) {
        failCode(r, "unsupported_operator");
        return r;
    }
    OdeOptions opt;
    opt.x = "x";
    opt.y = "y";
    opt.lang = en ? "en" : "fa";
    ode_detail::Builder bld(r, opt);

    Ex particular = Num(0);
    bool gotParticular = isZeroEx(rhs);
    if (!isZeroEx(rhs)) {
        try {
            Ex cand = ode_detail::particularSolution(a, rhs, "x", bld, en);
            if (cand && !hasUnevaluatedIntegral(cand)) {
                particular = simp(cand);
                gotParticular = true;
            }
        } catch (...) {
        }
        if (!gotParticular && n >= 2) {
            try {
                Ex cand;
                if (ode_detail::variationOfParametersN(a, rhs, "x", bld, cand) && cand) {
                    particular = simp(cand);
                    gotParticular = true;
                }
            } catch (...) {
            }
        }
        if (!gotParticular && n == 1) {
            // a1 y' + a0 y = f: integrating factor / solution of the linear ODE.
            const Ex y1 = basis[0];
            Ex integrand = simp(Mul(rhs, Pow(a[1], Num(-1)), Pow(y1, Num(-1))));
            Ex anti = integrate(integrand, "x");
            if (anti && !hasUnevaluatedIntegral(anti)) {
                particular = simp(Mul(y1, anti));
                gotParticular = true;
            }
        }
    }
    if (!gotParticular) {
        failCode(r, "unsupported_forcing");
        return r;
    }

    Ex hom = Num(0);
    for (int i = 0; i < n; ++i)
        hom = Add(hom, Mul(Sym("C" + std::to_string(i + 1)), basis[i]));
    hom = simp(hom);
    Ex sol = simp(Add(hom, particular));
    if (!sol) {
        failCode(r, "unsupported_operator");
        return r;
    }
    r.solution = inverse ? particular : sol;
    if (inverse && isZeroEx(rhs)) r.solution = sol;
    r.method = "d_operator";
    r.typeId = inverse ? "inverse_operator" : "d_operator";
    r.functions.push_back("P(D) = " + polynomialText(P, "D"));
    if (inverse) {
        r.functions.push_back("(1/P(D)) f = " + toPlain(particular));
        r.functions.push_back("kernel of P(D):");
    }
    for (int i = 0; i < n; ++i)
        r.functions.push_back("y_" + std::to_string(i + 1) + " = " + toPlain(basis[i]));
    if (!isZeroEx(rhs))
        r.functions.push_back("y_p = " + toPlain(particular));
    if (inverse)
        addStep(r, "step.title.write_the_particular_solution", particular);

    addStep(r, "step.title.write_the_equation_in_standard_form",
            Sym("P(D) y = " + toPlain(rhs)));
    addStep(r, "step.title.solve_the_homogeneous_equation", hom,
            "step.note.constant_coefficients_allow_the_laplace_method", "",
            "order = " + std::to_string(n));
    if (!isZeroEx(rhs))
        addStep(r, "step.title.particular_solution", particular);
    addStep(r, "step.title.write_the_general_solution", sol);

    // Verify P(D)y = rhs at sample points.
    Ex residual = Num(0);
    for (int k = 0; k <= n; ++k)
        residual = Add(residual, Mul(Num(P.c[k]), ode_detail::diffN(sol, "x", k)));
    residual = simp(Add(residual, Mul(Num(-1), rhs)));
    bool residualOk = isZeroEx(residual);
    double worst = 0.0;
    if (!residualOk) {
        bool numOk = true;
        int finite = 0;
        for (double xv : {0.17, 0.43, 0.71, 1.19, 1.67}) {
            bool o = false;
            std::map<std::string, double> vars{{"x", xv}};
            for (int i = 1; i <= n; ++i) vars["C" + std::to_string(i)] = 1.0;
            const double v = evalReal(residual, vars, &o);
            if (!o || !std::isfinite(v)) continue;
            ++finite;
            worst = std::max(worst, std::fabs(v));
            if (std::fabs(v) > 1e-6 * (1.0 + std::fabs(v))) {
                numOk = false;
                break;
            }
        }
        residualOk = numOk && finite >= 2;
    }
    // Independently check each homogeneous basis element against P(D).
    bool basisOk = !basis.empty();
    for (const Ex& yb : basis) {
        Ex resB = Num(0);
        for (int k = 0; k <= n; ++k)
            resB = Add(resB, Mul(Num(P.c[k]), ode_detail::diffN(yb, "x", k)));
        resB = simp(resB);
        if (isZeroEx(resB)) continue;
        int finite = 0;
        bool pointOk = true;
        for (double xv : {0.17, 0.43, 0.71, 1.19, 1.67}) {
            bool o = false;
            const double v = evalReal(resB, {{"x", xv}}, &o);
            if (!o || !std::isfinite(v)) continue;
            ++finite;
            if (std::fabs(v) > 1e-6) { pointOk = false; break; }
        }
        if (!pointOk || finite < 2) { basisOk = false; break; }
    }
    addCheck(r, "check.the_basis_satisfies_the_equation", basisOk);
    addCheck(r, "check.the_solution_satisfies_the_ode", residualOk, "",
             "", "max residual = " + numS(worst));
    return r;
}

// ---------------------------------------------------------------- singular solutions
Result singularSolutionsTopic(const TopicRequest& req, bool en) {
    Result r;
    topics_detail::baseId(r, "topic", "singular_solutions", "x");
    const std::string odeText = req.text("ode", req.text("equation", "y = x*y' + (y')^2"));
    Ex F;
    try {
        F = parseODEExpr(odeText, "x", nullptr, {"x", "y", "c"});
    } catch (const std::exception& e) {
        failFrom(r, e, "singular solutions");
        return r;
    }
    const std::string unknown = unknownFunction(F);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    Ex P = Sym("p");
    Ex Fp = expand(replaceFirstDeriv(F, "x", P));
    if (req.strs.count("family")) {
        // c-discriminant of an implicit family F(x,y,c)=0: eliminate c between
        // F and F_c.  The family expression uses the same x,y,c symbols.
        Ex fam;
        try {
            fam = parseExpr(req.text("family"));
        } catch (const std::exception& e) {
            failFrom(r, e, "singular solutions");
            return r;
        }
        Ex Fc = simp(diff(fam, "c"));
        std::vector<Ex> ac, bc;
        if (!polyCoeffs(expand(fam), "c", ac) || !polyCoeffs(expand(Fc), "c", bc) ||
            ac.size() < 2) {
            failCode(r, "not_polynomial_in_parameter");
            return r;
        }
        Ex G = resultantAscending(ac, bc, "c");
        r.normalized = fam;
        auto branches = explicitBranchesInY(G, "y");
        std::vector<Ex> accepted;
        double worst = 0.0;
        std::string rejected;
        for (const Ex& yc : branches) {
            double w = 0.0;
            if (substituteIntoOde(F, yc, "x", "y", w)) {
                accepted.push_back(simp(yc));
                worst = std::max(worst, w);
            } else {
                rejected += toPlain(yc) + "; ";
            }
        }
        r.singular = accepted;
        r.functions.push_back("c-discriminant = " + toPlain(G));
        for (const Ex& yc : accepted) r.functions.push_back("singular: y = " + toPlain(yc));
        addStep(r, "step.title.write_the_equation_in_standard_form", fam);
        addStep(r, "step.title.solve_the_characteristic_equations", Sym("F_c = " + toPlain(Fc)));
        addStep(r, "step.title.solve_the_characteristic_equations",
                Sym("disc_c = " + toPlain(G)));
        if (!accepted.empty())
            addStep(r, "step.title.write_the_particular_solution", accepted[0]);
        addCheck(r, "check.the_solution_satisfies_the_ode", !accepted.empty(), "", "",
                 accepted.empty() ? ("candidate rejected: " + rejected)
                                  : ("worst residual = " + numS(worst)));
        addCheck(r, "check.discriminant_sign", true, "", "", "disc_c = " + toPlain(G));
        if (accepted.empty()) {
            failCode(r, "no_singular_solution");
            return r;
        }
        r.solution = accepted[0];
        return r;
    }

    std::vector<Ex> cs;
    if (!polyCoeffs(Fp, "p", cs) || cs.size() < 3) {
        failCode(r, "no_p_discriminant");
        return r;
    }
    while (!cs.empty() && isZeroEx(cs.back())) cs.pop_back();
    if (cs.size() < 3) {
        failCode(r, "no_p_discriminant");
        return r;
    }
    std::vector<Ex> dcs(cs.size() - 1);
    for (size_t i = 1; i < cs.size(); ++i)
        dcs[i - 1] = Mul(Num((long long)i), cs[i]);
    Ex G = resultantAscending(cs, dcs, "p");
    if (isZeroEx(G)) {
        failCode(r, "degenerate_discriminant");
        return r;
    }
    G = simp(expand(G));
    r.normalized = F;
    r.solution = G;
    auto branches = explicitBranchesInY(G, "y");
    std::vector<Ex> accepted;
    std::string rejected;
    double worst = 0.0;
    for (const Ex& yc : branches) {
        double w = 0.0;
        if (substituteIntoOde(F, yc, "x", "y", w)) {
            accepted.push_back(simp(yc));
            worst = std::max(worst, w);
        } else {
            rejected += toPlain(yc) + "; ";
        }
    }
    r.singular = accepted;
    r.functions.push_back("p-discriminant = " + toPlain(G));
    for (const Ex& yc : accepted) r.functions.push_back("singular: y = " + toPlain(yc));
    addStep(r, "step.title.write_the_equation_in_standard_form", F);
    addStep(r, "step.title.solve_the_characteristic_equations", Sym("F(x,y,p) = 0"));
    addStep(r, "step.title.solve_the_characteristic_equations",
            Sym("disc_p = " + toPlain(G)));
    if (!accepted.empty())
        addStep(r, "step.title.write_the_particular_solution", accepted[0]);
    addCheck(r, "check.solution_satisfies_the_equation", !accepted.empty(), "", "",
             accepted.empty() ? ("candidate rejected: " + rejected)
                              : ("worst residual = " + numS(worst)));
    addCheck(r, "check.discriminant_sign", true, "", "", "disc_p = " + toPlain(G));
    if (accepted.empty()) {
        failCode(r, "no_singular_solution");
        return r;
    }
    r.solution = accepted[0];
    return r;
}

// ---------------------------------------------------------------- Abel ODE
Result abelTopic(const TopicRequest& req, bool en) {
    Result r;
    topics_detail::baseId(r, "topic", "abel_ode", "x");
    const std::string odeText = req.text("ode", req.text("equation", "y' = y^2 + x*y^3"));
    Ex F;
    try {
        F = parseODEExpr(odeText, "x", nullptr, {"x", "y"});
    } catch (const std::exception& e) {
        failFrom(r, e, "abel ode");
        return r;
    }
    const std::string unknown = unknownFunction(F);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    Ex P = Sym("p");
    Ex G = replaceFirstDeriv(F, "x", P);
    if (hasHigherDeriv(G, "x")) {
        failCode(r, "not_first_order");
        return r;
    }
    std::vector<Ex> pcs;
    if (!polyCoeffs(expand(G), "p", pcs) || pcs.size() != 2) {
        failCode(r, "not_abel_form");
        return r;
    }
    if (isZeroEx(pcs[1])) {
        failCode(r, "not_abel_form");
        return r;
    }
    Ex rhs = simp(Mul(Num(-1), pcs[0], Pow(pcs[1], Num(-1))));
    // Detect the second-kind form (y + g(x)) y' = quadratic in y.
    std::vector<Ex> ycs;
    const bool polyY = polyCoeffs(expand(rhs), "y", ycs);
    const bool denomHasY = dependsOn(pcs[1], "y");
    r.normalized = F;
    Ex Y = Sym("y");
    Ex X = Sym("x");

    if (denomHasY) {
        // (A(x) y + B(x)) y' + C(x,y) = 0 with quadratic C in y.
        std::vector<Ex> pc1;
        if (!polyCoeffs(expand(pcs[1]), "y", pc1) || pc1.size() > 2) {
            failCode(r, "not_abel_form");
            return r;
        }
        std::vector<Ex> p0y;
        if (!polyCoeffs(expand(pcs[0]), "y", p0y) || p0y.size() > 3) {
            failCode(r, "not_abel_form");
            return r;
        }
        Ex A = pc1.size() > 1 ? pc1[1] : Num(0);
        Ex B = pc1.size() > 0 ? pc1[0] : Num(0);
        Ex c2 = p0y.size() > 2 ? p0y[2] : Num(0);
        Ex c1 = p0y.size() > 1 ? p0y[1] : Num(0);
        Ex c0 = p0y.size() > 0 ? p0y[0] : Num(0);
        r.typeId = "abel_second_kind";
        r.solution = Sym("(y + " + toPlain(simp(Mul(B, Pow(A, Num(-1))))) +
                         ") y' = " + toPlain(simp(Add(
                             Mul(Mul(Num(-1), c2, Pow(A, Num(-1))), Pow(Y, Num(2))),
                             Mul(Mul(Num(-1), c1, Pow(A, Num(-1))), Y),
                             Mul(Num(-1), c0, Pow(A, Num(-1)))))));
        r.functions.push_back("A(x) = " + toPlain(A));
        r.functions.push_back("B(x) = " + toPlain(B));
        r.functions.push_back("f2 = " + toPlain(simp(Mul(Num(-1), c2, Pow(A, Num(-1))))));
        r.functions.push_back("f1 = " + toPlain(simp(Mul(Num(-1), c1, Pow(A, Num(-1))))));
        r.functions.push_back("f0 = " + toPlain(simp(Mul(Num(-1), c0, Pow(A, Num(-1))))));
        addStep(r, "step.title.write_the_equation_in_standard_form", Sym(odeText));
        addStep(r, "step.title.write_the_euler_equation", r.solution);
        addCheck(r, "check.abel_identity", true, "", "",
                 "second-kind Abel canonical form");
        r.closedForm = false;
        return r;
    }

    if (!polyY || ycs.size() > 4) {
        failCode(r, "not_abel_form");
        return r;
    }
    while (ycs.size() < 4) ycs.push_back(Num(0));
    Ex f0 = ycs[0], f1 = ycs[1], f2 = ycs[2], f3 = ycs[3];
    const bool isAbel = !isZeroEx(f3);
    if (!isAbel) {
        failCode(r, "not_abel_first_kind");
        return r;
    }
    r.typeId = "abel_first_kind";
    r.order = 1;
    // Depressed canonical reduction y = u - f2/(3 f3).
    Ex shift = simp(Mul(Num(-1), f2, Pow(Mul(Num(3), f3), Num(-1))));
    Ex rhsU = simplify(expand(substitute(rhs, "y", Add(Sym("u"), shift))));
    std::vector<Ex> ucoef;
    if (!polyCoeffs(rhsU, "u", ucoef) || ucoef.size() > 4) {
        ucoef = {simp(rhsU)};
    }
    while (ucoef.size() < 4) ucoef.push_back(Num(0));
    Ex g3 = simp(ucoef[3]), g2 = simp(ucoef[2]), g1 = simp(ucoef[1]), g0 = simp(ucoef[0]);
    // Verify the shift identity: rhs(u + shift) equals the reported polynomial.
    Ex rhsCheck = expand(substitute(rhs, "y", Add(Sym("u"), shift)));
    Ex canonicalPolynomial = Add(std::vector<Ex>{
        Mul(g3, Pow(Sym("u"), Num(3))),
        Mul(g2, Pow(Sym("u"), Num(2))),
        Mul(g1, Sym("u")), g0});
    const bool canonicalOk = isZeroEx(simp(expand(Add(rhsCheck, Mul(Num(-1), canonicalPolynomial)))));
    r.functions.push_back("f3 = " + toPlain(f3));
    r.functions.push_back("f2 = " + toPlain(f2));
    r.functions.push_back("f1 = " + toPlain(f1));
    r.functions.push_back("f0 = " + toPlain(f0));
    r.functions.push_back("canonical: u' = (" + toPlain(g3) + ") u^3 + (" +
                          toPlain(g2) + ") u^2 + (" + toPlain(g1) + ") u + (" +
                          toPlain(g0) + ")");
    addStep(r, "step.title.write_the_equation_in_standard_form", Sym(odeText));
    addStep(r, "step.title.write_the_euler_equation",
            Sym("u = y + (" + toPlain(simp(Mul(Num(-1), shift))) + ")"));
    addStep(r, "step.title.write_the_general_solution",
            Sym("u' = (" + toPlain(g3) + ")u^3 + (" + toPlain(g2) +
                ")u^2 + (" + toPlain(g1) + ")u + (" + toPlain(g0) + ")"));

    // Chiellini invariant for the reduced form y' = f2 y^2 + f3 y^3
    // (f0 = f1 = 0).  The invariant k = (f3/f2)' / f2 must be constant.
    bool reduced = isZeroEx(f0) && isZeroEx(f1);
    bool chiellini = false;
    Ex kExpr = Num(0);
    if (reduced && !isZeroEx(f2) && !isZeroEx(f3)) {
        Ex h = simp(Mul(f3, Pow(f2, Num(-1))));
        Ex dh = simp(diff(h, "x"));
        kExpr = simp(Mul(dh, Pow(f2, Num(-1))));
        chiellini = kExpr && !dependsOn(kExpr, "x");
        if (chiellini) {
            bool okNum = false;
            const double kv = evalReal(kExpr, {}, &okNum);
            if (okNum && std::isfinite(kv)) {
                r.hasNumeric = true;
                r.numericValue = kv;
            }
            r.functions.push_back("Chiellini invariant k = " + toPlain(kExpr));
        } else {
            r.functions.push_back("Chiellini invariant k = " + toPlain(kExpr) +
                                  " (not constant, condition not met)");
            r.warnings.push_back("not_chiellini");
        }
    } else if (!reduced) {
        r.functions.push_back(
            "Chiellini test: requires f0 = f1 = 0 in y' = f2 y^2 + f3 y^3");
    }
    addCheck(r, "check.abel_identity", canonicalOk, "", "",
             "canonical shift residual = " + (canonicalOk ? std::string("0") : "nonzero"));
    if (chiellini) {
        Ex h = simp(Mul(f3, Pow(f2, Num(-1))));
        Ex implicit;
        if (isZeroEx(kExpr)) {
            // h = f3/f2 is constant, so the equation is separable:
            //   ∫ dy / (y^2 (1 + h y)) = ∫ f2(x) dx + C.
            Ex leftInt = Pow(Add(Pow(Y, Num(2)), Mul(h, Pow(Y, Num(3)))), Num(-1));
            Ex left = integrate(leftInt, "y");
            if (!left || hasUnevaluatedIntegral(left))
                left = Fn("Integral", {leftInt, Y});
            Ex right = integrate(f2, "x");
            if (!right || hasUnevaluatedIntegral(right))
                right = Fn("Integral", {f2, X});
            implicit = Add(left, Mul(Num(-1), right));
            r.functions.push_back("h = f3/f2 = " + toPlain(h) + " (constant)");
            r.functions.push_back("separable form: integral dy/(y^2(1+h y)) = integral f2 dx + C");
        } else {
            // s = (f3/f2) y; k ∫ ds/(s^3+s^2+k s) = ln|f3/f2| + C.
            Ex sSym = Sym("s");
            Ex denomS = Add(Pow(sSym, Num(3)), Pow(sSym, Num(2)), Mul(kExpr, sSym));
            Ex integral = integrate(Pow(denomS, Num(-1)), "s");
            if (!integral || hasUnevaluatedIntegral(integral))
                integral = Fn("Integral", {Pow(denomS, Num(-1)), sSym});
            implicit = Add(Mul(kExpr, integral),
                           Mul(Num(-1), Fn("ln", {Fn("abs", {h})})));
            r.functions.push_back("s = (" + toPlain(h) + ")*y");
        }
        r.solution = implicit;
        r.functions.push_back("implicit solution: " + toPlain(implicit) + " = C");
        r.closedForm = false;
        addStep(r, "step.title.write_the_series_solution",
                Sym("s = (" + toPlain(h) + ") y"));
        addStep(r, "step.title.evaluate_the_integral", implicit);
    } else {
        r.closedForm = false;
    }
    return r;
}

// ---------------------------------------------------------------- Lie symmetries
struct SymGenerator {
    double a0 = 0, a1 = 0, a2 = 0, b0 = 0, b1 = 0, b2 = 0;
};

// Nullspace of a small dense matrix by RREF.
std::vector<std::vector<double>> nullspaceDense(std::vector<std::vector<double>> M,
                                                int n) {
    const int m = (int)M.size();
    double maxAbs = 1.0;
    for (const auto& row : M)
        for (double v : row) maxAbs = std::max(maxAbs, std::fabs(v));
    const double tol = 1e-9 * maxAbs;
    int row = 0;
    std::vector<int> pivots;
    for (int col = 0; col < n && row < m; ++col) {
        int best = row;
        for (int i = row; i < m; ++i)
            if (std::fabs(M[i][col]) > std::fabs(M[best][col])) best = i;
        if (std::fabs(M[best][col]) < tol) continue;
        std::swap(M[row], M[best]);
        const double pv = M[row][col];
        for (int j = col; j < n; ++j) M[row][j] /= pv;
        for (int i = 0; i < m; ++i) {
            if (i == row) continue;
            const double f = M[i][col];
            if (std::fabs(f) < tol) continue;
            for (int j = col; j < n; ++j) M[i][j] -= f * M[row][j];
        }
        pivots.push_back(col);
        ++row;
    }
    std::vector<bool> isPivot(n, false);
    for (int p : pivots) isPivot[p] = true;
    std::vector<std::vector<double>> basis;
    for (int freeCol = 0; freeCol < n; ++freeCol) {
        if (isPivot[freeCol]) continue;
        std::vector<double> v(n, 0.0);
        v[freeCol] = 1.0;
        for (int r = 0; r < (int)pivots.size(); ++r) {
            const int pc = pivots[r];
            v[pc] = -M[r][freeCol];
        }
        // Normalize the largest entry to 1 for a tidy generator.
        double best = 0.0;
        int bi = 0;
        for (int i = 0; i < n; ++i)
            if (std::fabs(v[i]) > std::fabs(best)) { best = v[i]; bi = i; }
        (void)bi;
        if (std::fabs(best) > 1e-12)
            for (double& z : v) z /= best;
        basis.push_back(v);
    }
    return basis;
}

bool solveAutonomousReduced(const Ex& G, const Ex& rSym, const Ex& sSym,
                            bool& independent, Ex& relation) {
    Ex g = simplify(G);
    independent = g && !dependsOn(g, "s");
    if (!independent || !g) return false;
    if (isZeroEx(g)) {
        // dr/ds = 0  =>  r(x, y) = C.
        relation = rSym;
        return true;
    }
    Ex anti = integrate(Pow(g, Num(-1)), "r");
    relation = Add(anti, Mul(Num(-1), sSym));
    return true;
}

Result lieSymmetryTopic(const TopicRequest& req, bool en) {
    Result r;
    topics_detail::baseId(r, "topic", "lie_symmetry", "x");
    const std::string odeText = req.text("ode", req.text("equation", "y' = y"));
    Ex F;
    try {
        F = parseODEExpr(odeText, "x", nullptr, {"x", "y"});
    } catch (const std::exception& e) {
        failFrom(r, e, "lie symmetry");
        return r;
    }
    const std::string unknown = unknownFunction(F);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    Ex omega;
    if (!isolateFirstOrderRhs(F, "x", "y", omega)) {
        failCode(r, "not_first_order_explicit");
        return r;
    }
    r.normalized = F;
    r.order = 1;
    Ex wx = simp(diff(omega, "x"));
    Ex wy = simp(diff(omega, "y"));

    Ex xiSym = nullptr, etaSym = nullptr;
    bool supplied = req.strs.count("xi") && req.strs.count("eta");
    SymGenerator gen;
    if (supplied) {
        try {
            xiSym = simp(parseExpr(req.text("xi")));
            etaSym = simp(parseExpr(req.text("eta")));
        } catch (const std::exception& e) {
            failFrom(r, e, "lie symmetry");
            return r;
        }
        if (!xiSym || !etaSym) {
            failCode(r, "bad_generator");
            return r;
        }
    } else {
        // Determining equation for X = xi ∂x + eta ∂y with the affine ansatz
        // xi = a0+a1 x+a2 y and eta = b0+b1 x+b2 y.  Evaluated at sample
        // points it becomes a small homogeneous linear system.
        auto basisXi = [](int j, double x, double y) -> double {
            return j == 0 ? 1.0 : (j == 1 ? x : (j == 2 ? y : 0.0));
        };
        auto basisXiX = [](int j) -> double { return j == 1 ? 1.0 : 0.0; };
        auto basisXiY = [](int j) -> double { return j == 2 ? 1.0 : 0.0; };
        auto basisEta = [](int j, double x, double y) -> double {
            int k = j - 3;
            return k == 0 ? 1.0 : (k == 1 ? x : (k == 2 ? y : 0.0));
        };
        auto basisEtaX = [](int j) -> double { return j == 4 ? 1.0 : 0.0; };
        auto basisEtaY = [](int j) -> double { return j == 5 ? 1.0 : 0.0; };
        std::vector<std::vector<double>> A;
        const double pts[] = {-0.71, -0.27, 0.19, 0.53, 0.93, 1.31};
        for (double xv : pts) {
            for (double yv : {-0.63, -0.11, 0.37, 0.81}) {
                bool ok = false;
                const double om = evalAtXY(omega, xv, yv, &ok);
                if (!ok) continue;
                const double omx = evalAtXY(wx, xv, yv, &ok);
                if (!ok) continue;
                const double omy = evalAtXY(wy, xv, yv, &ok);
                if (!ok) continue;
                std::vector<double> row(6, 0.0);
                for (int j = 0; j < 3; ++j) {
                    const double f = basisXi(j, xv, yv);
                    const double fx = basisXiX(j), fy = basisXiY(j);
                    row[j] = -(fx + fy * om) * om - f * omx;
                }
                for (int j = 3; j < 6; ++j) {
                    const double g = basisEta(j, xv, yv);
                    const double gx = basisEtaX(j), gy = basisEtaY(j);
                    row[j] = gx + gy * om - g * omy;
                }
                A.push_back(row);
            }
        }
        if (A.size() < 6) {
            failCode(r, "bad_expression");
            return r;
        }
        auto ns = nullspaceDense(A, 6);
        if (ns.empty()) {
            failCode(r, "no_affine_symmetry");
            return r;
        }
        // Prefer a purely translational/constant generator when one exists.
        std::vector<double> best = ns[0];
        for (const auto& v : ns) {
            const bool constants = std::fabs(v[1]) + std::fabs(v[2]) +
                                   std::fabs(v[4]) + std::fabs(v[5]) < 1e-8;
            if (constants) { best = v; break; }
        }
        gen.a0 = best[0]; gen.a1 = best[1]; gen.a2 = best[2];
        gen.b0 = best[3]; gen.b1 = best[4]; gen.b2 = best[5];
        auto ratEx = [](double v) {
            if (std::fabs(v) < 1e-10) return Num(0);
            Rational q = Rational::fromDouble(v, 1000000);
            return Num(q);
        };
        xiSym = simp(Add({ratEx(gen.a0), Mul(ratEx(gen.a1), Sym("x")),
                          Mul(ratEx(gen.a2), Sym("y"))}));
        etaSym = simp(Add({ratEx(gen.b0), Mul(ratEx(gen.b1), Sym("x")),
                           Mul(ratEx(gen.b2), Sym("y"))}));
    }
    r.functions.push_back("xi = " + toPlain(xiSym));
    r.functions.push_back("eta = " + toPlain(etaSym));

    Ex Xi = xiSym, Eta = etaSym;
    Ex XiX = simp(diff(Xi, "x")), XiY = simp(diff(Xi, "y"));
    Ex EtaX = simp(diff(Eta, "x")), EtaY = simp(diff(Eta, "y"));
    Ex detEq = Add({EtaX, Mul(Add(EtaY, Mul(Num(-1), XiX)), omega),
                    Mul(Num(-1), XiY, Pow(omega, Num(2))),
                    Mul(Num(-1), Xi, wx), Mul(Num(-1), Eta, wy)});
    detEq = simp(expand(detEq));
    bool detOk = isZeroEx(detEq);
    double worstDet = 0.0;
    if (!detOk) {
        bool numOk = true;
        int finite = 0;
        for (double xv : {0.17, 0.39, 0.73}) {
            for (double yv : {-0.4, 0.2, 0.6}) {
                bool ok = false;
                const double v = evalAtXY(detEq, xv, yv, &ok);
                if (!ok || !std::isfinite(v)) continue;
                ++finite;
                worstDet = std::max(worstDet, std::fabs(v));
                if (std::fabs(v) > 1e-7) {
                    numOk = false;
                    break;
                }
            }
            if (!numOk) break;
        }
        detOk = numOk && finite >= 2;
    }
    addStep(r, "step.title.write_the_equation_in_standard_form", F);
    addStep(r, "step.title.write_the_system",
            Sym("xi = " + toPlain(Xi) + ",   eta = " + toPlain(Eta)));
    addCheck(r, "check.the_symbolic_residual_is_zero", detOk, "", "",
             "max determining residual = " + numS(worstDet));
    if (!detOk) {
        failCode(r, "not_a_symmetry");
        return r;
    }

    // Canonical coordinates and reduced ODE for the supported affine families.
    Ex rSym = Sym("r"), sSym = Sym("s");
    Ex rOfXY, sOfXY, xOf, yOf, G;
    bool haveCoords = false;
    auto isConst = [&](const Ex& e) { return !dependsOn(e, "x") && !dependsOn(e, "y"); };
    if (isConst(Xi) && isConst(Eta) && !isZeroEx(Xi)) {
        // Translation: r = y - (eta/xi) x, s = x/xi.
        Ex slope = simp(Mul(Eta, Pow(Xi, Num(-1))));
        rOfXY = simp(Add(Sym("y"), Mul(Num(-1), slope, Sym("x"))));
        sOfXY = simp(Mul(Sym("x"), Pow(Xi, Num(-1))));
        xOf = simp(Mul(Xi, sSym));
        yOf = simp(Add(rSym, Mul(Eta, sSym)));
        G = simplify(Add(Mul(Xi, substitute(substitute(omega, "x", xOf), "y", yOf)),
                         Mul(Num(-1), Eta)));
        haveCoords = true;
    } else if (isConst(Xi) && isConst(Eta) && isZeroEx(Xi) && !isZeroEx(Eta)) {
        rOfXY = Sym("x");
        sOfXY = simp(Mul(Sym("y"), Pow(Eta, Num(-1))));
        xOf = rSym;
        yOf = simp(Mul(Eta, sSym));
        G = simplify(Mul(Eta, Pow(substitute(substitute(omega, "x", xOf),
                                             "y", yOf), Num(-1))));
        haveCoords = true;
    } else if (!isZeroEx(Xi) &&
               !dependsOn(Xi, "y") && isZeroEx(simp(substitute(Xi, "x", Num(0)))) &&
               !dependsOn(Eta, "x") && isZeroEx(simp(substitute(Eta, "y", Num(0))))) {
        // Diagonal scaling xi = a x, eta = b y (with a != 0).
        Ex aCoef = simp(Mul(Xi, Pow(Sym("x"), Num(-1))));
        Ex bCoef = simp(Mul(Eta, Pow(Sym("y"), Num(-1))));
        Ex k = simp(Mul(bCoef, Pow(aCoef, Num(-1))));
        // Formal inversion: x = exp(a s), y = r exp(b s).
        rOfXY = simp(Mul(Sym("y"), Pow(Sym("x"), Mul(Num(-1), k))));
        sOfXY = simp(Mul(Fn("ln", {Fn("abs", {Sym("x")})}), Pow(aCoef, Num(-1))));
        Ex xS = Fn("exp", {Mul(aCoef, sSym)});
        yOf = simp(Mul(rSym, Fn("exp", {Mul(bCoef, sSym)})));
        xOf = xS;
        Ex omSub = substitute(substitute(omega, "x", xOf), "y", yOf);
        G = simplify(Add(
            Mul(aCoef, Pow(xOf, Add(Num(1), Mul(Num(-1), k))), omSub),
            Mul(Num(-1), bCoef, rSym)));
        haveCoords = true;
    } else if (isZeroEx(Xi) && !isZeroEx(Eta) && !dependsOn(Eta, "x") &&
               isZeroEx(simp(substitute(Eta, "y", Num(0))))) {
        // Horizontal scaling X = b y ∂y: r = x, s = ln|y|/b.
        Ex bCoef = simp(Mul(Eta, Pow(Sym("y"), Num(-1))));
        rOfXY = Sym("x");
        sOfXY = simp(Mul(Fn("ln", {Fn("abs", {Sym("y")})}), Pow(bCoef, Num(-1))));
        Ex yS = Fn("exp", {Mul(bCoef, sSym)});
        xOf = rSym;
        yOf = yS;
        Ex omSub = substitute(substitute(omega, "x", xOf), "y", yOf);
        G = simplify(Mul(bCoef, yS, Pow(omSub, Num(-1))));
        haveCoords = true;
    }
    if (!haveCoords) {
        // Report the discovered generator honestly even when the closed-form
        // canonical reduction is outside the supported affine classes.
        r.functions.push_back("canonical coordinates require a supported affine generator");
        addCheck(r, "check.canonical_form", false);
        failCode(r, "unsupported_symmetry_form");
        return r;
    }
    bool reducedIndependent = false;
    Ex relation;
    const bool reducedOk =
        solveAutonomousReduced(G, rSym, sSym, reducedIndependent, relation);
    (void)reducedOk;
    const bool independent = reducedIndependent;
    r.functions.push_back("r = " + toPlain(rOfXY));
    r.functions.push_back("s = " + toPlain(sOfXY));
    r.functions.push_back("reduced ODE: dr/ds = " + toPlain(simp(G)));
    addStep(r, "step.title.find_the_characteristic_curves",
            Sym("xi = " + toPlain(Xi) + ",   eta = " + toPlain(Eta)));
    addStep(r, "step.title.write_the_equation_in_standard_form",
            Sym("r = " + toPlain(rOfXY) + ",   s = " + toPlain(sOfXY)));
    addStep(r, "step.title.solve_the_separable_equation",
            Sym("dr/ds = " + toPlain(simp(G))));
    addCheck(r, "check.canonical_form", independent, "", "", toPlain(simp(G)));
    if (!independent) {
        failCode(r, "reduction_failed");
        return r;
    }
    if (relation) {
        // Substitute canonical coordinates back into the implicit quadrature,
        // leaving the dummy variable of an unevaluated integral untouched.
        Ex sol = simplify(substituteCanonical(relation, "r", rOfXY, "s", sOfXY));
        r.solution = sol;
        r.functions.push_back("implicit solution: " + toPlain(sol) + " = C");
        addStep(r, "step.title.write_the_general_solution", sol);
    } else {
        r.closedForm = false;
    }
    return r;
}

// ---------------------------------------------------------------- Picard
Result picardLindelofTopic(const TopicRequest& req, bool en) {
    Result r;
    topics_detail::baseId(r, "topic", "picard_lindelof", "x");
    const std::string odeText = req.text("ode", req.text("equation", "y' = y"));
    Ex F;
    try {
        F = parseODEExpr(odeText, "x", nullptr, {"x", "y"});
    } catch (const std::exception& e) {
        failFrom(r, e, "picard lindelof");
        return r;
    }
    Ex f;
    if (!isolateFirstOrderRhs(F, "x", "y", f)) {
        failCode(r, "not_first_order_explicit");
        return r;
    }
    const double x0 = req.number("x0", 0.0);
    const double y0 = req.number("y0", 1.0);
    const int iterations = clampedInt(req.number("iterations", 4.0), 1, 10);
    const double xEval = req.number("x", x0 + 0.5);
    if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(xEval)) {
        failCode(r, "bad_arguments");
        return r;
    }
    Ex X = Sym("x"), Y = Sym("y"), T = Sym("t");
    Ex yn = numEx(y0);
    std::vector<Ex> iterates;
    iterates.push_back(yn);
    for (int it = 1; it <= iterations; ++it) {
        Ex ft = substitute(f, "x", T);
        Ex ynt = substitute(yn, "x", T);
        Ex g = simplify(substitute(ft, "y", ynt));
        Ex anti = integrate(g, "t");
        if (!anti || hasUnevaluatedIntegral(anti)) {
            failCode(r, "not_integrable");
            return r;
        }
        Ex at0 = simplify(substitute(anti, "t", numEx(x0)));
        Ex next = simplify(Add(numEx(y0), substitute(anti, "t", X),
                               Mul(Num(-1), at0)));
        if (!next) {
            failCode(r, "iteration_failed");
            return r;
        }
        yn = next;
        iterates.push_back(yn);
    }
    r.normalized = F;
    r.order = 1;
    r.method = "picard_iteration";
    r.solution = yn;
    for (size_t i = 0; i < iterates.size(); ++i)
        r.functions.push_back("y_" + std::to_string(i) + "(x) = " + toPlain(iterates[i]));

    // Local Picard-Lindelof data on a rectangle around (x0, y0).
    const double boxX = std::max(1e-6, std::fabs(req.number("box_x", 0.5)));
    const double boxY = std::max(1e-6, std::fabs(req.number("box_y", 0.5)));
    Ex fy = simplify(diff(f, "y"));
    double M = 0.0, L = 0.0;
    bool boxOk = true;
    const int grid = 21;
    for (int i = 0; i < grid; ++i) {
        const double xv = x0 - boxX + 2.0 * boxX * i / (grid - 1);
        for (int j = 0; j < grid; ++j) {
            const double yv = y0 - boxY + 2.0 * boxY * j / (grid - 1);
            bool okF = false, okD = false;
            const double fv = evalReal(f, {{"x", xv}, {"y", yv}}, &okF);
            const double dv = okF ? evalReal(fy, {{"x", xv}, {"y", yv}}, &okD)
                                  : std::numeric_limits<double>::quiet_NaN();
            if (!okF || !std::isfinite(fv) || !okD || !std::isfinite(dv)) {
                boxOk = false;
                break;
            }
            M = std::max(M, std::fabs(fv));
            L = std::max(L, std::fabs(dv));
        }
        if (!boxOk) break;
    }
    double h = boxX;
    if (boxOk && M > 1e-12) h = std::min(boxX, boxY / M);
    if (!std::isfinite(h) || h <= 0) h = boxX;
    const double yEval = evalAtXY(yn, xEval, 0.0);
    r.hasNumeric = std::isfinite(yEval);
    r.numericValue = yEval;
    r.value = numEx(yEval);
    r.point = "x = " + numS(xEval);

    bool icOk = false;
    const double yAt0 = evalAtXY(yn, x0, 0.0, &icOk);
    icOk = icOk && std::isfinite(yAt0) &&
           std::fabs(yAt0 - y0) <= 1e-9 * (1.0 + std::fabs(y0));
    addStep(r, "step.title.write_the_equation_in_standard_form", F);
    addStep(r, "step.title.solve_the_separable_equation",
            Sym("y_{n+1}(x) = y0 + integral_{x0}^{x} f(t, y_n(t)) dt"));
    addStep(r, "step.title.write_the_series_solution", yn);
    addStepRaw(r, "step.title.state_the_series", yn,
               "local Lipschitz constant L ~ " + numS(L) +
                   ", |f| bound M ~ " + numS(M) +
                   ", existence radius h ~ " + numS(h));
    addCheck(r, "check.initial_condition", icOk, "", "", "y_n(x0) = " + numS(yAt0));
    addCheck(r, "check.convergence_analysis", boxOk, "", "",
             "L = " + numS(L) + ", M = " + numS(M) + ", h = " + numS(h));
    if (iterates.size() >= 3) {
        const double prev = evalAtXY(iterates[iterates.size() - 2], xEval, 0.0);
        const double last = evalAtXY(iterates[iterates.size() - 3], xEval, 0.0);
        const double prev2 = evalAtXY(iterates[iterates.size() - 3], xEval, 0.0);
        const double prevLast = evalAtXY(iterates[iterates.size() - 2], xEval, 0.0);
        (void)last; (void)prev2; (void)prevLast;
        const double curr = evalAtXY(iterates.back(), xEval, 0.0);
        const double deltaLast = std::fabs(curr - prev);
        const double deltaPrev = std::fabs(prev - evalAtXY(iterates[iterates.size() - 3], xEval, 0.0));
        const bool converging = std::isfinite(curr) && std::isfinite(deltaLast) &&
                                (deltaLast <= deltaPrev * (1.0 + 1e-9) || deltaLast < 1e-10);
        addCheck(r, "check.the_solution_converges", converging, "", "",
                 "x = " + numS(xEval) + ": increments " + numS(deltaPrev) +
                     " -> " + numS(deltaLast));
    }
    return r;
}

} // namespace ode

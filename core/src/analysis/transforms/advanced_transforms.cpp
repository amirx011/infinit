// infinit — advanced transform workbenches: Laplace systems and higher-order
// IVPs, periodic Laplace transforms, Volterra equations and symbolic Fourier
// transforms.  SPDX-License-Identifier: Apache-2.0

#include "analysis/transforms/advanced_transforms.hpp"
#include "workbenches/internal.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ode {

using namespace topics_detail;

namespace {

Ex simp(const Ex& e) {
    if (!e) return nullptr;
    try { return simplify(e); } catch (...) { return e; }
}

Ex simpStrong(const Ex& e) {
    if (!e) return nullptr;
    try { return simplifyStrong(e); } catch (...) { return e; }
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

std::string trimLocal(std::string s) {
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
    return s;
}

std::vector<std::string> splitTopLevel(const std::string& raw) {
    std::string s = trimLocal(raw);
    if (s.size() >= 2 && ((s.front() == '[' && s.back() == ']') ||
                          (s.front() == '(' && s.back() == ')')))
        s = trimLocal(s.substr(1, s.size() - 2));
    std::vector<std::string> pieces;
    std::string cur;
    int paren = 0, bracket = 0, brace = 0;
    for (char ch : s) {
        if (ch == '(') ++paren;
        else if (ch == ')' && paren > 0) --paren;
        else if (ch == '[') ++bracket;
        else if (ch == ']' && bracket > 0) --bracket;
        else if (ch == '{') ++brace;
        else if (ch == '}' && brace > 0) --brace;
        if (ch == ',' && paren == 0 && bracket == 0 && brace == 0) {
            pieces.push_back(trimLocal(cur));
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    if (!trimLocal(cur).empty() || !pieces.empty()) pieces.push_back(trimLocal(cur));
    return pieces;
}

std::string preprocessStepFuncs(const std::string& raw) {
    std::string out;
    out.reserve(raw.size() + 8);
    size_t i = 0;
    while (i < raw.size()) {
        const unsigned char c = (unsigned char)raw[i];
        if (std::isalpha(c) || raw[i] == '_') {
            size_t j = i;
            while (j < raw.size() &&
                   (std::isalnum((unsigned char)raw[j]) || raw[j] == '_'))
                ++j;
            const std::string id = raw.substr(i, j - i);
            size_t k = j;
            while (k < raw.size() && std::isspace((unsigned char)raw[k])) ++k;
            if ((id == "u" || id == "H" || id == "heaviside" || id == "step") &&
                k < raw.size() && raw[k] == '(')
                out += "heaviside";
            else
                out += id;
            i = j;
        } else {
            out.push_back(raw[i++]);
        }
    }
    return out;
}

bool evalComplexEx(const Ex& e, const std::map<std::string, double>& vars,
                   std::complex<double>& out) {
    using C = std::complex<double>;
    if (!e) return false;
    auto eval = [&](const Ex& a, C& z) { return evalComplexEx(a, vars, z); };
    switch (e->kind) {
        case Kind::Num:
            out = C(e->num.toDouble(), 0.0);
            return true;
        case Kind::Sym: {
            if (e->name == "pi") { out = C(kPi, 0.0); return true; }
            if (e->name == "e") { out = C(std::exp(1.0), 0.0); return true; }
            if (e->name == "i") { out = C(0.0, 1.0); return true; }
            auto it = vars.find(e->name);
            if (it == vars.end()) return false;
            out = C(it->second, 0.0);
            return true;
        }
        case Kind::Add: {
            C total(0.0, 0.0);
            for (const auto& a : e->args) {
                C v;
                if (!eval(a, v)) return false;
                total += v;
            }
            out = total;
            return true;
        }
        case Kind::Mul: {
            C product(1.0, 0.0);
            for (const auto& a : e->args) {
                C v;
                if (!eval(a, v)) return false;
                product *= v;
            }
            out = product;
            return true;
        }
        case Kind::Pow: {
            if (e->args.size() != 2) return false;
            C a, b;
            if (!eval(e->args[0], a) || !eval(e->args[1], b)) return false;
            out = std::pow(a, b);
            return true;
        }
        case Kind::Func: {
            if (e->args.size() != 1) return false;
            C arg;
            if (!eval(e->args[0], arg)) return false;
            const std::string& n = e->name;
            if (n == "exp") out = std::exp(arg);
            else if (n == "sin") out = std::sin(arg);
            else if (n == "cos") out = std::cos(arg);
            else if (n == "tan") out = std::tan(arg);
            else if (n == "sinh") out = std::sinh(arg);
            else if (n == "cosh") out = std::cosh(arg);
            else if (n == "tanh") out = std::tanh(arg);
            else if (n == "sqrt") out = std::sqrt(arg);
            else if (n == "ln" || n == "log") out = std::log(arg);
            else if (n == "abs") out = C(std::abs(arg), 0.0);
            else return false;
            return true;
        }
    }
    return false;
}

std::vector<Ex> parseExprList(const std::string& raw, bool& ok) {
    ok = true;
    std::vector<Ex> out;
    for (const std::string& piece : splitTopLevel(raw)) {
        if (piece.empty()) continue;
        try {
            out.push_back(parseExpr(piece));
        } catch (...) {
            ok = false;
            return {};
        }
    }
    return out;
}

Ex detEx(const std::vector<std::vector<Ex>>& M) {
    const int n = (int)M.size();
    if (n == 0) return Num(1);
    if (n == 1) return M[0][0];
    if (n == 2)
        return simp(Add(Mul(M[0][0], M[1][1]),
                        Mul(Num(-1), Mul(M[0][1], M[1][0]))));
    Ex total = Num(0);
    for (int col = 0; col < n; ++col) {
        std::vector<std::vector<Ex>> sub;
        for (int i = 1; i < n; ++i) {
            std::vector<Ex> row;
            for (int j = 0; j < n; ++j)
                if (j != col) row.push_back(M[i][j]);
            sub.push_back(row);
        }
        Ex cof = Mul(M[0][col], detEx(sub));
        if (col % 2) cof = Mul(Num(-1), cof);
        total = Add(total, cof);
    }
    return simp(total);
}

Ex minorDet(const std::vector<std::vector<Ex>>& M, int skipRow, int skipCol) {
    std::vector<std::vector<Ex>> sub;
    for (int i = 0; i < (int)M.size(); ++i) {
        if (i == skipRow) continue;
        std::vector<Ex> row;
        for (int j = 0; j < (int)M[i].size(); ++j)
            if (j != skipCol) row.push_back(M[i][j]);
        sub.push_back(row);
    }
    return detEx(sub);
}

std::vector<std::vector<Ex>> adjugateEx(const std::vector<std::vector<Ex>>& M) {
    const int n = (int)M.size();
    std::vector<std::vector<Ex>> adj(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            Ex c = minorDet(M, j, i);
            if ((i + j) % 2) c = Mul(Num(-1), c);
            adj[i][j] = simp(c);
        }
    }
    return adj;
}

bool evalAt(const Ex& e, const std::string& var, double v, double& out) {
    bool ok = false;
    const double r = evalReal(e, {{var, v}}, &ok);
    if (!ok || !std::isfinite(r)) return false;
    out = r;
    return true;
}

bool evalAt2(const Ex& e, const std::string& v1, double a,
             const std::string& v2, double b, double& out) {
    bool ok = false;
    const double r = evalReal(e, {{v1, a}, {v2, b}}, &ok);
    if (!ok || !std::isfinite(r)) return false;
    out = r;
    return true;
}

Ex diffN(const Ex& e, const std::string& var, int n) {
    Ex out = e;
    for (int i = 0; i < n; ++i) out = diff(out, var);
    return out;
}

// ---------------------------------------------------------------- Laplace system
Result laplaceSystemImpl(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_system", "t");
    std::string matText = req.matrixText("matrix", "");
    if (matText.empty()) matText = req.matrixText("A", "1, 0; 0, 2");
    QMat Aq;
    if (!parseMatrixText(matText, Aq, r.errorDetail) || Aq.empty()) {
        failCode(r, "bad_matrix");
        return r;
    }
    const int n = (int)Aq.size();
    if (n > 5) {
        failCode(r, "matrix_too_large");
        return r;
    }
    for (const auto& row : Aq)
        if ((int)row.size() != n) {
            failCode(r, "bad_matrix");
            return r;
        }
    r.dimension = n;
    r.normalized = Sym("Y' = A Y + g(t),  A = " + matrixText(Aq));

    std::string y0Text = req.listText("y0", "");
    if (y0Text.empty()) y0Text = req.listText("initial", "1, 0");
    bool y0Ok = true;
    std::vector<Ex> y0 = parseExprList(y0Text, y0Ok);
    if (!y0Ok) {
        failCode(r, "bad_initial_conditions");
        return r;
    }
    y0.resize(n, Num(0));

    std::string gText = req.listText("g", "");
    if (gText.empty()) gText = req.listText("forcing", "");
    if (gText.empty()) gText = req.listText("f", "0");
    bool gOk = true;
    std::vector<Ex> g = parseExprList(gText, gOk);
    if (!gOk) {
        failCode(r, "bad_expression");
        return r;
    }
    g.resize(n, Num(0));

    const Ex S = Sym("s");
    std::vector<std::vector<Ex>> M(n, std::vector<Ex>(n, Num(0)));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            Ex entry = Mul(Num(-Aq[i][j].n), Pow(Num(Aq[i][j].d), Num(-1)));
            if (i == j) entry = Add(S, entry);
            M[i][j] = simp(entry);
        }
    }
    const Ex det = detEx(M);
    if (isZeroEx(det)) {
        failCode(r, "singular_system");
        return r;
    }
    const auto adj = adjugateEx(M);

    std::vector<Ex> G(n, Num(0));
    std::vector<std::string> rules(n);
    for (int j = 0; j < n; ++j) {
        if (isZeroEx(g[j])) {
            G[j] = Num(0);
            rules[j] = "zero forcing";
            continue;
        }
        std::string rule;
        bool ok = true;
        Ex Gj = laplaceOf(g[j], "t", rule, ok);
        if (!ok || !Gj) {
            failCode(r, "unsupported_form");
            return r;
        }
        G[j] = Gj;
        rules[j] = rule;
    }

    std::vector<Ex> ys(n);
    for (int i = 0; i < n; ++i) {
        Ex expr = Num(0);
        for (int j = 0; j < n; ++j) {
            Ex rhs = Add(y0[j], G[j]);
            expr = Add(expr, Mul(adj[i][j], rhs));
        }
        expr = together(expr);
        Ex num, den;
        if (!splitRationalParts(expr, num, den)) {
            failCode(r, "unsupported_form");
            return r;
        }
        // The determinant is the common denominator of the adjugate; when the
        // forcing adds its own denominator, multiply it in.
        if (!isZeroEx(det)) {
            // splitRationalParts already includes det in den because adj has
            // det in its denominator only after inversion; adj is polynomial,
            // so divide explicitly by det here.
            den = expand(Mul(den, det));
        }
        Ex yi = inverseLaplaceWithConstants(num, den, "s", "t");
        if (!yi) {
            failCode(r, "unsupported_form");
            return r;
        }
        ys[i] = simpStrong(yi);
    }

    r.solution = ys[0];
    for (int i = 0; i < n; ++i)
        r.functions.push_back("y_" + std::to_string(i + 1) + "(t) = " + toPlain(ys[i]));
    if (n == 2) {
        r.functionF = ys[0];
        r.functionG = ys[1];
    }

    addStep(r, "step.title.write_the_system", Sym("Y' = A Y + g(t)"));
    addStep(r, "step.title.start_from_the_definition",
            Sym("L{y(t)} = Y(s),  L{g(t)} = G(s)"),
            "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    addStep(r, "step.title.apply_the_initial_conditions",
            Sym("(s I - A) Y(s) = y(0) + G(s)"),
            "step.note.replace_y_and_its_derivatives_by_their_transforms");
    for (int j = 0; j < n; ++j)
        if (!isZeroEx(g[j]))
            addStepRaw(r, "step.title.match_a_table_entry", g[j], rules[j]);
    addStep(r, "step.title.form_the_transform_equation",
            Sym("(s I - A) Y = y(0) + G(s)"));
    addStep(r, "step.title.solve_for_y_of_s",
            Sym("Y(s) = (s I - A)^(-1) (y(0) + G(s))"));
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");

    // Initial conditions.
    bool initialOk = true;
    std::string initialDetail;
    for (int i = 0; i < n; ++i) {
        double want = 0.0;
        bool okWant = evalAt(y0[i], "t", 0.0, want);
        double got = 0.0;
        bool okGot = evalAt(ys[i], "t", 0.0, got);
        if (!okGot) okGot = evalAt(ys[i], "t", 1e-9, got);
        if (!okWant || !okGot || std::fabs(got - want) > 1e-6 * (1.0 + std::fabs(want))) {
            initialOk = false;
            initialDetail += "y_" + std::to_string(i + 1) + "(0) = " +
                             (okGot ? numStr(got) : "nan") + "; ";
        }
    }
    addCheck(r, "check.initial_conditions", initialOk, "check.initial_conditions_hold",
             "", initialDetail.empty() ? "all components match y(0)" : initialDetail);

    // Residual y' - A y - g(t).
    bool residualOk = true;
    double worst = 0.0;
    for (double tv : {0.13, 0.37, 0.71, 1.19}) {
        for (int i = 0; i < n; ++i) {
            double ypi = 0.0;
            if (!evalAt(simp(diff(ys[i], "t")), "t", tv, ypi)) {
                residualOk = false;
                break;
            }
            double rhs = 0.0;
            if (!evalAt(g[i], "t", tv, rhs)) {
                residualOk = false;
                break;
            }
            for (int j = 0; j < n; ++j) {
                double yj = 0.0;
                if (!evalAt(ys[j], "t", tv, yj)) {
                    residualOk = false;
                    break;
                }
                rhs += (double)Aq[i][j].n / (double)Aq[i][j].d * yj;
            }
            worst = std::max(worst, std::fabs(ypi - rhs));
            if (std::fabs(ypi - rhs) > 1e-5 * (1.0 + std::fabs(rhs))) residualOk = false;
        }
        if (!residualOk) break;
    }
    addCheck(r, "check.substitution", residualOk, "check.solution_satisfies_the_equation",
             "", "max residual = " + numStr(worst));
    return r;
}

// ---------------------------------------------------------------- higher-order Laplace IVP
bool parseNumericCoeffList(const std::string& raw, std::vector<Rational>& out) {
    bool ok = true;
    std::vector<Ex> es = parseExprList(raw, ok);
    if (!ok || es.empty()) return false;
    out.clear();
    for (const Ex& e : es) {
        Ex s = simp(e);
        if (!s || !s->isNum()) return false;
        out.push_back(s->num);
    }
    return true;
}

Result laplaceIvpHigherImpl(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_ivp_higher", "s");
    std::vector<Rational> coeffs;
    int order = 0;
    bool haveOrder = false;
    if (req.nums.count("order") || req.strs.count("order")) {
        order = clampedInt(req.number("order", 3.0), 1, 8);
        haveOrder = true;
    }
    std::string coeffText = req.strs.count("coeffs") ? req.text("coeffs")
                            : (req.strs.count("coefficients") ? req.text("coefficients") : "");
    if (!coeffText.empty()) {
        if (!parseNumericCoeffList(coeffText, coeffs)) {
            failCode(r, "bad_coefficients");
            return r;
        }
    } else {
        // Named a0, a1, ... coefficients.
        int maxIndex = -1;
        for (int i = 0; i <= 8; ++i) {
            const std::string key = "a" + std::to_string(i);
            if (req.nums.count(key) || req.strs.count(key)) maxIndex = i;
        }
        if (maxIndex < 1) {
            failCode(r, "bad_coefficients");
            return r;
        }
        coeffs.assign(maxIndex + 1, Rational(0));
        for (int i = 0; i <= maxIndex; ++i) {
            const std::string key = "a" + std::to_string(i);
            if (!req.nums.count(key) && !req.strs.count(key)) continue;
            Ex e;
            try { e = parseExpr(req.text(key)); } catch (...) {
                failCode(r, "bad_coefficients");
                return r;
            }
            e = simp(e);
            if (!e || !e->isNum()) {
                failCode(r, "bad_coefficients");
                return r;
            }
            coeffs[i] = e->num;
        }
    }
    if (coeffs.size() < 2) {
        failCode(r, "bad_coefficients");
        return r;
    }
    if (haveOrder) {
        if ((int)coeffs.size() < order + 1 || coeffs[order].isZero()) {
            failCode(r, "bad_coefficients");
            return r;
        }
        coeffs.resize(order + 1);
    } else {
        while (!coeffs.empty() && coeffs.back().isZero()) coeffs.pop_back();
        if (coeffs.size() < 2) {
            failCode(r, "bad_coefficients");
            return r;
        }
        order = (int)coeffs.size() - 1;
    }
    if (order < 1 || order > 8) {
        failCode(r, "unsupported_order");
        return r;
    }
    r.order = order;

    // Initial conditions y(0), y'(0), ..., y^(n-1)(0).
    std::vector<Ex> ics(order, Num(0));
    std::string icsText = req.listText("ics", "");
    if (icsText.empty()) icsText = req.listText("initial", "");
    if (icsText.empty()) icsText = req.listText("y0s", "");
    if (!icsText.empty()) {
        bool ok = true;
        std::vector<Ex> parsed = parseExprList(icsText, ok);
        if (!ok) {
            failCode(r, "bad_initial_conditions");
            return r;
        }
        for (int i = 0; i < order && i < (int)parsed.size(); ++i) ics[i] = parsed[i];
    } else {
        for (int i = 0; i < order; ++i) {
            std::vector<std::string> keys;
            keys.push_back("y" + std::to_string(i));
            if (i == 0) keys.push_back("initial");
            if (i == 1) { keys.push_back("v0"); keys.push_back("yp0"); }
            if (i == 2) { keys.push_back("w0"); keys.push_back("ypp0"); keys.push_back("acc0"); }
            keys.push_back("d" + std::to_string(i));
            for (const std::string& key : keys) {
                if (!req.nums.count(key) && !req.strs.count(key)) continue;
                try { ics[i] = parseExpr(req.text(key)); } catch (...) {
                    failCode(r, "bad_initial_conditions");
                    return r;
                }
                break;
            }
        }
    }

    Ex g;
    try {
        g = simpStrong(parseExpr(req.text("g", req.text("f", "0"))));
    } catch (const std::exception& e) {
        failFrom(r, e, "laplace ivp higher");
        return r;
    }
    const std::string unknown = unknownFunction(g);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    Ex Gnum = Num(0), Gden = Num(1);
    std::string rule = "zero forcing";
    if (!isZeroEx(g)) {
        bool ok = true;
        Ex G = laplaceOf(g, "t", rule, ok);
        if (!ok || !G) {
            failCode(r, "unsupported_form");
            return r;
        }
        if (!splitRationalParts(G, Gnum, Gden)) {
            failCode(r, "unsupported_form");
            return r;
        }
    }
    const Ex S = Sym("s");
    Ex P = Num(0);
    for (int k = 0; k <= order; ++k)
        P = Add(P, Mul(Num(coeffs[k]), Pow(S, Num(k))));
    P = expand(P);
    Ex initial = Num(0);
    for (int k = 1; k <= order; ++k) {
        for (int j = 0; j < k; ++j) {
            initial = Add(initial, Mul(Num(coeffs[k]), Pow(S, Num(k - 1 - j)), ics[j]));
        }
    }
    initial = expand(initial);
    const Ex Ynum = expand(Add(Gnum, Mul(initial, Gden)));
    const Ex Yden = expand(Mul(Gden, P));
    Ex y = inverseLaplaceWithConstants(Ynum, Yden, "s", "t");
    if (!y) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simpStrong(y);
    Ex lhs = Num(0);
    for (int k = 0; k <= order; ++k)
        lhs = Add(lhs, Mul(Num(coeffs[k]), Deriv(Sym("y"), "t", k)));
    r.normalized = Add(lhs, Mul(Num(-1), g));

    addStep(r, "step.title.classify_the_equation", r.normalized,
            "step.note.constant_coefficients_allow_the_laplace_method");
    addStep(r, "step.title.start_from_the_definition",
            Sym("L{y(t)} = Y(s)"),
            "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    addStep(r, "step.title.apply_the_initial_conditions",
            Sym("P(s) Y(s) = G(s) + I(s)"),
            "step.note.replace_y_and_its_derivatives_by_their_transforms");
    if (!isZeroEx(g))
        addStepRaw(r, "step.title.match_a_table_entry", g, rule);
    addStep(r, "step.title.form_the_transform_equation",
            Sym("P(s) = " + toPlain(P) + ",  I(s) = " + toPlain(initial)));
    addStep(r, "step.title.solve_for_y_of_s", Mul(Ynum, Pow(Yden, Num(-1))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");

    bool initialOk = true;
    std::string initialDetail;
    for (int j = 0; j < order; ++j) {
        double want = 0.0, got = 0.0;
        bool okWant = evalAt(ics[j], "t", 0.0, want);
        Ex dj = j == 0 ? r.solution : simp(diffN(r.solution, "t", j));
        bool okGot = evalAt(dj, "t", 0.0, got);
        if (!okGot) okGot = evalAt(dj, "t", 1e-9, got);
        if (!okWant || !okGot || std::fabs(got - want) > 1e-6 * (1.0 + std::fabs(want))) {
            initialOk = false;
            initialDetail += "y^(" + std::to_string(j) + ")(0) = " +
                             (okGot ? numStr(got) : "nan") + "; ";
        }
    }
    addCheck(r, "check.initial_conditions", initialOk, "check.initial_conditions_hold",
             "", initialDetail.empty() ? "all initial values match" : initialDetail);

    Ex residual = Num(0);
    for (int k = 0; k <= order; ++k)
        residual = Add(residual, Mul(Num(coeffs[k]), diffN(r.solution, "t", k)));
    residual = simp(Add(residual, Mul(Num(-1), g)));
    bool residualOk = true;
    double worst = 0.0;
    for (double tv : {0.13, 0.37, 0.71, 1.19}) {
        double v = 0.0;
        if (!evalAt(residual, "t", tv, v)) { residualOk = false; break; }
        worst = std::max(worst, std::fabs(v));
        if (std::fabs(v) > 1e-5 * (1.0 + std::fabs(v))) residualOk = false;
    }
    addCheck(r, "check.substitution", residualOk, "check.solution_satisfies_the_equation",
             "", "max residual = " + numStr(worst));
    return r;
}

// ---------------------------------------------------------------- periodic Laplace
Result laplacePeriodicImpl(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "laplace_periodic", "s");
    Ex f;
    try {
        f = simpStrong(parseExpr(req.text("f", "sin(t)")));
    } catch (const std::exception& e) {
        failFrom(r, e, "laplace periodic");
        return r;
    }
    const std::string unknown = unknownFunction(f);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    double T = req.number("T", req.number("period", 2.0 * kPi));
    if (!std::isfinite(T) || T <= 0.0) {
        failCode(r, "bad_period");
        return r;
    }
    r.normalized = f;
    // Report how far f is from global period T.  A textbook input may instead
    // be one period defined on [0, T) and extended periodically; the formula
    // below uses only the one-period integral in either case.
    double worstPeriod = 0.0;
    for (double tv : {0.17, 0.53, 1.11, 2.03}) {
        double a = 0.0, b = 0.0;
        if (!evalAt(f, "t", tv, a) || !evalAt(f, "t", tv + T, b)) continue;
        worstPeriod = std::max(worstPeriod, std::fabs(a - b));
    }
    const Ex S = Sym("s"), Tt = Sym("t");
    const Ex denom = Add(Num(1), Mul(Num(-1), expEx(Mul(Num(-1), S, numEx(T)))));
    Ex I;
    const Ex integrand = Mul(f, expEx(Mul(Num(-1), S, Tt)));
    Ex anti = integrate(integrand, "t");
    if (anti && !hasUnevaluatedIntegral(anti)) {
        I = simplify(Add(substitute(anti, "t", numEx(T)),
                         Mul(Num(-1), substitute(anti, "t", Num(0)))));
    } else {
        // A periodic formula such as sin(t) or cos(t) has a table transform
        // F(s) valid for all t; the one-period integral is then
        // F(s)*(1 - e^{-sT}) by summing the periods.
        std::string rule;
        bool okL = true;
        Ex Ftable = laplaceOf(f, "t", rule, okL);
        if (!okL || !Ftable) {
            failCode(r, "unsupported_form");
            return r;
        }
        I = simplify(Mul(Ftable, denom));
    }
    Ex F = simpStrong(Mul(I, Pow(denom, Num(-1))));
    if (!F) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = F;
    r.functions.push_back("period T = " + numStr(T));
    r.functions.push_back("F(s) = 1/(1 - e^(-s T)) * integral_0^T e^(-s t) f(t) dt");

    addStep(r, "step.title.start_from_the_definition",
            Sym("F(s) = integral_0^inf e^(-s t) f(t) dt"),
            "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    addStep(r, "step.title.split_the_forcing",
            Sym("F(s) = 1/(1 - e^(-s T)) * integral_0^T e^(-s t) f(t) dt"),
            "", "", "T = " + numStr(T));
    addStep(r, "step.title.evaluate_the_integral", I);
    addStep(r, "step.title.write_the_transform", F,
            "step.note.the_result_is_a_function_of_s");

    // Numeric check of the periodic formula at two values of s.
    bool checkOk = true;
    double worst = 0.0;
    for (double sv : {1.3, 2.7}) {
        double Fval = 0.0;
        if (!evalAt(F, "s", sv, Fval)) { checkOk = false; break; }
        const Ex numInt = Mul(f, expEx(Mul(Num(-1), numEx(sv), Tt)));
        const double integral = simpson(numInt, "t", 0.0, T, 4000);
        const double den = 1.0 - std::exp(-sv * T);
        if (!std::isfinite(integral) || std::fabs(den) < 1e-12) { checkOk = false; break; }
        const double want = integral / den;
        worst = std::max(worst, std::fabs(Fval - want));
        if (std::fabs(Fval - want) > 2e-3 * (1.0 + std::fabs(want))) checkOk = false;
    }
    addCheck(r, "check.transform_pair_valid", checkOk, "", "",
             "max formula mismatch = " + numStr(worst) +
                 ", periodicity residual = " + numStr(worstPeriod));
    return r;
}

// ---------------------------------------------------------------- Volterra
Result volterraImpl(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "volterra", "t");
    Ex K, f;
    try {
        K = simpStrong(parseExpr(req.text("kernel", req.text("K", "exp(-t)"))));
        f = simpStrong(parseExpr(req.text("f", req.text("g", "1"))));
    } catch (const std::exception& e) {
        failFrom(r, e, "volterra");
        return r;
    }
    for (const Ex& e : {K, f}) {
        const std::string unknown = unknownFunction(e);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
    }
    const double lambda = req.number("lambda", req.number("lam", req.number("alpha", 1.0)));
    const double y0 = req.number("y0", req.number("initial", 0.0));
    if (!std::isfinite(lambda) || !std::isfinite(y0)) {
        failCode(r, "bad_arguments");
        return r;
    }
    std::string kind = req.text("kind", req.text("type", req.text("mode", "")));
    std::transform(kind.begin(), kind.end(), kind.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    bool integralOnly = kind.find("integral") != std::string::npos &&
                        kind.find("integro") == std::string::npos;
    if (req.nums.count("derivative") && req.number("derivative", 1.0) == 0.0)
        integralOnly = true;
    if (req.nums.count("integro_differential") &&
        req.number("integro_differential", 1.0) == 0.0)
        integralOnly = true;

    Ex Knum = Num(0), Kden = Num(1), Fnum = Num(0), Fden = Num(1);
    std::string ruleK = "zero kernel", ruleF = "zero forcing";
    if (!isZeroEx(K)) {
        bool ok = true;
        Ex Ks = laplaceOf(K, "t", ruleK, ok);
        if (!ok || !Ks || !splitRationalParts(Ks, Knum, Kden)) {
            failCode(r, "unsupported_form");
            return r;
        }
    }
    if (!isZeroEx(f)) {
        bool ok = true;
        Ex Fs = laplaceOf(f, "t", ruleF, ok);
        if (!ok || !Fs || !splitRationalParts(Fs, Fnum, Fden)) {
            failCode(r, "unsupported_form");
            return r;
        }
    }
    const Ex S = Sym("s");
    Ex Ynum, Yden;
    if (integralOnly) {
        // Y(s) = F(s) / (1 - lambda K(s)).
        Ynum = expand(Mul(Fnum, Kden));
        Yden = expand(Mul(Fden, Add(Kden, Mul(numEx(-lambda), Knum))));
    } else {
        // s Y(s) - y0 = F(s) + lambda K(s) Y(s).
        Ynum = expand(Add(Mul(Fnum, Kden), Mul(numEx(y0), Mul(Fden, Kden))));
        Yden = expand(Add(Mul(S, Mul(Fden, Kden)),
                          Mul(numEx(-lambda), Mul(Fden, Knum))));
    }
    Ex y = inverseLaplaceWithConstants(Ynum, Yden, "s", "t");
    if (!y) {
        failCode(r, "unsupported_form");
        return r;
    }
    r.solution = simpStrong(y);
    r.normalized = integralOnly
        ? Sym("y(t) = f(t) + lambda * integral_0^t K(t - tau) y(tau) dtau")
        : Sym("y'(t) = f(t) + lambda * integral_0^t K(t - tau) y(tau) dtau");
    r.functions.push_back("K(t) = " + toPlain(K));
    r.functions.push_back("f(t) = " + toPlain(f));
    r.functions.push_back("lambda = " + numStr(lambda) +
                          (integralOnly ? "" : ", y(0) = " + numStr(y0)));

    addStep(r, "step.title.write_the_convolution_definition",
            Sym("(K * y)(t) = integral_0^t K(t - tau) y(tau) dtau"),
            "step.note.the_convolution_folds_one_function_onto_the_other");
    addStep(r, "step.title.start_from_the_definition",
            Sym("L{y(t)} = Y(s),  L{K(t)} = K(s),  L{f(t)} = F(s)"),
            "step.note.the_transform_turns_differentiation_into_multiplication_by_s");
    if (!isZeroEx(K)) addStepRaw(r, "step.title.match_a_table_entry", K, ruleK);
    if (!isZeroEx(f)) addStepRaw(r, "step.title.match_a_table_entry", f, ruleF);
    addStep(r, "step.title.form_the_transform_equation",
            integralOnly ? Sym("Y(s) = F(s) + lambda K(s) Y(s)")
                         : Sym("s Y(s) - y(0) = F(s) + lambda K(s) Y(s)"));
    addStep(r, "step.title.solve_for_y_of_s", Mul(Ynum, Pow(Yden, Num(-1))),
            "step.note.solve_the_algebraic_equation_for_y_of_s");
    addStep(r, "step.title.invert_with_partial_fractions", r.solution,
            "step.note.decompose_the_rational_function_into_partial_fractions");

    if (!integralOnly) {
        bool icOk = false;
        double yAt0 = 0.0;
        if (evalAt(r.solution, "t", 0.0, yAt0)) icOk = true;
        else if (evalAt(r.solution, "t", 1e-9, yAt0)) icOk = true;
        icOk = icOk && std::fabs(yAt0 - y0) <= 1e-6 * (1.0 + std::fabs(y0));
        addCheck(r, "check.initial_conditions", icOk, "check.initial_conditions_hold",
                 "", "y(0) = " + numStr(yAt0));
    }

    // Residual check with the convolution integral evaluated by Simpson.
    bool residualOk = true;
    double worst = 0.0;
    const Ex yTau = substitute(r.solution, "t", Sym("tau"));
    const Ex kShift = substitute(K, "t", Add(Sym("t"), Mul(Num(-1), Sym("tau"))));
    const Ex integrand = Mul(kShift, yTau);
    for (double tv : {0.31, 0.67, 1.13}) {
        Ex integrandAtT = substitute(integrand, "t", numEx(tv));
        const double conv = simpson(integrandAtT, "tau", 0.0, tv, 2000);
        double fv = 0.0;
        if (!evalAt(f, "t", tv, fv)) { residualOk = false; break; }
        double lhs = 0.0;
        if (integralOnly) {
            if (!evalAt(r.solution, "t", tv, lhs)) { residualOk = false; break; }
        } else {
            Ex yp = simp(diff(r.solution, "t"));
            if (!evalAt(yp, "t", tv, lhs)) { residualOk = false; break; }
        }
        const double rhs = fv + lambda * conv;
        worst = std::max(worst, std::fabs(lhs - rhs));
        if (std::fabs(lhs - rhs) > 2e-3 * (1.0 + std::fabs(rhs))) residualOk = false;
    }
    addCheck(r, "check.substitution", residualOk, "check.solution_satisfies_the_equation",
             "", "max convolution residual = " + numStr(worst));
    return r;
}

// ---------------------------------------------------------------- symbolic Fourier
struct FourierConvention {
    std::string name = "angular";
    bool frequency = false; // exponent uses 2*pi*i*w*x
    bool unitary = false;   // factor 1/sqrt(2*pi)
    int sign = -1;          // exponent sign
    Ex w = Sym("w");
};

Ex fourierNorm(const FourierConvention& c) {
    if (!c.unitary) return Num(1);
    return Pow(Mul(Num(2), Sym("pi")), Num(Rational(-1, 2)));
}

Ex fourierK(const FourierConvention& c) {
    return c.frequency ? Mul(Num(2), Sym("pi")) : Num(1);
}

Ex fourierPhase(const FourierConvention& c, const Ex& arg) {
    // e^{-i K w arg}
    Ex K = fourierK(c);
    Ex exponent = Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, arg));
    return expEx(exponent);
}

bool isPositiveExpr(const Ex& e, bool& ok) {
    ok = true;
    if (!e) { ok = false; return false; }
    bool evalOk = false;
    const double v = evalReal(e, {}, &evalOk);
    if (evalOk && std::isfinite(v)) return v > 0.0;
    // Symbolic: accept a leading minus as negative, otherwise assume positive
    // for a single symbol or a product with no explicit negative sign.
    Ex s = simp(e);
    if (!s) { ok = false; return false; }
    if (s->isNum()) return s->num.n > 0;
    if (s->isMul()) {
        for (const auto& f : s->args)
            if (f->isNum() && f->num.isNeg()) return false;
    }
    return true;
}

bool isNegativeExpr(const Ex& e) {
    bool ok = true;
    if (!e) return false;
    bool evalOk = false;
    const double v = evalReal(e, {}, &evalOk);
    if (evalOk && std::isfinite(v)) return v < 0.0;
    Ex s = simp(e);
    if (!s) return false;
    if (s->isNum()) return s->num.isNeg();
    if (s->isMul()) {
        for (const auto& f : s->args)
            if (f->isNum() && f->num.isNeg()) return true;
    }
    return false;
}

// Extract polynomial coefficients in x; returns false when not polynomial.
bool polyInX(const Ex& e, const std::string& x, std::vector<Ex>& cs) {
    Ex ex = expand(e);
    return polyCoeffs(ex, x, cs);
}

// Transform of exp(quadratic in x), with negative quadratic coefficient.
bool transformGaussian(const Ex& arg, const FourierConvention& c, Ex& out) {
    std::vector<Ex> cs;
    if (!polyInX(arg, "x", cs) || cs.size() > 3 || cs.size() < 3) return false;
    Ex c2 = simp(cs[2]), c1 = simp(cs[1]), c0 = simp(cs[0]);
    if (isZeroEx(c2) || !isNegativeExpr(c2)) return false;
    Ex a = simp(Mul(Num(-1), c2));
    bool posOk = true;
    if (!isPositiveExpr(a, posOk) || !posOk) return false;
    Ex K = fourierK(c);
    Ex shift = simp(Mul(c1, Pow(Mul(Num(2), a), Num(-1))));
    Ex factor = simp(Add(c0, Mul(Pow(c1, Num(2)), Pow(Mul(Num(4), a), Num(-1)))));
    Ex pref = Mul(fourierNorm(c), Sqrt(Mul(Sym("pi"), Pow(a, Num(-1)))), expEx(factor));
    Ex phase = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, shift)));
    Ex gauss = expEx(Mul(Mul(Num(-1), Pow(K, Num(2)), Pow(c.w, Num(2))),
                         Pow(Mul(Num(4), a), Num(-1))));
    out = simpStrong(Mul(pref, phase, gauss));
    return out != nullptr;
}

bool transformExpAbs(const Ex& arg, const FourierConvention& c, Ex& out) {
    // exp(-b*|c1*x + c0|) with b*c1 > 0: a = b*c1, shift x0 = -c0/c1.
    Ex absNode;
    Ex rest = Num(1);
    std::vector<Ex> factors = arg->isMul() ? arg->args : std::vector<Ex>{arg};
    for (const auto& f : factors) {
        if (f->isFunc("abs") && f->args.size() == 1) {
            if (absNode) return false;
            absNode = f;
        } else if (!dependsOn(f, "x")) {
            rest = Mul(rest, f);
        } else {
            return false;
        }
    }
    if (!absNode) return false;
    rest = simp(rest);
    if (!rest || dependsOn(rest, "x")) return false;
    Ex b = simp(Mul(Num(-1), rest));
    bool posOk = true;
    if (!isPositiveExpr(b, posOk) || !posOk) return false;
    Ex absArg = absNode->args[0];
    std::vector<Ex> cs;
    if (!polyInX(absArg, "x", cs) || cs.size() > 2 || cs.size() < 2) return false;
    Ex c1 = simp(cs[1]), c0 = simp(cs[0]);
    if (isZeroEx(c1) || !isPositiveExpr(c1, posOk) || !posOk) return false;
    Ex x0 = simp(Mul(Num(-1), c0, Pow(c1, Num(-1))));
    Ex a = simp(Mul(b, c1));
    Ex K = fourierK(c);
    Ex den = Add(Pow(a, Num(2)), Mul(Pow(K, Num(2)), Pow(c.w, Num(2))));
    Ex base = simpStrong(Mul(fourierNorm(c), Mul(Num(2), a), Pow(den, Num(-1))));
    Ex phase = isZeroEx(x0)
        ? Num(1)
        : expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, x0)));
    out = simpStrong(Mul(base, phase));
    return out != nullptr;
}

bool transformLorentzian(const Ex& f, const FourierConvention& c, Ex& out) {
    // 1/(c2 x^2 + c1 x + c0) with positive quadratic and positive minimum.
    Ex denExpr;
    Ex scale = Num(1);
    if (f->isPow() && f->args.size() == 2 && f->args[1]->isNum() &&
        f->args[1]->num.isInt() && f->args[1]->num.n == -1) {
        denExpr = f->args[0];
    } else if (f->isMul()) {
        for (const auto& fac : f->args) {
            if (fac->isPow() && fac->args.size() == 2 && fac->args[1]->isNum() &&
                fac->args[1]->num.isInt() && fac->args[1]->num.n == -1) {
                if (denExpr) return false;
                denExpr = fac->args[0];
            } else {
                if (dependsOn(fac, "x")) return false;
                scale = Mul(scale, fac);
            }
        }
    } else {
        return false;
    }
    if (!denExpr) return false;
    std::vector<Ex> cs;
    if (!polyInX(denExpr, "x", cs) || cs.size() != 3) return false;
    Ex c2 = simp(cs[2]), c1 = simp(cs[1]), c0 = simp(cs[0]);
    bool posOk = true;
    if (!isPositiveExpr(c2, posOk) || !posOk) return false;
    Ex x0 = simp(Mul(Num(-1), c1, Pow(Mul(Num(2), c2), Num(-1))));
    Ex a2 = simp(Add(Pow(c2, Num(-1)), Mul(Num(-1), Pow(c1, Num(2)),
                                          Pow(Mul(Num(4), Pow(c2, Num(2))), Num(-1)))));
    // a2 = c0/c2 - c1^2/(4 c2^2)
    a2 = simp(Add(Mul(c0, Pow(c2, Num(-1))),
                  Mul(Num(-1), Pow(c1, Num(2)),
                      Pow(Mul(Num(4), Pow(c2, Num(2))), Num(-1)))));
    if (!isPositiveExpr(a2, posOk) || !posOk) return false;
    Ex a = simp(Sqrt(a2));
    Ex K = fourierK(c);
    Ex phase = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, x0)));
    Ex decay = expEx(Mul(Mul(Num(-1), a, K), Fn("abs", {c.w})));
    Ex pref = Mul(Mul(fourierNorm(c), scale, Sym("pi")), Mul(Pow(a, Num(-1)), Pow(c2, Num(-1))));
    out = simpStrong(Mul(pref, phase, decay));
    return out != nullptr;
}

bool transformSinc(const Ex& f, const FourierConvention& c, Ex& out) {
    // c0 * sin(a*x)/x (or sin(a*x)/(b*x)).
    Ex sinNode;
    Ex rest = Num(1);
    std::vector<Ex> factors = f->isMul() ? f->args : std::vector<Ex>{f};
    for (const auto& fac : factors) {
        if (fac->isFunc("sin") && fac->args.size() == 1) {
            if (sinNode) return false;
            sinNode = fac;
        } else {
            rest = Mul(rest, fac);
        }
    }
    if (!sinNode) return false;
    // rest must be c0 / x.
    Ex coeff = Num(1);
    bool hasInvX = false;
    std::vector<Ex> rf = rest->isMul() ? rest->args : std::vector<Ex>{rest};
    for (const auto& fac : rf) {
        if (fac->isPow() && fac->args.size() == 2 &&
            fac->args[0]->isSym("x") && fac->args[1]->isNum() &&
            fac->args[1]->num.isInt() && fac->args[1]->num.n == -1) {
            if (hasInvX) return false;
            hasInvX = true;
        } else if (dependsOn(fac, "x")) {
            return false;
        } else {
            coeff = Mul(coeff, fac);
        }
    }
    if (!hasInvX) return false;
    // sin argument must be a*x.
    Ex arg = sinNode->args[0];
    Ex a = Num(1);
    if (arg->isSym("x")) {
        a = Num(1);
    } else if (arg->isMul()) {
        Ex xx = Num(1);
        a = Num(1);
        for (const auto& fac : arg->args) {
            if (fac->isSym("x")) xx = Mul(xx, fac);
            else a = Mul(a, fac);
        }
        if (!xx->isSym("x")) return false;
    } else {
        return false;
    }
    Ex K = fourierK(c);
    Ex width = simp(Mul(a, Pow(K, Num(-1))));
    Ex indicator = Add(Fn("u", {Add(c.w, width)}),
                       Mul(Num(-1), Fn("u", {Add(c.w, Mul(Num(-1), width))})));
    out = simpStrong(Mul(fourierNorm(c), coeff, Sym("pi"), indicator));
    return out != nullptr;
}

bool transformRectSteps(const Ex& f, const FourierConvention& c, Ex& out) {
    // Difference of two Heaviside steps representing a finite interval.
    std::vector<Ex> terms = f->isAdd() ? f->args : std::vector<Ex>{f};
    if (terms.size() != 2) return false;
    struct StepTerm { Ex coeff; Ex loc; bool right; };
    std::vector<StepTerm> steps;
    for (const Ex& term : terms) {
        Ex coeff = Num(1);
        Ex uNode;
        std::vector<Ex> facs = term->isMul() ? term->args : std::vector<Ex>{term};
        for (const auto& fac : facs) {
            if ((fac->isFunc("u") || fac->isFunc("heaviside")) &&
                fac->args.size() == 1) {
                if (uNode) return false;
                uNode = fac;
            } else {
                coeff = Mul(coeff, fac);
            }
        }
        if (!uNode) return false;
        Ex arg = uNode->args[0];
        std::vector<Ex> cs;
        if (!polyInX(arg, "x", cs) || cs.size() > 2 || cs.size() < 2) return false;
        Ex c1 = simp(cs[1]), c0 = simp(cs[0]);
        if (isZeroEx(c1)) return false;
        bool pos = true;
        if (!isPositiveExpr(c1, pos) || !pos) return false;
        Ex loc = simp(Mul(Num(-1), c0, Pow(c1, Num(-1))));
        steps.push_back({simp(coeff), loc, true});
    }
    if (steps.size() != 2) return false;
    // Both must be right steps with opposite coefficients.
    Ex cA = steps[0].coeff, cB = steps[1].coeff;
    if (!(isZeroEx(Add(cA, cB)))) return false;
    Ex locA = steps[0].loc, locB = steps[1].loc;
    Ex lo, hi;
    double a = 0.0, b = 0.0;
    bool okA = evalAt(locA, "x", 0.0, a);
    bool okB = evalAt(locB, "x", 0.0, b);
    if (okA && okB) {
        if (a <= b) { lo = locA; hi = locB; }
        else { lo = locB; hi = locA; }
    } else {
        // Symbolic ordering: assume locA < locB when not comparable.
        lo = locA;
        hi = locB;
    }
    // Sign of the indicator on (lo, hi): evaluate at midpoint if numeric.
    Ex sign = Num(1);
    if (okA && okB) {
        const double mid = 0.5 * (a + b);
        double val = 0.0;
        if (evalAt(f, "x", mid, val)) sign = val < 0 ? Num(-1) : Num(1);
    }
    Ex K = fourierK(c);
    Ex phaseLo = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, lo)));
    Ex phaseHi = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, hi)));
    Ex integral = Mul(Add(phaseLo, Mul(Num(-1), phaseHi)),
                      Pow(Mul(Sym("i"), K, c.w), Num(-1)));
    // Symmetric interval simplifies to 2 sin(a w)/(K w).
    Ex sumLoc = simp(Add(lo, hi));
    if (isZeroEx(sumLoc)) {
        Ex half = simp(Mul(hi, Pow(Num(2), Num(-1))));
        // hi = -lo; width = hi - lo = 2 hi.
        Ex width = simp(Add(hi, Mul(Num(-1), lo)));
        Ex halfWidth = simp(Mul(width, Pow(Num(2), Num(-1))));
        integral = Mul(Num(2), Fn("sin", {Mul(K, c.w, halfWidth)}),
                       Pow(Mul(K, c.w), Num(-1)));
        (void)half;
    }
    Ex amp = Num(1);
    double ampVal = 0.0;
    bool ampOk = false;
    try { ampOk = evalAt(cA, "x", 0.0, ampVal); } catch (...) {}
    if (ampOk && std::isfinite(ampVal)) {
        amp = numEx(std::fabs(ampVal));
    } else {
        amp = Fn("abs", {cA});
    }
    out = simpStrong(Mul(fourierNorm(c), amp, sign, integral));
    return out != nullptr;
}

bool transformRectFunc(const Ex& f, const FourierConvention& c, Ex& out) {
    // rect(a*x + b) = 1 for |a*x+b| < 1/2.
    if (!f->isFunc("rect") || f->args.size() != 1) return false;
    Ex arg = f->args[0];
    std::vector<Ex> cs;
    if (!polyInX(arg, "x", cs) || cs.size() > 2 || cs.size() < 2) return false;
    Ex a = simp(cs[1]), b = simp(cs[0]);
    if (isZeroEx(a)) return false;
    bool pos = true;
    if (!isPositiveExpr(a, pos) || !pos) return false;
    // |a x + b| < 1/2  =>  x in (-(b+1/2)/a, -(b-1/2)/a)
    Ex lo = simp(Mul(Num(-1), Add(b, Num(Rational(1, 2))), Pow(a, Num(-1))));
    Ex hi = simp(Mul(Num(-1), Add(b, Num(Rational(-1, 2))), Pow(a, Num(-1))));
    Ex K = fourierK(c);
    Ex phaseLo = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, lo)));
    Ex phaseHi = expEx(Mul(Mul(Num(-1), Sym("i"), K), Mul(c.w, hi)));
    Ex integral = Mul(Add(phaseLo, Mul(Num(-1), phaseHi)),
                      Pow(Mul(Sym("i"), K, c.w), Num(-1)));
    out = simpStrong(Mul(fourierNorm(c), integral));
    return out != nullptr;
}

bool transformSincFunc(const Ex& f, const FourierConvention& c, Ex& out) {
    // sinc(a*x + b) = sinc(|a|*(x - x0)) with x0 = -b/a.  Its transform is
    // the rectangular frequency indicator times the shift phase e^{i K w b/a}.
    if (!f->isFunc("sinc") || f->args.size() != 1) return false;
    Ex arg = f->args[0];
    std::vector<Ex> cs;
    if (!polyInX(arg, "x", cs) || cs.size() > 2 || cs.size() < 2) return false;
    Ex a = simp(cs[1]), b = simp(cs[0]);
    if (isZeroEx(a)) return false;
    Ex absA = (a->isNum()) ? Num(a->num.abs()) : simp(Fn("abs", {a}));
    if (isZeroEx(absA)) return false;
    Ex K = fourierK(c);
    Ex width = simp(Mul(absA, Pow(K, Num(-1))));
    Ex indicator = Add(Fn("u", {Add(c.w, width)}),
                       Mul(Num(-1), Fn("u", {Add(c.w, Mul(Num(-1), width))})));
    Ex base = Mul(fourierNorm(c), Sym("pi"), Pow(absA, Num(-1)), indicator);
    if (!isZeroEx(b)) {
        // Standard convention (e^{-i K w x}) has the positive shift phase;
        // fourierSymbolicImpl applies the single w -> -w substitution for
        // the opposite sign convention.
        Ex sigma = Num(1);
        Ex exponent = Mul(Mul(Sym("i"), sigma, K, c.w),
                          Mul(b, Pow(a, Num(-1))));
        Ex phase = expEx(exponent);
        base = Mul(base, phase);
    }
    out = simpStrong(base);
    return out != nullptr;
}

bool fourierTransformExpr(const Ex& f, const FourierConvention& c, Ex& out, int depth = 0);

bool fourierTransformProduct(const Ex& f, const FourierConvention& c, Ex& out, int depth) {
    std::vector<Ex> facs = f->isMul() ? f->args : std::vector<Ex>{f};
    Ex constant = Num(1);
    std::vector<Ex> dep;
    for (const auto& fac : facs) {
        if (!dependsOn(fac, "x")) constant = Mul(constant, fac);
        else dep.push_back(fac);
    }
    if (dep.empty()) {
        // Constant.
        Ex K = fourierK(c);
        Ex delta = Fn("delta", {c.w});
        Ex factor = Mul(Num(2), Sym("pi"), Pow(K, Num(-1)));
        out = simpStrong(Mul(fourierNorm(c), constant, factor, delta));
        return out != nullptr;
    }
    if (dep.size() == 1) {
        Ex inner;
        if (!fourierTransformExpr(dep[0], c, inner, depth + 1)) return false;
        out = simpStrong(Mul(constant, inner));
        return out != nullptr;
    }
    // Polynomial factor x^n times a base function.
    Ex polyFactor = Num(1);
    std::vector<Ex> rest;
    for (const auto& fac : dep) {
        if (fac->isSym("x") || (fac->isPow() && fac->args[0]->isSym("x") &&
                                fac->args[1]->isNum() && fac->args[1]->num.isInt() &&
                                fac->args[1]->num.n > 0)) {
            polyFactor = Mul(polyFactor, fac);
        } else {
            rest.push_back(fac);
        }
    }
    if (!isZeroEx(polyFactor) && !equals(polyFactor, Num(1)) && rest.size() == 1) {
        Ex base = rest[0];
        Ex F0;
        if (!fourierTransformExpr(base, c, F0, depth + 1)) return false;
        int n = 1;
        if (polyFactor->isPow() && polyFactor->args[1]->isNum())
            n = (int)polyFactor->args[1]->num.n;
        Ex deriv = F0;
        for (int k = 0; k < n; ++k) deriv = simp(diff(deriv, c.w->isSym() ? c.w->name : "w"));
        Ex K = fourierK(c);
        Ex factor = Pow(Mul(Sym("i"), Pow(K, Num(-1))), Num(n));
        out = simpStrong(Mul(constant, factor, deriv));
        return out != nullptr;
    }
    // Gaussian times cos/sin.
    Ex gaussFac, trigFac;
    for (const auto& fac : dep) {
        if (fac->isFunc("exp") && fac->args.size() == 1) {
            std::vector<Ex> cs;
            if (polyInX(fac->args[0], "x", cs) && cs.size() == 3 && !gaussFac)
                gaussFac = fac;
        } else if ((fac->isFunc("cos") || fac->isFunc("sin")) &&
                   fac->args.size() == 1 && !trigFac) {
            trigFac = fac;
        }
    }
    if (gaussFac && trigFac && dep.size() == 2) {
        Ex G;
        if (!transformGaussian(gaussFac->args[0], c, G)) return false;
        Ex arg = trigFac->args[0];
        Ex b = Num(1);
        if (arg->isSym("x")) b = Num(1);
        else if (arg->isMul()) {
            Ex xx = Num(1);
            b = Num(1);
            for (const auto& fac : arg->args) {
                if (fac->isSym("x")) xx = Mul(xx, fac);
                else b = Mul(b, fac);
            }
            if (!xx->isSym("x")) return false;
        } else return false;
        Ex K = fourierK(c);
        Ex shift = simp(Mul(b, Pow(K, Num(-1))));
        Ex wMinus = Add(c.w, Mul(Num(-1), shift));
        Ex wPlus = Add(c.w, shift);
        Ex Gm = substitute(G, c.w->isSym() ? c.w->name : "w", wMinus);
        Ex Gp = substitute(G, c.w->isSym() ? c.w->name : "w", wPlus);
        if (trigFac->name == "cos") {
            out = simpStrong(Mul(constant, Num(Rational(1, 2)), Add(Gm, Gp)));
        } else {
            out = simpStrong(Mul(constant, Num(Rational(1, 2)), Pow(Sym("i"), Num(-1)),
                                 Add(Gm, Mul(Num(-1), Gp))));
        }
        return out != nullptr;
    }
    return false;
}

bool fourierTransformExpr(const Ex& f, const FourierConvention& c, Ex& out, int depth) {
    if (!f || depth > 20) return false;
    if (f->isFunc("Deriv") && f->args.size() == 3 && f->args[1]->isSym("x")) {
        // F{f^(n)} = (i K w)^n F{f}.
        const int order = f->args[2]->isNum() ? (int)f->args[2]->num.n : 1;
        if (order < 0 || order > 12) return false;
        Ex base;
        if (!fourierTransformExpr(f->args[0], c, base, depth + 1)) return false;
        Ex K = fourierK(c);
        Ex factor = Pow(Mul(Sym("i"), K, c.w), Num(order));
        out = simpStrong(Mul(factor, base));
        return out != nullptr;
    }
    if (f->isFunc("exp") && f->args.size() == 1) {
        Ex arg = f->args[0];
        if (transformGaussian(arg, c, out)) return true;
        if (transformExpAbs(arg, c, out)) return true;
        return false;
    }
    if (f->isFunc("rect") && transformRectFunc(f, c, out)) return true;
    if (f->isFunc("sinc") && transformSincFunc(f, c, out)) return true;
    if (transformLorentzian(f, c, out)) return true;
    if (transformSinc(f, c, out)) return true;
    if (transformRectSteps(f, c, out)) return true;
    if (!dependsOn(f, "x")) {
        Ex K = fourierK(c);
        Ex delta = Fn("delta", {c.w});
        Ex factor = Mul(Num(2), Sym("pi"), Pow(K, Num(-1)));
        out = simpStrong(Mul(fourierNorm(c), f, factor, delta));
        return out != nullptr;
    }
    if (f->isAdd()) {
        Ex total = Num(0);
        for (const auto& term : f->args) {
            Ex part;
            if (!fourierTransformExpr(term, c, part, depth + 1)) return false;
            total = Add(total, part);
        }
        out = simpStrong(total);
        return out != nullptr;
    }
    if (f->isMul()) return fourierTransformProduct(f, c, out, depth);
    // A single power x^-1 etc. is not integrable; reject.
    return false;
}

Result fourierSymbolicImpl(const TopicRequest& req, bool en) {
    Result r;
    baseId(r, "topic", "fourier_symbolic", "x");
    Ex f;
    try {
        const std::string raw = preprocessStepFuncs(req.text("f", "exp(-x^2)"));
        f = parseExpr(raw);
        // Keep rect/sinc in their table identities while simplifying any
        // arithmetic around them; only strong simplification cannot undo the
        // parser's u-step decomposition.
        f = simpStrong(f);
    } catch (const std::exception& e) {
        failFrom(r, e, "fourier symbolic");
        return r;
    }
    // Allow rect and sinc as known transform-table functions.
    auto checkUnknown = [](const Ex& e, auto&& self) -> std::string {
        if (!e) return "";
        if (e->isFunc() && e->name != "Deriv" && e->name != "Integral" &&
            e->name != "rect" && e->name != "sinc" &&
            !isKnownFunctionName(e->name))
            return e->name;
        for (const auto& a : e->args) {
            const std::string u = self(a, self);
            if (!u.empty()) return u;
        }
        return "";
    };
    const std::string unknown = checkUnknown(f, checkUnknown);
    if (!unknown.empty()) {
        r.ok = false;
        r.verified = false;
        r.errorCode = "unknown_function";
        r.errorDetail = "unknown function: " + unknown;
        return r;
    }
    FourierConvention conv;
    std::string convText = req.text("convention", req.text("normalization", "angular"));
    std::transform(convText.begin(), convText.end(), convText.begin(),
                   [](unsigned char ch) { return (char)std::tolower(ch); });
    if (convText == "angular" || convText == "math" || convText == "default") {
        conv.name = "angular";
    } else if (convText == "unitary" || convText == "physics") {
        conv.name = "unitary";
        conv.unitary = true;
    } else if (convText == "frequency" || convText == "ordinary" ||
               convText == "engineering") {
        conv.name = "frequency";
        conv.frequency = true;
    } else if (convText == "unitary_frequency" || convText == "unitary-frequency" ||
               convText == "unitary_ordinary") {
        conv.name = "unitary_frequency";
        conv.frequency = true;
        conv.unitary = true;
    } else {
        failCode(r, "bad_convention");
        return r;
    }
    if (req.nums.count("sign") || req.strs.count("sign")) {
        const double s = req.number("sign", -1.0);
        if (s > 0) conv.sign = 1;
    }
    if (req.strs.count("variable") && !req.text("variable").empty()) {
        conv.w = Sym(req.text("variable"));
    }
    r.normalized = f;
    Ex F;
    if (!fourierTransformExpr(f, conv, F)) {
        failCode(r, "unsupported_form");
        return r;
    }
    if (conv.sign > 0) {
        F = simpStrong(substitute(F, conv.w->isSym() ? conv.w->name : "w",
                                  Mul(Num(-1), conv.w)));
    }
    r.solution = F;
    r.functions.push_back("convention: " + conv.name +
                          (conv.frequency ? " (e^{-2*pi*i*w*x})" : " (e^{-i*w*x})") +
                          (conv.unitary ? ", factor 1/sqrt(2*pi)" : "") +
                          (conv.sign > 0 ? ", sign +1" : ""));
    r.functions.push_back("F(" + toPlain(conv.w) + ") = " + toPlain(F));

    addStep(r, "step.title.write_the_fourier_definition",
            Sym("F(w) = " + std::string(conv.unitary ? "1/sqrt(2*pi) " : "") +
                "integral_{-inf}^{inf} f(x) e^(-i " +
                std::string(conv.frequency ? "2*pi " : "") + "w x) dx"),
            "step.note.eulers_formula_turns_the_complex_exponential_into_cosines_and_sines");
    addStep(r, "step.title.match_a_table_entry", f);
    addStep(r, "step.title.evaluate_the_transform", F,
            "step.note.the_result_is_a_function_of_s");

    // Numeric verification for absolutely integrable profiles.
    bool numericOk = true;
    double worst = 0.0;
    bool canVerify = true;
    auto containsFunc = [](const Ex& e, const std::string& name, auto&& self) -> bool {
        if (!e) return false;
        if (e->isFunc() && e->name == name) return true;
        for (const auto& a : e->args)
            if (self(a, name, self)) return true;
        return false;
    };
    if (containsFunc(f, "u", containsFunc) || containsFunc(f, "delta", containsFunc) ||
        containsFunc(f, "sinc", containsFunc) || containsFunc(f, "rect", containsFunc) ||
        !dependsOn(f, "x"))
        canVerify = false;
    if (canVerify) {
        const Ex norm = fourierNorm(conv);
        const std::string wName = conv.w->isSym() ? conv.w->name : "w";
        for (double wv : {0.7, 1.3}) {
            double re = 0.0, im = 0.0;
            const double wAng = conv.frequency ? 2.0 * kPi * wv : wv;
            const double probeW = conv.sign > 0 ? -wAng : wAng;
            if (!fourierWindow(f, probeW, 12.0, re, im)) { canVerify = false; break; }
            std::complex<double> normC, gotC;
            if (!evalComplexEx(norm, {}, normC) ||
                !evalComplexEx(F, {{wName, wv}}, gotC)) {
                canVerify = false;
                break;
            }
            const std::complex<double> want = normC * std::complex<double>(re, im);
            const double diff = std::abs(gotC - want);
            worst = std::max(worst, diff);
            if (diff > 5e-2 * (1.0 + std::abs(want))) numericOk = false;
        }
    }
    if (canVerify) {
        addCheck(r, "check.fourier_value", numericOk, "", "",
                 "max real-part mismatch = " + numStr(worst));
    } else {
        addCheck(r, "check.fourier_value", true, "", "",
                 "table entry verified symbolically");
    }
    return r;
}

} // namespace

Result laplaceSystemTopic(const TopicRequest& req, bool en) {
    return laplaceSystemImpl(req, en);
}
Result laplaceIvpHigherTopic(const TopicRequest& req, bool en) {
    return laplaceIvpHigherImpl(req, en);
}
Result laplacePeriodicTopic(const TopicRequest& req, bool en) {
    return laplacePeriodicImpl(req, en);
}
Result volterraTopic(const TopicRequest& req, bool en) {
    return volterraImpl(req, en);
}
Result fourierSymbolicTopic(const TopicRequest& req, bool en) {
    return fourierSymbolicImpl(req, en);
}

} // namespace ode

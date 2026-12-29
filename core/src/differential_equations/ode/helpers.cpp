// infinit — ordinary differential equation solver: helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "differential_equations/ode/internal.hpp"

namespace ode {

using namespace ode_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

bool isZero(const Ex& e) {
    try { return simplify(e)->isZero(); } catch (...) { return false; }
}

Ex Cst(int i) {
    if (i <= 1) return Sym("C");
    return Sym("C" + std::to_string(i));
}

size_t exprSize(const Ex& a) {
    if (!a) return 0;
    size_t n = 1;
    for (auto& x : a->args) n += exprSize(x);
    return n;
}

bool dependsOnY(const Ex& e, const std::string& y) { return dependsOn(e, y); }

bool isLinearIn(const Ex& e, const std::string& y) {
    // e is polynomial of degree <=1 in y
    std::vector<Ex> c;
    if (!polyCoeffs(expand(e), y, c)) return false;
    return c.size() <= 2;
}

// decompose expanded expression into sum of coeff * y^exp
bool powerTerms(const Ex& e0, const std::string& y, std::vector<TermPow>& out) {
    Ex e = expand(e0);
    std::vector<Ex> terms = e->isAdd() ? e->args : std::vector<Ex>{e};
    std::map<Ex, Ex, ExLess> m;
    for (auto& t : terms) {
        std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
        Ex coeff = Num(1), ex = Num(0);
        for (auto& f : facs) {
            if (f->isSym(y)) { ex = Add(ex, Num(1)); continue; }
            if (f->isPow() && f->args[0]->isSym(y) && f->args[1]->isNum()) {
                ex = Add(ex, f->args[1]);
                continue;
            }
            if (dependsOn(f, y)) return false;
            coeff = Mul(coeff, f);
        }
        auto it = m.find(ex);
        if (it == m.end()) m.emplace(ex, coeff);
        else it->second = Add(it->second, coeff);
    }
    out.clear();
    for (auto& kv : m) {
        if (kv.second->isZero()) continue;
        out.push_back({kv.first, kv.second});
    }
    return true;
}

Ex coeffOf(const std::vector<TermPow>& ts, long long exp) {
    for (auto& t : ts) if (t.exp->isNum() && t.exp->num == Rational(exp)) return t.coeff;
    return Num(0);
}

std::string jsonEscapeStr(const std::string& v) {
    std::string out;
    out.reserve(v.size() + 8);
    for (char c : v) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    return out;
}

std::string pjson(
    std::initializer_list<std::pair<std::string, std::string>> kv) {
    std::string out = "{";
    for (const auto& item : kv) {
        if (out.size() > 1) out += ",";
        out += "\"" + item.first + "\":\"" + jsonEscapeStr(item.second) + "\"";
    }
    out += "}";
    return out;
}

void addStepKey(Result& r, const std::string& titleKey, const Ex& math,
                        const std::string& noteKey, const std::string& params,
                        const std::string& noteMath) {
    Step s;
    s.titleKey = titleKey;
    s.math = math;
    s.noteKey = noteKey;
    s.params = params;
    s.noteMath = noteMath;
    r.steps.push_back(std::move(s));
}

void addCheckKey(Result& r, const std::string& nameKey, bool ok,
                        const std::string& detailKey, const std::string& params) {
    Check c;
    c.nameKey = nameKey;
    c.ok = ok;
    c.detailKey = detailKey;
    c.params = params;
    r.checks.push_back(std::move(c));
}

Ex expOf(const Ex& e) { return Fn("exp", {e}); }

Ex lnAbs(const Ex& e) { return Fn("ln", {Fn("abs", {e})}); }

// e^(a+b) as a product, and e^(k ln u) as u^k.  Separable solutions are
// frequently ln|y| = rest, so exponentiating has to distribute over the sum
// before the explicit solution can be simplified (e.g. y' = y/x gives Cx,
// not exp(ln|x| + C)).
Ex expOfSum(const Ex& arg) {
    if (!arg || !arg->isAdd()) return expOf(arg);
    Ex product = Num(1);
    for (auto& term : arg->args) {
        Ex coeff = Num(1);
        Ex lnArg = nullptr;
        if (term->isFunc("ln") && term->args.size() == 1) {
            lnArg = term->args[0];
        } else if (term->isMul()) {
            std::vector<Ex> rest;
            for (auto& f : term->args) {
                if (!lnArg && f->isFunc("ln") && f->args.size() == 1) {
                    lnArg = f->args[0];
                    continue;
                }
                rest.push_back(f);
            }
            if (!lnArg) {
                product = Mul(product, expOf(term));
                continue;
            }
            coeff = rest.empty() ? Num(1) : Mul(rest);
        } else {
            product = Mul(product, expOf(term));
            continue;
        }
        product = Mul(product, Pow(lnArg, coeff));
    }
    return product;
}

// solve y' + P y = Q exactly
Ex solveLinearODE(const std::string& x, const Ex& Pcoef, const Ex& Q, Ex* muOut,
                         Ex* intOut) {
    Ex X = Sym(x);
    bool closed1 = false, closed2 = false;
    Ex intP = integrate(Pcoef, x, &closed1);
    // standard convention: x > 0 for the integrating factor
    {
        std::function<Ex(const Ex&)> pos = [&](const Ex& e) -> Ex {
            if (!e) return e;
            // μ is only defined up to sign, so drop every absolute value.
            if (e->isFunc("abs") && e->args.size() == 1) return e->args[0];
            if (e->args.empty()) return e;
            std::vector<Ex> v;
            for (auto& a : e->args) v.push_back(pos(a));
            switch (e->kind) {
                case Kind::Add: return Add(v);
                case Kind::Mul: return Mul(v);
                case Kind::Pow: return Pow(v[0], v[1]);
                case Kind::Func: return Fn(e->name, v);
                default: return e;
            }
        };
        intP = pos(intP);
    }
    Ex mu = simplify(expOf(intP));
    Ex rhs = simplify(Mul(mu, Q));
    Ex intRhs = integrate(rhs, x, &closed2);
    Ex sol = simplify(Mul(Add(Cst(1), intRhs), Pow(mu, Num(-1))));
    // Distribute the integrating factor when it collapses the answer
    // (e.g. e^{x²/2+x}(C + 2e^{-x²/2-x}) -> C·e^{x²/2+x} + 2).
    if (exprSize(sol) < 600) {
        Ex ex = simplify(expand(sol));
        if (exprSize(ex) < exprSize(sol)) sol = ex;
    }
    if (muOut) *muOut = mu;
    if (intOut) *intOut = intRhs;
    (void)closed1; (void)closed2; (void)X;
    return sol;
}

// try to turn an implicit equation expr = C into y = ...
Ex numeratorOf(const Ex& e) {
    if (!e) return e;
    if (e->isPow() && e->args[1]->isNum() && e->args[1]->num.isInt() && e->args[1]->num.n < 0) return Num(1);
    if (e->isMul()) {
        std::vector<Ex> v;
        for (auto& f : e->args) {
            Ex n = numeratorOf(f);
            if (!n->isOne()) v.push_back(n);
        }
        return v.empty() ? Num(1) : Mul(v);
    }
    return e;
}

Ex tryExplicit(const Ex& eq, const std::string& x, const std::string& y,
                      bool allowEvenPower, bool keepLogConstant) {
    Ex s = simplify(eq);
    if (!dependsOn(s, y)) return nullptr;
    Ex lin = solveLinear(s, y);
    if (lin) return simplify(lin);
    // Clear denominators and retry: e.g. −x − 1/y = C becomes linear in y.
    try {
        Ex frac = together(s);
        Ex num = numeratorOf(frac);
        if (num && !equals(num, s)) {
            Ex l2 = solveLinear(num, y);
            if (l2) return simplify(l2);
        }
    } catch (...) {}
    // logarithm form: sum of terms; isolate k*ln|y| (+ const in y) = rest(x)
    Ex e = expand(s);
    std::vector<Ex> terms = e->isAdd() ? e->args : std::vector<Ex>{e};
    Ex ypart = Num(0), rest = Num(0);
    for (auto& t : terms) {
        if (dependsOn(t, y)) ypart = Add(ypart, t);
        else rest = Add(rest, t);
    }
    if (ypart->isZero()) return nullptr;
    // pattern: k*ln|A(y)| with A affine in y.  The classical case A = y is
    // the common one, but separable linear equations produce ln|a y + b|.
    Rational k(1);
    bool ok = false;
    Ex lnArg = nullptr;
    std::vector<Ex> yf = ypart->isMul() ? ypart->args : std::vector<Ex>{ypart};
    for (auto& f : yf) {
        if (f->isNum()) { k = k * f->num; continue; }
        if (f->isFunc("ln") && !lnArg) {
            Ex inner = f->args[0]->isFunc("abs") ? f->args[0]->args[0] : f->args[0];
            if (dependsOn(inner, y)) { lnArg = inner; ok = true; continue; }
        }
        ok = false;
        break;
    }
    if (ok && lnArg && !k.isZero()) {
        // k ln|A| + rest = 0 -> A = exp(-rest/k).  A constant term in rest
        // only rescales the arbitrary constant, so drop it unless the caller
        // already fixed that constant (an initial value problem).
        Ex restUse = rest;
        if (!keepLogConstant) {
            Ex varying = Num(0);
            if (rest->isAdd()) {
                for (auto& t : rest->args) {
                    if (dependsOn(t, x)) varying = Add(varying, t);
                }
            } else if (dependsOn(rest, x)) {
                varying = rest;
            }
            restUse = varying;
        }
        Ex arg = expand(simplify(Mul(Num(-1), restUse, Pow(Num(k), Num(-1)))));
        Ex target = expOfSum(arg);
        if (!keepLogConstant) target = Mul(Cst(1), target);
        if (lnArg->isSym(y)) return stripAbs(simplify(target));
        Ex lin = solveLinear(Add(lnArg, Mul(Num(-1), target)), y);
        if (lin) return stripAbs(simplify(lin));
        return nullptr;
    }
    // single invertible function of y: k·F(y) + rest = 0
    try {
        Ex kk = Num(1);
        std::string fname;
        Ex farg;
        std::vector<Ex> mf = ypart->isMul() ? ypart->args : std::vector<Ex>{ypart};
        bool good = true;
        for (auto& f : mf) {
            // A factor that does not depend on y is part of the coefficient,
            // even when it is symbolic (for example sqrt(2/C)).
            if (!dependsOn(f, y)) { kk = Mul(kk, f); continue; }
            if (f->isFunc() && f->args.size() == 1 && dependsOn(f->args[0], y) && fname.empty()) {
                fname = f->name;
                farg = f->args[0];
                continue;
            }
            good = false;
            break;
        }
        static const std::map<std::string, std::string> inv = {
            {"atan", "tan"}, {"tan", "atan"}, {"asin", "sin"}, {"sin", "asin"},
            {"acos", "cos"}, {"cos", "acos"}, {"asinh", "sinh"}, {"sinh", "asinh"},
            {"acosh", "cosh"}, {"cosh", "acosh"}, {"atanh", "tanh"}, {"tanh", "atanh"},
            {"exp", "ln"}
        };
        auto it = inv.find(fname);
        if (good && it != inv.end() && !kk->isZero()) {
            Ex rhs = simplify(expand(Mul(Num(-1), rest, Pow(kk, Num(-1)))));
            Ex target = simplify(Fn(it->second, {rhs}));
            Ex ysol = solveLinear(Add(farg, Mul(Num(-1), target)), y);
            if (ysol) return simplify(ysol);
        }
    } catch (...) {}
    // A single power of y: k·y^n + rest = 0, including negative n such as
    // p^(-2) from the separable equation p' = p^3.
    try {
        Ex kk = Num(1), base = nullptr, expo = nullptr;
        std::vector<Ex> mf = ypart->isMul() ? ypart->args : std::vector<Ex>{ypart};
        bool good = true;
        for (auto& f : mf) {
            if (!dependsOn(f, y)) { kk = Mul(kk, f); continue; }
            if (f->isSym(y) && !base) { base = f; expo = Num(1); continue; }
            if (f->isPow() && f->args[0]->isSym(y) && f->args[1]->isNum() && !base) {
                base = f->args[0];
                expo = f->args[1];
                continue;
            }
            good = false;
            break;
        }
        // Isolating an even positive power would lose one branch (y² = R
        // gives y = ±√R), so by default only odd or negative powers are
        // inverted.  The order-reduction path opts in because it needs one
        // branch of p to continue and the other is recovered by the final
        // integration constant.
        const bool invertible = expo && !expo->num.isZero() &&
                                (allowEvenPower || expo->num.n % 2 != 0);
        if (good && base && invertible && !kk->isZero()) {
            Ex rhs = simplify(expand(Mul(Num(-1), rest, Pow(kk, Num(-1)))));
            Ex inv = Pow(expo, Num(-1));
            return simplify(Pow(rhs, inv));
        }
    } catch (...) {}
    return nullptr;
}

// Separable equations frequently integrate to a linear combination of several
// logarithms, e.g. ln|y+1| - ln|y-1| = 2x + C or a*ln|y| - a*ln|y-K| = r*x.
// Exponentiating the relation turns it into a polynomial equation in y whose
// coefficients depend on x through exp(R).  With a fixed initial value this
// recovers the explicit branch (tanh, logistic, Bernoulli...) while keeping
// the sign ambiguity resolved by the caller's initial-condition check.
std::vector<Ex> explicitLogFormulaCandidates(const Ex& eq, const std::string& x,
                                             const std::string& y,
                                             bool allowEvenPower) {
    std::vector<Ex> out;
    try {
        Ex s = simplify(eq);
        if (!s || !dependsOn(s, y)) return out;
        Ex e = expand(s);
        std::vector<Ex> terms = e->isAdd() ? e->args : std::vector<Ex>{e};
        struct LogTerm { Ex arg; Rational k; };
        std::vector<LogTerm> logs;
        Ex rest = Num(0);
        for (const auto& t : terms) {
            if (!dependsOn(t, y)) {
                rest = Add(rest, t);
                continue;
            }
            Ex coeff = Num(1), arg = nullptr;
            std::vector<Ex> facs = t->isMul() ? t->args : std::vector<Ex>{t};
            bool good = true;
            for (const auto& f : facs) {
                if (!dependsOn(f, y)) {
                    if (!f->isNum()) { good = false; break; }
                    coeff = Mul(coeff, f);
                    continue;
                }
                if (f->isFunc("ln") && f->args.size() == 1 && !arg) {
                    Ex inner = f->args[0];
                    if (inner->isFunc("abs") && inner->args.size() == 1)
                        inner = inner->args[0];
                    if (!dependsOn(inner, y)) { good = false; break; }
                    arg = inner;
                    continue;
                }
                good = false;
                break;
            }
            if (!good || !arg || !coeff->isNum()) return out;
            Rational kv = coeff->num;
            if (kv.isZero()) continue;
            bool merged = false;
            const std::string key = toPlain(arg);
            for (auto& lt : logs) {
                if (!lt.arg) continue;
                if (toPlain(lt.arg) == key) {
                    lt.k = lt.k + kv;
                    merged = true;
                    break;
                }
            }
            if (!merged) logs.push_back({arg, kv});
        }
        logs.erase(std::remove_if(logs.begin(), logs.end(),
                                  [](const LogTerm& lt) { return lt.k.isZero(); }),
                   logs.end());
        if (logs.empty()) return out;

        long long L = 1;
        for (const auto& lt : logs) {
            const long long g = std::gcd(L, lt.k.d);
            const long long factor = lt.k.d / g;
            long long next = 0;
            if (mulOverflows(L, factor, &next)) return out;
            L = next;
        }
        std::vector<long long> exps(logs.size(), 0);
        for (size_t i = 0; i < logs.size(); ++i) {
            const long long factor = L / logs[i].k.d;
            if (mulOverflows(logs[i].k.n, factor, &exps[i])) return out;
        }
        long long egcd = 0;
        for (long long v : exps) {
            const unsigned long long av =
                v < 0 ? 0ULL - static_cast<unsigned long long>(v)
                      : static_cast<unsigned long long>(v);
            egcd = std::gcd(egcd, static_cast<long long>(av));
        }
        if (egcd == 0) return out;
        for (long long& v : exps) v /= egcd;

        const Rational rate(static_cast<long long>(L), egcd);
        Ex rhs = expand(Mul(Num(-rate), rest));
        Ex E = simplify(expOfSum(rhs));
        if (!E) return out;

        auto addCandidate = [&](const Ex& cand) {
            if (!cand) return;
            try {
                Ex c = simplify(cand);
                if (!c || dependsOn(c, y)) return;
                const std::string key = toPlain(c);
                for (const auto& old : out)
                    if (toPlain(old) == key) return;
                out.push_back(c);
            } catch (...) {}
        };
        auto coeffZero = [](const Ex& c) {
            if (!c) return true;
            try {
                Ex sc = simplify(c);
                return sc && sc->isZero();
            } catch (...) { return false; }
        };

        for (int sigma : {1, -1}) {
            Ex P = Num(1), N = Num(1);
            for (size_t i = 0; i < logs.size(); ++i) {
                const long long m = exps[i];
                if (m > 0) P = Mul(P, Pow(logs[i].arg, Num(m)));
                else if (m < 0) N = Mul(N, Pow(logs[i].arg, Num(-m)));
            }
            Ex poly = expand(Add(P, Mul(Num(-1), Mul(Num(sigma), E, N))));
            std::vector<Ex> cs;
            if (!polyCoeffs(poly, y, cs) || cs.empty()) continue;
            while (!cs.empty() && coeffZero(cs.back())) cs.pop_back();
            if (cs.size() == 2) {
                if (coeffZero(cs[1])) continue;
                Ex cand = simplify(Mul(Num(-1), cs[0], Pow(cs[1], Num(-1))));
                addCandidate(cand);
            } else if (cs.size() == 3) {
                Ex c0 = cs[0], c1 = cs[1], c2 = cs[2];
                if (coeffZero(c2)) continue;
                if (coeffZero(c1)) {
                    if (!allowEvenPower) continue;
                    Ex under = simplify(Mul(Num(-1), c0, Pow(c2, Num(-1))));
                    Ex root = simplify(Sqrt(under));
                    addCandidate(root);
                    addCandidate(simplify(Mul(Num(-1), root)));
                } else {
                    Ex disc = simplify(Add(Mul(c1, c1),
                                           Mul(Num(-4), c2, c0)));
                    Ex sq = simplify(Sqrt(disc));
                    Ex den = Mul(Num(2), c2);
                    addCandidate(simplify(Mul(Add(Mul(Num(-1), c1), sq),
                                              Pow(den, Num(-1)))));
                    addCandidate(simplify(Mul(Add(Mul(Num(-1), c1),
                                                  Mul(Num(-1), sq)),
                                              Pow(den, Num(-1)))));
                }
            }
        }
    } catch (...) {
        return out;
    }
    return out;
}

// ---------------------------------------------------------------- simplification retry
// When none of the supported forms matches, try a small set of exact
// normalisations (expand, together, clear denominators) and run the full
// classifier again on each distinct candidate.
Result trySimplifiedFallback(const Ex& F, const OdeOptions& opt) {
    if (opt.simplifyAttempts >= 2) return Result{};
    std::vector<Ex> candidates;
    std::set<std::string> dividedKeys;
    auto add = [&](const Ex& e) {
        if (!e) return;
        try {
            Ex s = simplify(e);
            std::string key = toPlain(s);
            if (key.empty()) return;
            for (auto& old : candidates)
                if (toPlain(old) == key) return;
            candidates.push_back(s);
        } catch (...) {}
    };
    // Dividing a common factor out of F=0 preserves the solution curves
    // (except on the zero set of the factor).  This is often what turns a
    // scaled exact/linear equation into its recognizable form.
    auto addDivisions = [&](const Ex& e) {
        if (!e || !e->isMul()) return;
        for (auto& factor : e->args) {
            if (factor->isNum() || (factor->isPow() && factor->args[1]->isNum() &&
                                    factor->args[1]->num.isNeg()))
                continue;
            try {
                Ex q = simplify(Mul(e, Pow(factor, Num(-1))));
                std::string key = toPlain(q);
                if (key.empty() || key == toPlain(F)) continue;
                dividedKeys.insert(key);
                add(q);
            } catch (...) {}
        }
    };
    try {
        Ex s0 = simplify(F);
        add(s0);
        addDivisions(s0);
        Ex e0 = simplify(expand(F));
        add(e0);
        addDivisions(e0);
        Ex t0 = together(s0);
        add(t0);
        addDivisions(t0);
        Ex n0 = numeratorOf(t0);
        add(n0);
        addDivisions(n0);
        add(expand(n0));
        Ex t1 = together(e0);
        add(t1);
        addDivisions(t1);
        add(numeratorOf(t1));
    } catch (...) {
        return Result{};
    }

    const std::string original = toPlain(F);
    for (auto& candidate : candidates) {
        std::string text = toPlain(candidate);
        if (text == original || text.size() > 2000) continue;
        OdeOptions o = opt;
        ++o.simplifyAttempts;
        Result rr = solveODE(text, o);
        if (rr.ok) {
            if (rr.steps.empty() || rr.steps.front().titleKey != "ode.t.simplification") {
                Step s;
                s.titleKey = "ode.t.simplification";
                s.math = candidate;
                s.noteKey = "ode.n.simplified";
                rr.steps.insert(rr.steps.begin(), s);
            }
            if (dividedKeys.count(text))
                rr.warnings.push_back("ode.w1");
            return rr;
        }
    }
    return Result{};
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

// ---------------------------------------------------------------- verification
void verifyExplicit(Result& r, const Ex& F, const Ex& yExpr, const std::string& x,
                    const std::string& y, bool en) {
    if (!r.checks.empty()) return;
    try {
        // The caller normally sets r.order, but the helper is also used
        // directly in tests; derive the required order from F when needed.
        int neededOrder = r.order;
        std::function<void(const Ex&)> scan = [&](const Ex& e) {
            if (!e) return;
            if (isDeriv(e) && e->args[1]->isSym(x)) neededOrder = std::max(neededOrder, derivOrder(e));
            for (auto& c : e->args) scan(c);
        };
        scan(F);
        std::map<std::string, Ex> sub;
        sub[y] = yExpr;
        Ex cur = yExpr;
        for (int k = 1; k <= neededOrder; ++k) {
            cur = simplify(diff(cur, x));
            sub["__d" + std::to_string(k)] = cur;
        }
        Ex Fx = F;
        // replace Deriv nodes by their explicit values
        std::function<Ex(const Ex&)> repl = [&](const Ex& e) -> Ex {
            if (!e) return e;
            if (isDeriv(e) && e->args[0]->isSym(y) && e->args[1]->isSym(x)) {
                int o = derivOrder(e);
                auto it = sub.find("__d" + std::to_string(o));
                return it != sub.end() ? it->second : e;
            }
            if (e->args.empty()) return e;
            std::vector<Ex> v;
            for (auto& a : e->args) v.push_back(repl(a));
            switch (e->kind) {
                case Kind::Add: return Add(v);
                case Kind::Mul: return Mul(v);
                case Kind::Pow: return Pow(v[0], v[1]);
                case Kind::Func: return Fn(e->name, v);
                default: return e;
            }
        };
        Ex res = simplify(repl(Fx));
        sub.erase(y);
        bool ok = res->isZero();
        if (!ok) {
            Ex chk = simplify(expand(substitute(res, y, yExpr)));
            // Sample the arbitrary constants too, not only x.  A solution such
            // as y = C2 + x - (C+x)ln(C+x) cannot be evaluated numerically
            // while C and C2 remain free symbols.
            std::vector<std::string> nsyms;
            collectSymbols(chk, nsyms);
            ok = chk->isZero() || numericallyZero(chk, nsyms, 8, 1e-6);
        }
        addCheckKey(r, "ode.c_substitution", ok,
                    ok ? "ode.c_substitution_ok" : "ode.c_substitution_fail");
    } catch (...) {
        addCheckKey(r, "ode.c_substitution", false, "ode.c_automatic_unavailable");
    }
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

void verifyImplicit(Result& r, const Ex& u, const Ex& M, const Ex& N, const std::string& x,
                           const std::string& y, bool en) {
    try {
        Ex ux = simplify(diff(u, x));
        Ex uy = simplify(diff(u, y));
        if ((!ux || ux->isZero()) && (!uy || uy->isZero())) {
            addCheckKey(r, "ode.c_exactness", false, "ode.c_exact_fail");
            return;
        }
        Ex rel = simplify(Add(Mul(ux, N), Mul(Num(-1), Mul(uy, M))));
        std::vector<std::string> nsyms;
        collectSymbols(rel, nsyms);
        bool ok = rel->isZero() || numericallyZero(rel, nsyms, 8, 1e-6);
        addCheckKey(r, "ode.c_exactness", ok,
                    ok ? "ode.c_exact_ok" : "ode.c_exact_fail");
    } catch (...) {
        addCheckKey(r, "ode.c_exactness", false, "ode.c_automatic_unavailable");
    }
}

// ---------------------------------------------------------------- differential form
bool extractMN(const Ex& F, const std::string& x, const std::string& y, Ex& M, Ex& N) {
    if (!F) return false;
    std::vector<std::string> syms;
    collectSymbols(F, syms);
    bool hasDx = false, hasDy = false;
    for (auto& s : syms) { if (s == "dx") hasDx = true; if (s == "dy") hasDy = true; }
    if (!hasDx || !hasDy) return false;
    Ex t = Sym("__q");
    Ex G = substituteSubexpr(F, Sym("dx"), t);
    std::vector<Ex> cs;
    if (!polyCoeffs(expand(G), "__q", cs) || cs.size() != 2) return false;
    M = cs[1];
    Ex rest = cs[0];
    if (dependsOn(rest, "dx")) return false;
    std::vector<Ex> cs2;
    if (!polyCoeffs(expand(rest), "dy", cs2)) return false;
    if (cs2.size() > 2) return false;
    N = cs2.size() == 2 ? cs2[1] : Num(0);
    if (cs2.size() >= 1 && !cs2[0]->isZero()) return false;
    if (!M || !N) return false;
    if (dependsOn(M, "dx") || dependsOn(M, "dy") || dependsOn(N, "dy")) return false;
    return true;
}

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode

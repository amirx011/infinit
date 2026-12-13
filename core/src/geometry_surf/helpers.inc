// Fragment of geometry_surf.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
const char* const kU = "u";
const char* const kV = "v";

Ex U() { return Sym(kU); }
Ex V() { return Sym(kV); }

// Substitute the evaluation point and simplify.  Trigonometry at the special
// angles (pi/2, pi/3, ...) collapses to an exact number.
Ex atPoint(const Ex& e, const Ex& u0, const Ex& v0) {
    return simplifyStrong(substituteMany(e, {{kU, u0}, {kV, v0}}));
}

double realAt(const Ex& e, double u, double v, bool* ok) {
    return evalReal(e, {{kU, u}, {kV, v}}, ok);
}

// A symbolic surface expression compiled once for a quadrature grid or an
// integration loop.  Only the two surface parameters may occur as free
// variables; `pi` is a built-in constant in the numeric compiler.
struct CompiledUV {
    RealProgram program;
    bool ok = false;

    bool compile(const Ex& e) {
        program = compileReal(e);
        ok = program.ok;
        for (const auto& entry : program.vars) {
            if (entry.first != kU && entry.first != kV) ok = false;
        }
        return ok;
    }

    double eval(double u, double v, bool* valid) const {
        std::vector<double> values(program.vars.size(), 0.0);
        const auto iu = program.vars.find(kU);
        if (iu != program.vars.end()) values[iu->second] = u;
        const auto iv = program.vars.find(kV);
        if (iv != program.vars.end()) values[iv->second] = v;
        const double value = program.eval(values.data());
        if (valid) *valid = std::isfinite(value);
        return value;
    }
};

// The same idea for a curve parameter t.
struct CompiledT {
    RealProgram program;
    bool ok = false;

    bool compile(const Ex& e) {
        program = compileReal(e);
        ok = program.ok;
        for (const auto& entry : program.vars) {
            if (entry.first != "t") ok = false;
        }
        return ok;
    }

    double eval(double t, bool* valid) const {
        std::vector<double> values(program.vars.size(), 0.0);
        const auto it = program.vars.find("t");
        if (it != program.vars.end()) values[it->second] = t;
        const double value = program.eval(values.data());
        if (valid) *valid = std::isfinite(value);
        return value;
    }
};

// Two-dimensional Simpson quadrature on a rectangle.  The grid is forced to
// an even number of intervals; a non-finite sample aborts the integral.
bool simpson2d(const CompiledUV& f, double u1, double u2, double v1,
               double v2, int n, double* out) {
    if (!(u2 > u1) || !(v2 > v1)) return false;
    if (n < 4) n = 4;
    if (n % 2 != 0) ++n;
    const double hu = (u2 - u1) / static_cast<double>(n);
    const double hv = (v2 - v1) / static_cast<double>(n);
    double sum = 0.0;
    for (int i = 0; i <= n; ++i) {
        const double wu = (i == 0 || i == n) ? 1.0 : (i % 2 ? 4.0 : 2.0);
        const double u = u1 + hu * i;
        for (int j = 0; j <= n; ++j) {
            const double wv = (j == 0 || j == n) ? 1.0 : (j % 2 ? 4.0 : 2.0);
            const double v = v1 + hv * j;
            bool valid = false;
            const double value = f.eval(u, v, &valid);
            if (!valid) return false;
            sum += wu * wv * value;
        }
    }
    *out = sum * hu * hv / 9.0;
    return std::isfinite(*out);
}

Ex parseSurfaceExpr(const TopicRequest& req, const char* key,
                    const char* fallback, bool* ok) {
    const std::string raw = req.text(key, fallback);
    Ex e = simplify(parseExpr(raw));
    *ok = static_cast<bool>(e);
    return e;
}

// A curve on the surface is a pair of expressions in t; any other free
// symbol would be silently pinned to zero by the numeric compiler, so it is
// refused instead.
Ex parseCurveExpr(const TopicRequest& req, const char* key,
                  const char* fallback, bool* ok, bool* foreignSymbol) {
    const std::string raw = req.text(key, fallback);
    if (foreignSymbol) *foreignSymbol = false;
    Ex e;
    try {
        e = simplify(parseExpr(raw));
    } catch (const std::exception&) {
        *ok = false;
        return nullptr;
    }
    *ok = static_cast<bool>(e);
    if (!*ok) return e;
    std::vector<std::string> symbols;
    collectSymbols(e, symbols);
    for (const auto& symbol : symbols) {
        if (symbol != "t" && symbol != "pi") {
            *ok = false;
            if (foreignSymbol) *foreignSymbol = true;
            break;
        }
    }
    return e;
}

struct Surface {
    Ex x, y, z;
    bool graph = false;
};

bool buildSurface(const TopicRequest& req, Surface* s, Result& r) {
    const std::string form = req.text("form", "parametric");
    bool ok = true;
    try {
        if (form == "graph") {
            Ex f = parseSurfaceExpr(req, "f", "x^2 + y^2", &ok);
            if (!ok) {
                geom::failCode(r, "geom_bad_expression", req.text("f"));
                return false;
            }
            s->x = U();
            s->y = V();
            s->z = simplify(substituteMany(
                f, {{"x", U()}, {"y", V()}}));
            s->graph = true;
        } else if (form == "parametric") {
            s->x = parseSurfaceExpr(req, "x", "sin(u)*cos(v)", &ok);
            if (!ok) {
                geom::failCode(r, "geom_bad_expression", req.text("x"));
                return false;
            }
            s->y = parseSurfaceExpr(req, "y", "sin(u)*sin(v)", &ok);
            if (!ok) {
                geom::failCode(r, "geom_bad_expression", req.text("y"));
                return false;
            }
            s->z = parseSurfaceExpr(req, "z", "cos(u)", &ok);
            if (!ok) {
                geom::failCode(r, "geom_bad_expression", req.text("z"));
                return false;
            }
        } else {
            geom::failCode(r, "geom_unknown_surface_form", form);
            return false;
        }
    } catch (const std::exception&) {
        const std::string detail =
            form == "graph" ? req.text("f") : req.text("x");
        geom::failCode(r, "geom_bad_expression", detail);
        return false;
    }
    return true;
}

// A metric together with its first derivatives and the six Christoffel
// symbols.  Everything is symbolic in u and v.
struct Metric {
    Ex E, F, G, W;
    Ex Eu, Ev, Fu, Fv, Gu, Gv;
    // gamma[k][i][j] = Gamma^k_ij.
    Ex gamma[2][2][2];
};

void buildMetric(const Surface& s, Metric* m) {
    const Ex xu = diff(s.x, kU), xv = diff(s.x, kV);
    const Ex yu = diff(s.y, kU), yv = diff(s.y, kV);
    const Ex zu = diff(s.z, kU), zv = diff(s.z, kV);
    m->E = simplifyStrong(Add({Mul(xu, xu), Mul(yu, yu), Mul(zu, zu)}));
    m->F = simplifyStrong(Add({Mul(xu, xv), Mul(yu, yv), Mul(zu, zv)}));
    m->G = simplifyStrong(Add({Mul(xv, xv), Mul(yv, yv), Mul(zv, zv)}));
    m->W = simplifyStrong(
        Add({Mul(m->E, m->G), Mul(Num(-1), Mul(m->F, m->F))}));
    m->Eu = simplifyStrong(diff(m->E, kU));
    m->Ev = simplifyStrong(diff(m->E, kV));
    m->Fu = simplifyStrong(diff(m->F, kU));
    m->Fv = simplifyStrong(diff(m->F, kV));
    m->Gu = simplifyStrong(diff(m->G, kU));
    m->Gv = simplifyStrong(diff(m->G, kV));

    const Ex W2 = Mul(Num(2), m->W);
    const Ex inv = Pow(W2, Num(-1));
    auto gamma = [&](const Ex& numerator) {
        return simplifyStrong(Mul(numerator, inv));
    };
    m->gamma[0][0][0] = gamma(Add(
        {Mul(m->G, m->Eu), Mul(Num(-2), Mul(m->F, m->Fu)),
         Mul(m->F, m->Ev)}));
    m->gamma[0][0][1] =
        gamma(Add({Mul(m->G, m->Ev), Mul(Num(-1), Mul(m->F, m->Gu))}));
    m->gamma[0][1][1] = gamma(Add(
        {Mul(Num(2), Mul(m->G, m->Fv)), Mul(Num(-1), Mul(m->G, m->Gu)),
         Mul(Num(-1), Mul(m->F, m->Gv))}));
    m->gamma[1][0][0] = gamma(Add(
        {Mul(Num(2), Mul(m->E, m->Fu)), Mul(Num(-1), Mul(m->E, m->Ev)),
         Mul(Num(-1), Mul(m->F, m->Eu))}));
    m->gamma[1][0][1] =
        gamma(Add({Mul(m->E, m->Gu), Mul(Num(-1), Mul(m->F, m->Ev))}));
    m->gamma[1][1][1] = gamma(Add(
        {Mul(m->E, m->Gv), Mul(Num(-2), Mul(m->F, m->Fv)),
         Mul(m->F, m->Gu)}));
    // The lower index pair is symmetric; mirror it for the checks.
    m->gamma[0][1][0] = m->gamma[0][0][1];
    m->gamma[1][1][0] = m->gamma[1][0][1];
}

struct Local {
    Ex r[3];
    Ex ru[3], rv[3];
    Ex ruu[3], ruv[3], rvv[3];
    Ex E, F, G, W;
    Ex N[3], n[3];
    Ex e, f, g;
    // A = N . r_uu, B = N . r_uv, C = N . r_vv: the second fundamental form
    // scaled by |N|, so the curvature formulas stay free of square roots.
    Ex A, B, C;
};

bool buildLocalAt(const Surface& s, const Ex& u0, const Ex& v0, bool substitute,
                  Local* L, Result& r) {
    auto P = [&](const Ex& e) {
        return substitute ? atPoint(e, u0, v0) : simplifyStrong(e);
    };
    L->r[0] = P(s.x);
    L->r[1] = P(s.y);
    L->r[2] = P(s.z);
    L->ru[0] = P(diff(s.x, kU));
    L->ru[1] = P(diff(s.y, kU));
    L->ru[2] = P(diff(s.z, kU));
    L->rv[0] = P(diff(s.x, kV));
    L->rv[1] = P(diff(s.y, kV));
    L->rv[2] = P(diff(s.z, kV));
    L->ruu[0] = P(diff(diff(s.x, kU), kU));
    L->ruu[1] = P(diff(diff(s.y, kU), kU));
    L->ruu[2] = P(diff(diff(s.z, kU), kU));
    L->ruv[0] = P(diff(diff(s.x, kU), kV));
    L->ruv[1] = P(diff(diff(s.y, kU), kV));
    L->ruv[2] = P(diff(diff(s.z, kU), kV));
    L->rvv[0] = P(diff(diff(s.x, kV), kV));
    L->rvv[1] = P(diff(diff(s.y, kV), kV));
    L->rvv[2] = P(diff(diff(s.z, kV), kV));

    L->E = simplifyStrong(Add({Mul(L->ru[0], L->ru[0]),
                               Mul(L->ru[1], L->ru[1]),
                               Mul(L->ru[2], L->ru[2])}));
    L->F = simplifyStrong(Add({Mul(L->ru[0], L->rv[0]),
                               Mul(L->ru[1], L->rv[1]),
                               Mul(L->ru[2], L->rv[2])}));
    L->G = simplifyStrong(Add({Mul(L->rv[0], L->rv[0]),
                               Mul(L->rv[1], L->rv[1]),
                               Mul(L->rv[2], L->rv[2])}));

    L->N[0] = simplify(Add({Mul(L->ru[1], L->rv[2]),
                            Mul(Num(-1), Mul(L->ru[2], L->rv[1]))}));
    L->N[1] = simplify(Add({Mul(L->ru[2], L->rv[0]),
                            Mul(Num(-1), Mul(L->ru[0], L->rv[2]))}));
    L->N[2] = simplify(Add({Mul(L->ru[0], L->rv[1]),
                            Mul(Num(-1), Mul(L->ru[1], L->rv[0]))}));
    L->W = simplifyStrong(Add({Mul(L->N[0], L->N[0]),
                               Mul(L->N[1], L->N[1]),
                               Mul(L->N[2], L->N[2])}));
    if (geom::isZeroEx(L->W)) {
        geom::failCode(r, "geom_singular_surface",
                       geom::point2Text(u0, v0));
        return false;
    }
    const Ex root = Sqrt(L->W);
    for (int i = 0; i < 3; ++i)
        L->n[i] = simplify(Mul(L->N[i], Pow(root, Num(-1))));

    L->A = simplifyStrong(Add({Mul(L->N[0], L->ruu[0]),
                               Mul(L->N[1], L->ruu[1]),
                               Mul(L->N[2], L->ruu[2])}));
    L->B = simplifyStrong(Add({Mul(L->N[0], L->ruv[0]),
                               Mul(L->N[1], L->ruv[1]),
                               Mul(L->N[2], L->ruv[2])}));
    L->C = simplifyStrong(Add({Mul(L->N[0], L->rvv[0]),
                               Mul(L->N[1], L->rvv[1]),
                               Mul(L->N[2], L->rvv[2])}));
    L->e = simplifyStrong(Mul(L->A, Pow(root, Num(-1))));
    L->f = simplifyStrong(Mul(L->B, Pow(root, Num(-1))));
    L->g = simplifyStrong(Mul(L->C, Pow(root, Num(-1))));
    return true;
}

bool buildLocal(const Surface& s, const Ex& u0, const Ex& v0, Local* L,
                Result& r) {
    return buildLocalAt(s, u0, v0, true, L, r);
}

// The same local data without substituting a point: every field stays a
// function of u and v, which is what the global identities integrate.
bool buildLocalSymbolic(const Surface& s, Local* L, Result& r) {
    return buildLocalAt(s, Num(0), Num(0), false, L, r);
}

Ex gaussianCurvature(const Local& L) {
    return simplifyStrong(Mul(
        Add({Mul(L.A, L.C), Mul(Num(-1), Mul(L.B, L.B))}),
        Pow(Mul(L.W, L.W), Num(-1))));
}

Ex meanCurvature(const Local& L) {
    return simplifyStrong(Mul(
        Add({Mul(L.A, L.G), Mul(Num(-2), Mul(L.B, L.F)), Mul(L.C, L.E)}),
        Pow(Mul(Num(2), Mul(L.W, Sqrt(L.W))), Num(-1))));
}

struct Principal {
    Ex k1, k2;
    bool exact = false;
    double n1 = 0.0, n2 = 0.0;
};

Principal principalCurvatures(const Local& L) {
    Principal p;
    const Ex K = gaussianCurvature(L);
    const Ex H = meanCurvature(L);
    const Ex disc =
        simplifyStrong(Add({Mul(H, H), Mul(Num(-1), K)}));
    bool okDisc = false;
    const double numericDisc = geom::realValue(disc, &okDisc);
    if (!okDisc || numericDisc >= -1e-9) {
        // k = H +- sqrt(H^2 - K).  The shape operator is self-adjoint, so the
        // discriminant is non-negative; it is only accepted when both
        // Vieta identities verify exactly.
        const Ex root = Sqrt(disc);
        const Ex k1 = simplifyStrong(Add({H, Mul(Num(-1), root)}));
        const Ex k2 = simplifyStrong(Add({H, root}));
        const Ex half = Num(Rational(1, 2));
        const bool verifiesK =
            geom::isZeroEx(Add({K, Mul(Num(-1), Mul(k1, k2))}));
        const bool verifiesH = geom::isZeroEx(Add(
            {H, Mul(Num(-1), Mul(half, Add({k1, k2})))}));
        if (verifiesK && verifiesH) {
            p.k1 = k1;
            p.k2 = k2;
            p.exact = true;
            return p;
        }
    }
    bool okH = false, okK = false;
    const double h = geom::realValue(H, &okH);
    const double kk = geom::realValue(K, &okK);
    if (!okH || !okK) return p;
    const double root = std::sqrt(std::max(0.0, h * h - kk));
    p.n1 = h - root;
    p.n2 = h + root;
    return p;
}

// The shape operator S = I^{-1} II in the (u, v) basis.  Its eigenvectors are
// the principal directions.
struct ShapeOperator {
    Ex s00, s01, s10, s11;
};

ShapeOperator shapeOperator(const Local& L) {
    const Ex inv = Pow(L.W, Num(-1));
    ShapeOperator s;
    s.s00 = simplifyStrong(Mul(
        Add({Mul(L.G, L.e), Mul(Num(-1), Mul(L.F, L.f))}), inv));
    s.s01 = simplifyStrong(Mul(
        Add({Mul(L.G, L.f), Mul(Num(-1), Mul(L.F, L.g))}), inv));
    s.s10 = simplifyStrong(Mul(
        Add({Mul(L.E, L.f), Mul(Num(-1), Mul(L.F, L.e))}), inv));
    s.s11 = simplifyStrong(Mul(
        Add({Mul(L.E, L.g), Mul(Num(-1), Mul(L.F, L.f))}), inv));
    return s;
}

struct PrincipalDirections {
    Ex a1, b1, a2, b2;
    bool exact = false;
    double na1 = 0.0, nb1 = 0.0, na2 = 0.0, nb2 = 0.0;
};

PrincipalDirections principalDirections(const ShapeOperator& S,
                                        const Principal& p) {
    PrincipalDirections d;
    if (p.exact) {
        auto direction = [&](const Ex& k, Ex* a, Ex* b) {
            // (S01, k - S00) is an eigenvector unless it vanishes; the second
            // row then supplies (k - S11, S10).
            const Ex c1a = S.s01;
            const Ex c1b = simplifyStrong(Add({k, Mul(Num(-1), S.s00)}));
            if (!(geom::isZeroEx(c1a) && geom::isZeroEx(c1b))) {
                *a = c1a;
                *b = c1b;
                return;
            }
            const Ex c2a = simplifyStrong(Add({k, Mul(Num(-1), S.s11)}));
            const Ex c2b = S.s10;
            if (!(geom::isZeroEx(c2a) && geom::isZeroEx(c2b))) {
                *a = c2a;
                *b = c2b;
                return;
            }
            // Umbilic point: the shape operator is a multiple of the
            // identity, so every tangent direction is principal.
            *a = Num(1);
            *b = Num(0);
        };
        direction(p.k1, &d.a1, &d.b1);
        direction(p.k2, &d.a2, &d.b2);
        d.exact = true;
        return d;
    }

    bool ok00 = false, ok01 = false, ok10 = false, ok11 = false;
    const double s00 = geom::realValue(S.s00, &ok00);
    const double s01 = geom::realValue(S.s01, &ok01);
    const double s10 = geom::realValue(S.s10, &ok10);
    const double s11 = geom::realValue(S.s11, &ok11);
    if (!ok00 || !ok01 || !ok10 || !ok11) return d;
    auto direction = [&](double k, double* a, double* b) {
        if (std::fabs(s01) > 1e-14 || std::fabs(k - s00) > 1e-14) {
            *a = s01;
            *b = k - s00;
        } else {
            *a = k - s11;
            *b = s10;
        }
        const double len = std::hypot(*a, *b);
        if (len > 1e-14) {
            *a /= len;
            *b /= len;
        } else {
            *a = 1.0;
            *b = 0.0;
        }
    };
    direction(p.n1, &d.na1, &d.nb1);
    direction(p.n2, &d.na2, &d.nb2);
    return d;
}

std::string curvatureType(const Local& L) {
    const Ex K = gaussianCurvature(L);
    if (geom::isZeroEx(L.A) && geom::isZeroEx(L.B) && geom::isZeroEx(L.C))
        return "planar";
    if (geom::positive(K)) return "elliptic";
    if (geom::nearZero(K, 1e-9)) return "parabolic";
    return "hyperbolic";
}

void addSurfaceSteps(Result& r, const Surface& s, const Ex& u0,
                     const Ex& v0) {
    geom::addStep(r, "step.title.geom_surface_parametrization",
                  Sym(s.graph ? "r(u, v) = (u, v, f(u, v))"
                              : "r(u, v) = (x(u, v), y(u, v), z(u, v))"),
                  "step.note.geom_surface_parametrization");
    geom::addStep(r, "step.title.geom_surface_derivatives",
                  Sym("r_u, r_v, r_uu, r_uv, r_vv at " +
                      geom::point2Text(u0, v0)),
                  "step.note.geom_surface_derivatives");
}

void addSurfaceBaseFunctions(Result& r, const Local& L) {
    r.functions.push_back("r = " + geom::point3Text(L.r[0], L.r[1], L.r[2]));
    r.functions.push_back(
        "r_u = " + geom::point3Text(L.ru[0], L.ru[1], L.ru[2]));
    r.functions.push_back(
        "r_v = " + geom::point3Text(L.rv[0], L.rv[1], L.rv[2]));
}

bool addRegularityChecks(Result& r, const Local& L) {
    const Ex gram = Add({Mul(L.E, L.G), Mul(Num(-1), Mul(L.F, L.F))});
    const bool regular = !geom::isZeroEx(L.W);
    addCheck(r, "check.geom_surface_regular", regular, "", "",
             "r_u = " + geom::point3Text(L.ru[0], L.ru[1], L.ru[2]));
    addCheck(r, "check.geom_surface_gram",
             geom::isZeroEx(Add({L.W, Mul(Num(-1), gram)})), "", "",
             "N = " + geom::point3Text(L.N[0], L.N[1], L.N[2]));
    addCheck(r, "check.geom_surface_unit_normal",
             geom::nearEqual(
                 Add({Mul(L.n[0], L.n[0]), Mul(L.n[1], L.n[1]),
                      Mul(L.n[2], L.n[2])}),
                 Num(1), 1e-9),
             "", "", "|n| = 1");
    return regular;
}


// Infinit Lab — differential geometry of surfaces and geodesics.
// SPDX-License-Identifier: Apache-2.0
//
// Phase 4 workbenches: the tangent plane, the first and second fundamental
// forms, Gaussian and mean curvature, normal sections, the Christoffel
// symbols and the geodesic equations.  A surface is either parametric
// (x, y, z as functions of u and v) or a graph z = f(x, y); both reduce to
// the same parametric map before any derivative is taken.
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"
#include "solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace ode {
namespace {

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

Ex parseSurfaceExpr(const TopicRequest& req, const char* key,
                    const char* fallback, bool* ok) {
    const std::string raw = req.text(key, fallback);
    Ex e = simplify(parseExpr(raw));
    *ok = static_cast<bool>(e);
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

bool buildLocal(const Surface& s, const Ex& u0, const Ex& v0, Local* L,
                Result& r) {
    auto P = [&](const Ex& e) { return atPoint(e, u0, v0); };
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

// ---------------------------------------------------------------- workbenches

Result geomSurfaceTangentTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    const std::string form = req.text("form", "parametric");
    if (form == "implicit") {
        // F(x, y, z) = 0: the gradient is the normal and the tangent plane is
        // grad F . (X - p) = 0.  Only the tangent workbench needs this form.
        bool ok = true;
        const Ex F = parseSurfaceExpr(req, "f", "x^2 + y^2 + z^2 - 1", &ok);
        if (!ok) {
            geom::failCode(r, "geom_bad_expression", req.text("f"));
            return r;
        }
        const Ex x0 = geom::parseCoord(req, "x0", "1");
        const Ex y0 = geom::parseCoord(req, "y0", "0");
        const Ex z0 = geom::parseCoord(req, "z0", "0");
        const std::map<std::string, Ex> at = {
            {"x", x0}, {"y", y0}, {"z", z0}};
        const Ex Fp = simplifyStrong(substituteMany(F, at));
        const Ex Fx = simplifyStrong(substituteMany(diff(F, "x"), at));
        const Ex Fy = simplifyStrong(substituteMany(diff(F, "y"), at));
        const Ex Fz = simplifyStrong(substituteMany(diff(F, "z"), at));
        if (!geom::nearEqual(Fp, Num(0), 1e-9)) {
            geom::failCode(r, "geom_point_not_on_surface",
                           geom::point3Text(x0, y0, z0));
            return r;
        }
        if (geom::isZeroEx(Fx) && geom::isZeroEx(Fy) && geom::isZeroEx(Fz)) {
            geom::failCode(r, "geom_singular_surface",
                           geom::point3Text(x0, y0, z0));
            return r;
        }
        const Ex norm = simplifyStrong(
            Sqrt(Add({geom::sq(Fx), geom::sq(Fy), geom::sq(Fz)})));
        const Ex nx = simplifyStrong(Mul(Fx, Pow(norm, Num(-1))));
        const Ex ny = simplifyStrong(Mul(Fy, Pow(norm, Num(-1))));
        const Ex nz = simplifyStrong(Mul(Fz, Pow(norm, Num(-1))));
        Ex t1[3], t2[3];
        if (!(geom::isZeroEx(Fx) && geom::isZeroEx(Fy))) {
            t1[0] = Mul(Num(-1), Fy);
            t1[1] = Fx;
            t1[2] = Num(0);
        } else {
            t1[0] = Num(0);
            t1[1] = Mul(Num(-1), Fz);
            t1[2] = Fy;
        }
        t2[0] = simplifyStrong(Add(
            {Mul(Fy, t1[2]), Mul(Num(-1), Mul(Fz, t1[1]))}));
        t2[1] = simplifyStrong(Add(
            {Mul(Fz, t1[0]), Mul(Num(-1), Mul(Fx, t1[2]))}));
        t2[2] = simplifyStrong(Add(
            {Mul(Fx, t1[1]), Mul(Num(-1), Mul(Fy, t1[0]))}));
        const Ex d = simplifyStrong(Add(
            {Mul(Fx, x0), Mul(Fy, y0), Mul(Fz, z0)}));
        const std::string plane =
            geom::sumTerms({{Fx, "x"}, {Fy, "y"}, {Fz, "z"}}) + " = " +
            toPlain(d);

        geom::addStep(r, "step.title.geom_implicit_surface",
                      Sym("F(x, y, z) = " + toPlain(F)),
                      "step.note.geom_implicit_surface");
        r.solution = Sym("normal = " + geom::point3Text(Fx, Fy, Fz));
        r.functions.push_back("f = " + toPlain(F));
        r.functions.push_back("point = " + geom::point3Text(x0, y0, z0));
        r.functions.push_back("gradient = " + geom::point3Text(Fx, Fy, Fz));
        r.functions.push_back("normal = " + geom::point3Text(Fx, Fy, Fz));
        r.functions.push_back("unit_normal = " +
                              geom::point3Text(nx, ny, nz));
        r.functions.push_back(
            "tangent_1 = " + geom::point3Text(t1[0], t1[1], t1[2]));
        r.functions.push_back(
            "tangent_2 = " + geom::point3Text(t2[0], t2[1], t2[2]));
        r.functions.push_back("plane = " + plane);

        auto dot = [](const Ex a[3], const Ex b[3]) {
            return simplifyStrong(Add(
                {Mul(a[0], b[0]), Mul(a[1], b[1]), Mul(a[2], b[2])}));
        };
        const Ex g[3] = {Fx, Fy, Fz};
        const Ex cross = simplifyStrong(Add(
            {Mul(t1[1], t2[2]), Mul(Num(-1), Mul(t1[2], t2[1]))}));
        addCheck(r, "check.geom_surface_on_level",
                 geom::nearEqual(Fp, Num(0), 1e-9), "", "",
                 "F(p) = 0");
        addCheck(r, "check.geom_surface_tangent_normal",
                 geom::isZeroEx(dot(g, t1)) && geom::isZeroEx(dot(g, t2)) &&
                     !geom::isZeroEx(cross),
                 "", "", "grad F . t_1 = grad F . t_2 = 0");
        addCheck(r, "check.geom_surface_plane",
                 geom::isZeroEx(Add({Mul(Fx, x0), Mul(Fy, y0), Mul(Fz, z0),
                                     Mul(Num(-1), d)})),
                 "", "", plane);
        addCheck(r, "check.geom_surface_unit_normal",
                 geom::nearEqual(
                     Add({geom::sq(nx), geom::sq(ny), geom::sq(nz)}), Num(1),
                     1e-9),
                 "", "", "|n| = 1");
        return r;
    }

    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    Local L;
    if (!buildLocal(s, u0, v0, &L, r)) return r;

    addSurfaceSteps(r, s, u0, v0);
    addSurfaceBaseFunctions(r, L);
    const Ex d = simplifyStrong(Add({Mul(L.N[0], L.r[0]),
                                     Mul(L.N[1], L.r[1]),
                                     Mul(L.N[2], L.r[2])}));
    const std::string plane =
        geom::sumTerms({{L.N[0], "x"}, {L.N[1], "y"}, {L.N[2], "z"}}) +
        " = " + toPlain(d);
    r.solution = Sym("normal = " + geom::point3Text(L.N[0], L.N[1], L.N[2]));
    r.functions.push_back(
        "normal = " + geom::point3Text(L.N[0], L.N[1], L.N[2]));
    r.functions.push_back(
        "unit_normal = " + geom::point3Text(L.n[0], L.n[1], L.n[2]));
    r.functions.push_back("plane = " + plane);
    r.functions.push_back(
        "point = " + geom::point3Text(L.r[0], L.r[1], L.r[2]));

    addCheck(r, "check.geom_surface_tangent_normal",
             geom::isZeroEx(Add({Mul(L.N[0], L.ru[0]),
                                 Mul(L.N[1], L.ru[1]),
                                 Mul(L.N[2], L.ru[2])})) &&
                 geom::isZeroEx(Add({Mul(L.N[0], L.rv[0]),
                                     Mul(L.N[1], L.rv[1]),
                                     Mul(L.N[2], L.rv[2])})),
             "", "", "N . r_u = N . r_v = 0");
    addCheck(r, "check.geom_surface_plane",
             geom::isZeroEx(Add({Mul(L.N[0], L.r[0]),
                                 Mul(L.N[1], L.r[1]),
                                 Mul(L.N[2], L.r[2]),
                                 Mul(Num(-1), d)})),
             "", "", plane);
    addRegularityChecks(r, L);
    return r;
}

Result geomFirstFundamentalTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    Local L;
    if (!buildLocal(s, u0, v0, &L, r)) return r;

    addSurfaceSteps(r, s, u0, v0);
    addSurfaceBaseFunctions(r, L);
    const Ex rootW = Sqrt(L.W);
    Ex cosAngle = Mul(L.F, Pow(Sqrt(Mul(L.E, L.G)), Num(-1)));
    cosAngle = simplifyStrong(cosAngle);
    const double angle = geom::acosDegrees(cosAngle);

    r.solution = Sym("E = " + toPlain(L.E) + ", F = " + toPlain(L.F) +
                     ", G = " + toPlain(L.G));
    r.functions.push_back("E = " + toPlain(L.E));
    r.functions.push_back("F = " + toPlain(L.F));
    r.functions.push_back("G = " + toPlain(L.G));
    r.functions.push_back("W = " + toPlain(L.W));
    r.functions.push_back(
        "gram = [[" + toPlain(L.E) + ", " + toPlain(L.F) + "], [" +
        toPlain(L.F) + ", " + toPlain(L.G) + "]]");
    r.functions.push_back(
        "line_element = " +
        geom::sumTerms({{L.E, "du^2"}, {Mul(Num(2), L.F), "du dv"},
                        {L.G, "dv^2"}}));
    r.functions.push_back("area_element = " + toPlain(rootW) + " du dv");
    r.functions.push_back("angle_uv = " + geom::decimalText(angle, 4) +
                          " deg");

    addCheck(r, "check.geom_surface_first_positive",
             geom::positive(L.E) && geom::positive(L.G), "", "",
             "E = " + toPlain(L.E) + ", G = " + toPlain(L.G));
    addCheck(r, "check.geom_surface_first_determinant",
             geom::isZeroEx(Add({L.W,
                                 Mul(Num(-1), Mul(L.E, L.G)),
                                 Mul(L.F, L.F)})),
             "", "", "EG - F^2 = W");
    // The Phase 4 contract names this check explicitly; keep it as an alias
    // of the two exact checks above.
    addCheck(r, "check.geom_metric_positive_definite",
             geom::positive(L.E) && geom::positive(L.G) &&
                 geom::positive(L.W),
             "", "", "E > 0, G > 0, EG - F^2 > 0");
    addRegularityChecks(r, L);
    return r;
}

Result geomSecondFundamentalTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    Local L;
    if (!buildLocal(s, u0, v0, &L, r)) return r;

    addSurfaceSteps(r, s, u0, v0);
    addSurfaceBaseFunctions(r, L);
    const Ex S00 = simplifyStrong(Mul(
        Add({Mul(L.G, L.e), Mul(Num(-1), Mul(L.F, L.f))}),
        Pow(L.W, Num(-1))));
    const Ex S01 = simplifyStrong(Mul(
        Add({Mul(L.G, L.f), Mul(Num(-1), Mul(L.F, L.g))}),
        Pow(L.W, Num(-1))));
    const Ex S10 = simplifyStrong(Mul(
        Add({Mul(L.E, L.f), Mul(Num(-1), Mul(L.F, L.e))}),
        Pow(L.W, Num(-1))));
    const Ex S11 = simplifyStrong(Mul(
        Add({Mul(L.E, L.g), Mul(Num(-1), Mul(L.F, L.f))}),
        Pow(L.W, Num(-1))));

    r.solution = Sym("e = " + toPlain(L.e) + ", f = " + toPlain(L.f) +
                     ", g = " + toPlain(L.g));
    r.functions.push_back("e = " + toPlain(L.e));
    r.functions.push_back("f = " + toPlain(L.f));
    r.functions.push_back("g = " + toPlain(L.g));
    r.functions.push_back(
        "second_form = " +
        geom::sumTerms({{L.e, "du^2"}, {Mul(Num(2), L.f), "du dv"},
                        {L.g, "dv^2"}}));
    r.functions.push_back(
        "weingarten = [[" + toPlain(S00) + ", " + toPlain(S01) + "], [" +
        toPlain(S10) + ", " + toPlain(S11) + "]]");

    const Ex uvx = atPoint(diff(diff(s.x, kU), kV), u0, v0);
    const Ex vux = atPoint(diff(diff(s.x, kV), kU), u0, v0);
    const Ex uvy = atPoint(diff(diff(s.y, kU), kV), u0, v0);
    const Ex vuy = atPoint(diff(diff(s.y, kV), kU), u0, v0);
    const Ex uvz = atPoint(diff(diff(s.z, kU), kV), u0, v0);
    const Ex vuz = atPoint(diff(diff(s.z, kV), kU), u0, v0);
    addCheck(r, "check.geom_surface_mixed_partial",
             geom::isZeroEx(Add({uvx, Mul(Num(-1), vux), uvy,
                                 Mul(Num(-1), vuy), uvz,
                                 Mul(Num(-1), vuz)})),
             "", "", "r_uv = r_vu");
    addCheck(r, "check.geom_surface_second_normal",
             geom::isZeroEx(Add({Mul(L.N[0], L.ru[0]),
                                 Mul(L.N[1], L.ru[1]),
                                 Mul(L.N[2], L.ru[2])})) &&
                 geom::isZeroEx(Add({Mul(L.N[0], L.rv[0]),
                                     Mul(L.N[1], L.rv[1]),
                                     Mul(L.N[2], L.rv[2])})),
             "", "", "N . r_u = N . r_v = 0");
    addRegularityChecks(r, L);
    return r;
}

Result geomSurfaceCurvatureTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    Local L;
    if (!buildLocal(s, u0, v0, &L, r)) return r;

    addSurfaceSteps(r, s, u0, v0);
    const Ex K = gaussianCurvature(L);
    const Ex H = meanCurvature(L);
    const Principal p = principalCurvatures(L);
    const std::string type = curvatureType(L);
    r.solution = Sym("type = " + type);

    r.functions.push_back("type = " + type);
    r.functions.push_back("K = " + toPlain(K));
    r.functions.push_back("H = " + toPlain(H));
    if (p.exact) {
        r.functions.push_back("principal_1 = " + toPlain(p.k1));
        r.functions.push_back("principal_2 = " + toPlain(p.k2));
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_surface_numeric_curvature");
        r.functions.push_back("principal_1 ~ " +
                              geom::decimalText(p.n1, 6));
        r.functions.push_back("principal_2 ~ " +
                              geom::decimalText(p.n2, 6));
    }
    const bool umbilic =
        p.exact && geom::isZeroEx(Add({p.k1, Mul(Num(-1), p.k2)}));
    r.functions.push_back("umbilic = " +
                          std::string(umbilic ? "yes" : "no"));

    // Principal directions are the eigenvectors of the shape operator.
    const ShapeOperator S = shapeOperator(L);
    const PrincipalDirections dirs = principalDirections(S, p);
    if (p.exact && dirs.exact) {
        auto dirText = [](const Ex& a, const Ex& b) {
            return "(" + toPlain(a) + ", " + toPlain(b) + ")";
        };
        r.functions.push_back("principal_direction_1 = " +
                              dirText(dirs.a1, dirs.b1));
        r.functions.push_back("principal_direction_2 = " +
                              dirText(dirs.a2, dirs.b2));
        auto vectorText = [&](const Ex& a, const Ex& b) {
            const Ex vx = simplifyStrong(
                Add({Mul(a, L.ru[0]), Mul(b, L.rv[0])}));
            const Ex vy = simplifyStrong(
                Add({Mul(a, L.ru[1]), Mul(b, L.rv[1])}));
            const Ex vz = simplifyStrong(
                Add({Mul(a, L.ru[2]), Mul(b, L.rv[2])}));
            return geom::point3Text(vx, vy, vz);
        };
        r.functions.push_back("principal_vector_1 = " +
                              vectorText(dirs.a1, dirs.b1));
        r.functions.push_back("principal_vector_2 = " +
                              vectorText(dirs.a2, dirs.b2));
        auto verifies = [&](const Ex& a, const Ex& b, const Ex& k) {
            const Ex r0 = simplifyStrong(Add(
                {Mul(S.s00, a), Mul(S.s01, b),
                 Mul(Num(-1), Mul(k, a))}));
            const Ex r1 = simplifyStrong(Add(
                {Mul(S.s10, a), Mul(S.s11, b),
                 Mul(Num(-1), Mul(k, b))}));
            return geom::isZeroEx(r0) && geom::isZeroEx(r1);
        };
        addCheck(r, "check.geom_surface_principal_direction",
                 verifies(dirs.a1, dirs.b1, p.k1) &&
                     verifies(dirs.a2, dirs.b2, p.k2),
                 "", "", "S v_i = k_i v_i");
    } else if (!p.exact) {
        auto dirText = [](double a, double b) {
            return "(" + geom::decimalText(a, 6) + ", " +
                   geom::decimalText(b, 6) + ")";
        };
        r.functions.push_back("principal_direction_1 ~ " +
                              dirText(dirs.na1, dirs.nb1));
        r.functions.push_back("principal_direction_2 ~ " +
                              dirText(dirs.na2, dirs.nb2));
        bool ok00 = false, ok01 = false, ok10 = false, ok11 = false;
        const double s00 = geom::realValue(S.s00, &ok00);
        const double s01 = geom::realValue(S.s01, &ok01);
        const double s10 = geom::realValue(S.s10, &ok10);
        const double s11 = geom::realValue(S.s11, &ok11);
        bool directionOk = ok00 && ok01 && ok10 && ok11;
        if (directionOk) {
            auto verifies = [&](double a, double b, double k) {
                return std::fabs(s00 * a + s01 * b - k * a) <= 1e-8 &&
                       std::fabs(s10 * a + s11 * b - k * b) <= 1e-8;
            };
            directionOk = verifies(dirs.na1, dirs.nb1, p.n1) &&
                          verifies(dirs.na2, dirs.nb2, p.n2);
        }
        addCheck(r, "check.geom_surface_principal_direction",
                 directionOk, "", "", "S v_i ~ k_i v_i");
    }

    if (p.exact) {
        addCheck(r, "check.geom_surface_gauss",
                 geom::isZeroEx(Add({K, Mul(Num(-1), Mul(p.k1, p.k2))})),
                 "", "", "K = k_1 k_2");
        addCheck(r, "check.geom_surface_mean",
                 geom::isZeroEx(Add(
                     {H, Mul(Num(-1), Mul(Num(Rational(1, 2)),
                                          Add({p.k1, p.k2})))} )),
                 "", "", "H = (k_1 + k_2)/2");
    } else {
        const double k = geom::realValue(K);
        const double h = geom::realValue(H);
        addCheck(r, "check.geom_surface_gauss",
                 std::fabs(k - p.n1 * p.n2) <=
                     1e-8 * std::max(1.0, std::fabs(k)),
                 "", "", "K ~ k_1 k_2");
        addCheck(r, "check.geom_surface_mean",
                 std::fabs(h - (p.n1 + p.n2) / 2.0) <=
                     1e-8 * std::max(1.0, std::fabs(h)),
                 "", "", "H ~ (k_1 + k_2)/2");
    }
    addRegularityChecks(r, L);
    return r;
}

Result geomSurfaceCurvesTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    const Ex theta = geom::parseCoord(req, "theta", "0");
    Local L;
    if (!buildLocal(s, u0, v0, &L, r)) return r;

    const Ex c = geom::cosDeg(theta);
    const Ex sn = geom::sinDeg(theta);
    const Ex c2 = Mul(c, c);
    const Ex s2 = Mul(sn, sn);
    const Ex cs = Mul(c, sn);
    const Ex numerator = simplifyStrong(Add(
        {Mul(L.e, c2), Mul(Num(2), Mul(L.f, cs)), Mul(L.g, s2)}));
    const Ex denominator = simplifyStrong(Add(
        {Mul(L.E, c2), Mul(Num(2), Mul(L.F, cs)), Mul(L.G, s2)}));
    if (geom::isZeroEx(denominator)) {
        geom::failCode(r, "geom_degenerate_direction", toPlain(theta));
        return r;
    }
    const Ex kn = simplifyStrong(Mul(numerator, Pow(denominator, Num(-1))));
    const Principal p = principalCurvatures(L);

    // Asymptotic directions: e + 2 f t + g t^2 = 0 with t = tan(theta).
    bool asymAll = false;
    std::vector<double> asym;
    {
        bool ok = false;
        const double e = geom::realValue(L.e, &ok);
        const double f = geom::realValue(L.f, &ok);
        const double g = geom::realValue(L.g, &ok);
        if (ok) {
            const double D = f * f - e * g;
            if (std::fabs(g) > 1e-12) {
                if (D > 1e-12) {
                    asym.push_back(std::atan2(-f + std::sqrt(D), g));
                    asym.push_back(std::atan2(-f - std::sqrt(D), g));
                } else if (std::fabs(D) <= 1e-12) {
                    asym.push_back(std::atan2(-f, g));
                }
            } else if (std::fabs(f) > 1e-12) {
                asym.push_back(std::atan2(-e, 2.0 * f));
            } else if (std::fabs(e) <= 1e-12) {
                asymAll = true;
            }
        }
    }
    auto knAtDegrees = [&](double deg) {
        bool ok = false;
        const double e = geom::realValue(L.e, &ok);
        const double f = geom::realValue(L.f, &ok);
        const double g = geom::realValue(L.g, &ok);
        const double E = geom::realValue(L.E, &ok);
        const double F = geom::realValue(L.F, &ok);
        const double G = geom::realValue(L.G, &ok);
        if (!ok) return 0.0;
        const double rad = deg * geom::kPi / 180.0;
        const double cc = std::cos(rad), ss = std::sin(rad);
        const double num = e * cc * cc + 2.0 * f * cc * ss + g * ss * ss;
        const double den = E * cc * cc + 2.0 * F * cc * ss + G * ss * ss;
        return std::fabs(den) <= 1e-15 ? 0.0 : num / den;
    };

    r.solution = Sym("normal_curvature = " + toPlain(kn));
    r.functions.push_back(
        "direction = (" + toPlain(c) + ", " + toPlain(sn) + ")");
    r.functions.push_back("normal_curvature = " + toPlain(kn));
    if (p.exact) {
        r.functions.push_back("principal_1 = " + toPlain(p.k1));
        r.functions.push_back("principal_2 = " + toPlain(p.k2));
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_surface_numeric_curvature");
        r.functions.push_back("principal_1 ~ " +
                              geom::decimalText(p.n1, 6));
        r.functions.push_back("principal_2 ~ " +
                              geom::decimalText(p.n2, 6));
    }
    if (asymAll) {
        r.functions.push_back("asymptotic = all directions");
    } else if (asym.empty()) {
        r.functions.push_back("asymptotic = none");
    } else {
        for (size_t i = 0; i < asym.size(); ++i) {
            double deg = asym[i] * 180.0 / geom::kPi;
            while (deg < 0.0) deg += 180.0;
            while (deg >= 180.0) deg -= 180.0;
            r.functions.push_back("asymptotic_" + std::to_string(i + 1) +
                                  " = " + geom::decimalText(deg, 4) +
                                  " deg");
        }
    }

    addCheck(r, "check.geom_surface_direction",
             geom::isZeroEx(Add({Mul(L.n[0], Add({Mul(L.ru[0], c),
                                                  Mul(L.rv[0], sn)})),
                                 Mul(L.n[1], Add({Mul(L.ru[1], c),
                                                  Mul(L.rv[1], sn)})),
                                 Mul(L.n[2], Add({Mul(L.ru[2], c),
                                                  Mul(L.rv[2], sn)}))})),
             "", "", "n . (c r_u + s r_v) = 0");
    if (p.exact) {
        bool inRange = true;
        const double lo = std::min(geom::realValue(p.k1),
                                   geom::realValue(p.k2));
        const double hi = std::max(geom::realValue(p.k1),
                                   geom::realValue(p.k2));
        bool ok = false;
        const double value = geom::realValue(kn, &ok);
        if (ok) inRange = value >= lo - 1e-7 && value <= hi + 1e-7;
        addCheck(r, "check.geom_surface_normal_curvature", inRange, "",
                 "", "k_1 <= k_n <= k_2");
    }
    bool asymptoticOk = true;
    if (!asymAll) {
        for (double angle : asym) {
            double deg = angle * 180.0 / geom::kPi;
            if (std::fabs(knAtDegrees(deg)) > 1e-6) asymptoticOk = false;
        }
    }
    addCheck(r, "check.geom_surface_asymptotic", asymptoticOk, "", "",
             "k_n = 0 on an asymptotic direction");
    addRegularityChecks(r, L);
    return r;
}

Result geomChristoffelTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    Metric m;
    buildMetric(s, &m);
    const Ex Wp = atPoint(m.W, u0, v0);
    if (geom::isZeroEx(Wp)) {
        geom::failCode(r, "geom_singular_surface",
                       geom::point2Text(u0, v0));
        return r;
    }

    geom::addStep(r, "step.title.geom_christoffel_metric",
                  Sym("E = " + toPlain(m.E) + ", F = " + toPlain(m.F) +
                      ", G = " + toPlain(m.G)),
                  "step.note.geom_christoffel_metric");
    geom::addStep(r, "step.title.geom_christoffel_symbols",
                  Sym("Gamma^k_ij = 1/2 g^kl (d_i g_jl + d_j g_il - d_l g_ij)"),
                  "step.note.geom_christoffel_symbols");

    const char* names[2][2][2] = {
        {{"Gamma^u_uu", "Gamma^u_uv"}, {"Gamma^u_uv", "Gamma^u_vv"}},
        {{"Gamma^v_uu", "Gamma^v_uv"}, {"Gamma^v_uv", "Gamma^v_vv"}},
    };
    r.solution = Sym("Gamma^u_uu = " + toPlain(m.gamma[0][0][0]));
    for (int k = 0; k < 2; ++k) {
        for (int i = 0; i < 2; ++i) {
            for (int j = i; j < 2; ++j) {
                r.functions.push_back(
                    std::string(names[k][i][j]) + " = " +
                    toPlain(m.gamma[k][i][j]));
            }
        }
    }
    r.functions.push_back("at_u0 = " + toPlain(u0));
    r.functions.push_back("at_v0 = " + toPlain(v0));
    r.functions.push_back("E_at_point = " + toPlain(atPoint(m.E, u0, v0)));
    r.functions.push_back("F_at_point = " + toPlain(atPoint(m.F, u0, v0)));
    r.functions.push_back("G_at_point = " + toPlain(atPoint(m.G, u0, v0)));

    // Metric compatibility: d_k g_ij = Gamma^l_ki g_lj + Gamma^l_kj g_li.
    auto zeroAtPoint = [&](const Ex& e) {
        return geom::isZeroEx(atPoint(e, u0, v0));
    };
    const bool compatibility =
        zeroAtPoint(Add({m.Eu,
                         Mul(Num(-2), Add({Mul(m.gamma[0][0][0], m.E),
                                           Mul(m.gamma[1][0][0], m.F)}))})) &&
        zeroAtPoint(Add({m.Ev,
                         Mul(Num(-2), Add({Mul(m.gamma[0][0][1], m.E),
                                           Mul(m.gamma[1][0][1], m.F)}))})) &&
        zeroAtPoint(Add({m.Gu,
                         Mul(Num(-2), Add({Mul(m.gamma[0][0][1], m.F),
                                           Mul(m.gamma[1][0][1], m.G)}))})) &&
        zeroAtPoint(Add({m.Gv,
                         Mul(Num(-2), Add({Mul(m.gamma[0][1][1], m.F),
                                           Mul(m.gamma[1][1][1], m.G)}))})) &&
        zeroAtPoint(Add(
            {m.Fu,
             Mul(Num(-1), Add({Mul(m.gamma[0][0][0], m.F),
                               Mul(m.gamma[1][0][0], m.G),
                               Mul(m.gamma[0][0][1], m.E),
                               Mul(m.gamma[1][0][1], m.F)}))})) &&
        zeroAtPoint(Add(
            {m.Fv,
             Mul(Num(-1), Add({Mul(m.gamma[0][0][1], m.F),
                               Mul(m.gamma[1][0][1], m.G),
                               Mul(m.gamma[0][1][1], m.E),
                               Mul(m.gamma[1][1][1], m.F)}))}));

    addCheck(r, "check.geom_christoffel_symmetry",
             geom::isZeroEx(Add({m.gamma[0][0][1],
                                 Mul(Num(-1), m.gamma[0][1][0])})) &&
                 geom::isZeroEx(Add({m.gamma[1][0][1],
                                     Mul(Num(-1), m.gamma[1][1][0])})),
             "", "", "Gamma^k_ij = Gamma^k_ji");
    addCheck(r, "check.geom_christoffel_metric", compatibility, "", "",
             "d_k g_ij = Gamma^l_ki g_lj + Gamma^l_kj g_li");

    // Theorema Egregium: the curvature built from the Christoffel symbols and
    // the metric alone must equal the extrinsic K = (LN - M^2)/(EG - F^2).
    Local L;
    if (buildLocal(s, u0, v0, &L, r)) {
        const Ex invW = Pow(m.W, Num(-1));
        const Ex gInv[2][2] = {
            {simplifyStrong(Mul(m.G, invW)),
             simplifyStrong(Mul(Num(-1), Mul(m.F, invW)))},
            {simplifyStrong(Mul(Num(-1), Mul(m.F, invW))),
             simplifyStrong(Mul(m.E, invW))}};
        const char* vars[2] = {kU, kV};
        Ex Kint = Num(0);
        for (int i = 0; i < 2; ++i) {
            for (int l = 0; l < 2; ++l) {
                Ex sum = Num(0);
                for (int k = 0; k < 2; ++k) {
                    sum = Add({sum, diff(m.gamma[k][i][l], vars[k]),
                               Mul(Num(-1),
                                   diff(m.gamma[k][i][k], vars[l]))});
                }
                for (int k = 0; k < 2; ++k) {
                    for (int mm = 0; mm < 2; ++mm) {
                        sum = Add(
                            {sum,
                             Mul(m.gamma[k][k][mm], m.gamma[mm][i][l]),
                             Mul(Num(-1),
                                 Mul(m.gamma[k][l][mm],
                                     m.gamma[mm][i][k]))});
                    }
                }
                Kint = Add({Kint, Mul(gInv[i][l], sum)});
            }
        }
        Kint = simplifyStrong(Mul(Num(Rational(1, 2)), Kint));
        const Ex Kext = gaussianCurvature(L);
        const Ex KintAt = atPoint(Kint, u0, v0);
        const Ex KextAt = atPoint(Kext, u0, v0);
        r.functions.push_back("K_intrinsic = " + toPlain(KintAt));
        r.functions.push_back("K_extrinsic = " + toPlain(KextAt));
        addCheck(r, "check.geom_theorema_egregium",
                 geom::nearEqual(KintAt, KextAt, 1e-9), "", "",
                 "K_intrinsic = K_extrinsic");
    }
    return r;
}

Result geomGeodesicsTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    Surface s;
    if (!buildSurface(req, &s, r)) return r;
    const Ex u0 = geom::parseCoord(req, "u0", "pi/2");
    const Ex v0 = geom::parseCoord(req, "v0", "0");
    const Ex theta = geom::parseCoord(req, "theta", "0");
    const Ex speedExpr = geom::parseCoord(req, "speed", "1");
    const Ex tmaxExpr = geom::parseCoord(req, "tmax", "3");
    bool stepsOk = false;
    const int steps = geom::integerValue(
        geom::parseCoord(req, "steps", "60"), &stepsOk);
    if (!stepsOk || steps < 4 || steps > 4000) {
        geom::failCode(r, "geom_bad_parameter", "steps");
        return r;
    }
    Metric m;
    buildMetric(s, &m);
    const Ex Wp = atPoint(m.W, u0, v0);
    if (geom::isZeroEx(Wp)) {
        geom::failCode(r, "geom_singular_surface",
                       geom::point2Text(u0, v0));
        return r;
    }

    geom::addStep(r, "step.title.geom_geodesic_equations",
                  Sym("u'' + Gamma^u_ij u'^i u'^j = 0, "
                      "v'' + Gamma^v_ij u'^i u'^j = 0"),
                  "step.note.geom_geodesic_equations");
    geom::addStep(r, "step.title.geom_geodesic_path",
                  Sym("RK4 from " + geom::point2Text(u0, v0)),
                  "step.note.geom_geodesic_path");

    const std::string gu = geom::sumTerms(
        {{Num(1), "u''"},
         {m.gamma[0][0][0], "u'^2"},
         {Mul(Num(2), m.gamma[0][0][1]), "u' v'"},
         {m.gamma[0][1][1], "v'^2"}});
    const std::string gv = geom::sumTerms(
        {{Num(1), "v''"},
         {m.gamma[1][0][0], "u'^2"},
         {Mul(Num(2), m.gamma[1][0][1]), "u' v'"},
         {m.gamma[1][1][1], "v'^2"}});
    r.solution = Sym("geodesic_u: " + gu + " = 0");
    r.functions.push_back("geodesic_u = " + gu + " = 0");
    r.functions.push_back("geodesic_v = " + gv + " = 0");

    // Independent derivation: the geodesic equations are the Euler-Lagrange
    // equations of L = E u'^2 + 2 F u' v' + G v'^2.  Doubling the left side
    // makes the ddu coefficient 2E, matching the total time derivative.
    const Ex du = Sym("du"), dv = Sym("dv");
    const Ex ddu = Sym("ddu"), ddv = Sym("ddv");
    const Ex lagrangian =
        Add({Mul(m.E, Pow(du, Num(2))),
             Mul(Num(2), Mul(m.F, Mul(du, dv))),
             Mul(m.G, Pow(dv, Num(2)))});
    auto totalTime = [&](const Ex& f) {
        return Add({Mul(diff(f, kU), du), Mul(diff(f, kV), dv),
                    Mul(diff(f, "du"), ddu), Mul(diff(f, "dv"), ddv)});
    };
    const Ex elU = Add({totalTime(diff(lagrangian, "du")),
                        Mul(Num(-1), diff(lagrangian, kU))});
    const Ex elV = Add({totalTime(diff(lagrangian, "dv")),
                        Mul(Num(-1), diff(lagrangian, kV))});
    const Ex guEx = Add({ddu,
                         Mul(m.gamma[0][0][0], Pow(du, Num(2))),
                         Mul(Num(2), Mul(m.gamma[0][0][1], Mul(du, dv))),
                         Mul(m.gamma[0][1][1], Pow(dv, Num(2)))});
    const Ex gvEx = Add({ddv,
                         Mul(m.gamma[1][0][0], Pow(du, Num(2))),
                         Mul(Num(2), Mul(m.gamma[1][0][1], Mul(du, dv))),
                         Mul(m.gamma[1][1][1], Pow(dv, Num(2)))});
    auto identityHolds = [&](const Ex& difference) {
        const Ex local = atPoint(difference, u0, v0);
        if (geom::isZeroEx(local)) return true;
        // The difference is polynomial in (du, dv, ddu, ddv); two generic
        // velocity witnesses catch a wrong coefficient even when the
        // simplifier cannot cancel the expression symbolically.
        auto witness = [&](double a, double b, double c, double d) {
            bool ok = false;
            const double value = evalReal(
                local, {{"du", a}, {"dv", b}, {"ddu", c}, {"ddv", d}},
                &ok);
            return ok && std::isfinite(value) && std::fabs(value) <= 1e-7;
        };
        return witness(1.3, -0.7, 0.4, -0.2) &&
               witness(-0.9, 1.7, 0.8, 1.1);
    };
    const bool eulerOk =
        identityHolds(Add({Mul(Num(2), guEx), Mul(Num(-1), elU)})) &&
        identityHolds(Add({Mul(Num(2), gvEx), Mul(Num(-1), elV)}));

    bool okTheta = false, okSpeed = false, okTmax = false;
    const double th = geom::realValue(theta, &okTheta);
    const double sp = geom::realValue(speedExpr, &okSpeed);
    const double tmax = geom::realValue(tmaxExpr, &okTmax);
    if (!okTheta || !okSpeed || !okTmax || !std::isfinite(th) ||
        !std::isfinite(sp) || !std::isfinite(tmax) || tmax <= 0.0) {
        geom::failCode(r, "geom_bad_parameter", "theta/speed/tmax");
        return r;
    }
    const double uu0 = geom::realValue(u0);
    const double vv0 = geom::realValue(v0);
    const double du0 = sp * std::cos(th * geom::kPi / 180.0);
    const double dv0 = sp * std::sin(th * geom::kPi / 180.0);

    auto acceleration = [&](const std::array<double, 4>& y, double* au,
                            double* av) {
        bool ok = true;
        const double g000 = realAt(m.gamma[0][0][0], y[0], y[1], &ok);
        const double g001 = realAt(m.gamma[0][0][1], y[0], y[1], &ok);
        const double g011 = realAt(m.gamma[0][1][1], y[0], y[1], &ok);
        const double g100 = realAt(m.gamma[1][0][0], y[0], y[1], &ok);
        const double g101 = realAt(m.gamma[1][0][1], y[0], y[1], &ok);
        const double g111 = realAt(m.gamma[1][1][1], y[0], y[1], &ok);
        if (!ok || !std::isfinite(g000) || !std::isfinite(g001) ||
            !std::isfinite(g011) || !std::isfinite(g100) ||
            !std::isfinite(g101) || !std::isfinite(g111))
            return false;
        *au = -(g000 * y[2] * y[2] + 2.0 * g001 * y[2] * y[3] +
                g011 * y[3] * y[3]);
        *av = -(g100 * y[2] * y[2] + 2.0 * g101 * y[2] * y[3] +
                g111 * y[3] * y[3]);
        return true;
    };

    const Ex xu = diff(s.x, kU), xv = diff(s.x, kV);
    const Ex yu = diff(s.y, kU), yv = diff(s.y, kV);
    const Ex zu = diff(s.z, kU), zv = diff(s.z, kV);
    auto surfaceSpeed = [&](double u, double v, double du, double dv) {
        bool ok = true;
        const double rux = realAt(xu, u, v, &ok);
        const double ruy = realAt(yu, u, v, &ok);
        const double ruz = realAt(zu, u, v, &ok);
        const double rvx = realAt(xv, u, v, &ok);
        const double rvy = realAt(yv, u, v, &ok);
        const double rvz = realAt(zv, u, v, &ok);
        if (!ok) return -1.0;
        const double ax = rux * du + rvx * dv;
        const double ay = ruy * du + rvy * dv;
        const double az = ruz * du + rvz * dv;
        return std::sqrt(ax * ax + ay * ay + az * az);
    };

    const double initialSpeed = surfaceSpeed(uu0, vv0, du0, dv0);
    if (!(initialSpeed > 0.0)) {
        geom::failCode(r, "geom_degenerate_direction", "theta");
        return r;
    }

    const double h = tmax / static_cast<double>(steps);
    std::array<double, 4> y{uu0, vv0, du0, dv0};
    std::vector<std::array<double, 4>> path;
    path.push_back(y);
    bool numericOk = true;
    double maxSpeedError = 0.0;
    for (int step = 0; step < steps; ++step) {
        const std::array<double, 4> y0 = y;
        std::array<double, 4> k1{}, k2{}, k3{}, k4{};
        double a = 0.0, b = 0.0;
        if (!acceleration(y0, &a, &b)) {
            numericOk = false;
            break;
        }
        k1 = {y0[2], y0[3], a, b};
        std::array<double, 4> yt{};
        for (int i = 0; i < 4; ++i) yt[i] = y0[i] + 0.5 * h * k1[i];
        if (!acceleration(yt, &a, &b)) {
            numericOk = false;
            break;
        }
        k2 = {yt[2], yt[3], a, b};
        for (int i = 0; i < 4; ++i) yt[i] = y0[i] + 0.5 * h * k2[i];
        if (!acceleration(yt, &a, &b)) {
            numericOk = false;
            break;
        }
        k3 = {yt[2], yt[3], a, b};
        for (int i = 0; i < 4; ++i) yt[i] = y0[i] + h * k3[i];
        if (!acceleration(yt, &a, &b)) {
            numericOk = false;
            break;
        }
        k4 = {yt[2], yt[3], a, b};
        for (int i = 0; i < 4; ++i)
            y[i] = y0[i] + h * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] +
                                k4[i]) / 6.0;
        if (!std::isfinite(y[0]) || !std::isfinite(y[1]) ||
            !std::isfinite(y[2]) || !std::isfinite(y[3])) {
            numericOk = false;
            break;
        }
        const double speed = surfaceSpeed(y[0], y[1], y[2], y[3]);
        if (speed < 0.0) {
            numericOk = false;
            break;
        }
        maxSpeedError = std::max(maxSpeedError,
                                 std::fabs(speed - initialSpeed) /
                                     std::max(1.0, initialSpeed));
        path.push_back(y);
    }

    if (!numericOk) {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_geodesic_numeric_failure");
        addCheck(r, "check.geom_geodesic_numeric", false, "", "",
                 "RK4 path");
        return r;
    }

    std::vector<size_t> samples;
    for (int i = 0; i <= 6; ++i) {
        size_t index = static_cast<size_t>(
            std::llround(static_cast<double>(i) *
                         static_cast<double>(path.size() - 1) / 6.0));
        if (samples.empty() || samples.back() != index)
            samples.push_back(index);
    }
    std::string pathText;
    for (size_t i = 0; i < samples.size(); ++i) {
        const auto& p = path[samples[i]];
        if (i) pathText += " -> ";
        pathText += "(" + geom::decimalText(p[0], 6) + ", " +
                    geom::decimalText(p[1], 6) + ")";
    }
    r.closedForm = false;
    r.warnings.push_back("warning.geom_geodesic_path_numeric");
    r.functions.push_back("path = " + pathText);
    r.functions.push_back("arc_length ~ " +
                          geom::decimalText(initialSpeed * tmax, 6));
    r.functions.push_back("speed ~ " +
                          geom::decimalText(initialSpeed, 6));

    addCheck(r, "check.geom_geodesic_initial",
             std::fabs(path.front()[0] - uu0) <= 1e-12 &&
                 std::fabs(path.front()[1] - vv0) <= 1e-12 &&
                 std::fabs(path.front()[2] - du0) <= 1e-12 &&
                 std::fabs(path.front()[3] - dv0) <= 1e-12,
             "", "", "initial state");
    addCheck(r, "check.geom_geodesic_speed", maxSpeedError <= 1e-4, "", "",
             "max relative speed drift = " +
                 geom::decimalText(maxSpeedError, 3));
    // Phase 4 contract name; same constant-speed invariant.
    addCheck(r, "check.geom_geodesic_constant_speed",
             maxSpeedError <= 1e-4, "", "",
             "max |v^2(t) - v^2(0)| / v^2(0) = " +
                 geom::decimalText(maxSpeedError, 3));
    addCheck(r, "check.geom_geodesic_equations", eulerOk, "",
             "", "the geodesic equations are the Euler-Lagrange equations");
    return r;
}

}  // namespace

Result geomSurfaceTangentTopic(const TopicRequest& req) {
    return geomSurfaceTangentTopicImpl(req);
}
Result geomFirstFundamentalTopic(const TopicRequest& req) {
    return geomFirstFundamentalTopicImpl(req);
}
Result geomSecondFundamentalTopic(const TopicRequest& req) {
    return geomSecondFundamentalTopicImpl(req);
}
Result geomSurfaceCurvatureTopic(const TopicRequest& req) {
    return geomSurfaceCurvatureTopicImpl(req);
}
Result geomSurfaceCurvesTopic(const TopicRequest& req) {
    return geomSurfaceCurvesTopicImpl(req);
}
Result geomChristoffelTopic(const TopicRequest& req) {
    return geomChristoffelTopicImpl(req);
}
Result geomGeodesicsTopic(const TopicRequest& req) {
    return geomGeodesicsTopicImpl(req);
}

}  // namespace ode

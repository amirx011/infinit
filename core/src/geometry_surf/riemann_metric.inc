// Fragment of geometry_surf.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ------------------------------------------------------ Riemannian metrics
//
// A metric is given directly by its three components g_uu, g_uv and g_vv as
// functions of the parameters u and v.  This is the intrinsic point of view:
// no ambient surface is assumed, so the Christoffel symbols, the Riemann
// tensor, the Ricci tensor, the scalar curvature and the geodesic equations
// are all built from g and its first and second derivatives alone.

enum class RiemannTask { All, Christoffel, Curvature, Geodesic };

bool riemannTaskOf(const std::string& text, RiemannTask* out) {
    std::string name = text;
    for (char& ch : name)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const std::size_t first = name.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        *out = RiemannTask::All;
        return true;
    }
    const std::size_t last = name.find_last_not_of(" \t\r\n");
    name = name.substr(first, last - first + 1);
    if (name == "all" || name == "full") {
        *out = RiemannTask::All;
    } else if (name == "christoffel" || name == "symbols") {
        *out = RiemannTask::Christoffel;
    } else if (name == "curvature" || name == "riemann") {
        *out = RiemannTask::Curvature;
    } else if (name == "geodesic" || name == "geodesics") {
        *out = RiemannTask::Geodesic;
    } else {
        return false;
    }
    return true;
}

struct RiemannMetric {
    Ex E, F, G, W;
    Ex Eu, Ev, Fu, Fv, Gu, Gv;
    // gamma[k][i][j] = Gamma^k_ij, symmetric in the two lower indices.
    Ex gamma[2][2][2];
};

// Parse one metric component and refuse a free symbol other than u, v, pi.
bool riemannComponent(const TopicRequest& req, const char* key,
                      const char* fallback, Ex* out, Result& r) {
    const std::string raw = req.text(key, fallback);
    bool ok = true;
    Ex e;
    try {
        e = simplify(parseExpr(raw));
    } catch (const std::exception&) {
        ok = false;
    }
    if (!ok || !e) {
        geom::failCode(r, "geom_bad_expression", raw);
        return false;
    }
    std::vector<std::string> symbols;
    collectSymbols(e, symbols);
    for (const auto& symbol : symbols) {
        if (symbol != kU && symbol != kV && symbol != "pi") {
            geom::failCode(r, "geom_bad_expression", raw);
            return false;
        }
    }
    *out = e;
    return true;
}

bool buildRiemannMetric(const TopicRequest& req, RiemannMetric* m, Result& r) {
    if (!riemannComponent(req, "guu", "1", &m->E, r)) return false;
    if (!riemannComponent(req, "guv", "0", &m->F, r)) return false;
    if (!riemannComponent(req, "gvv", "sin(u)^2", &m->G, r)) return false;
    m->W = simplifyStrong(
        Add({Mul(m->E, m->G), Mul(Num(-1), Mul(m->F, m->F))}));
    m->Eu = simplifyStrong(diff(m->E, kU));
    m->Ev = simplifyStrong(diff(m->E, kV));
    m->Fu = simplifyStrong(diff(m->F, kU));
    m->Fv = simplifyStrong(diff(m->F, kV));
    m->Gu = simplifyStrong(diff(m->G, kU));
    m->Gv = simplifyStrong(diff(m->G, kV));

    const Ex inv = Pow(Mul(Num(2), m->W), Num(-1));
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
    m->gamma[0][1][0] = m->gamma[0][0][1];
    m->gamma[1][1][0] = m->gamma[1][0][1];
    return true;
}

// Sum with zero elision is provided by simplifyStrong; this keeps the tensor
// loops readable.
Ex riemannSum(const std::vector<Ex>& terms) { return simplifyStrong(Add(terms)); }

Ex riemannDet3(const Ex m[3][3]) {
    const Ex a = m[0][0], b = m[0][1], c = m[0][2];
    const Ex d = m[1][0], e = m[1][1], f = m[1][2];
    const Ex g = m[2][0], h = m[2][1], i = m[2][2];
    return riemannSum(
        {Mul(a, Mul(e, i)), Mul(Num(-1), Mul(a, Mul(f, h))),
         Mul(Num(-1), Mul(b, Mul(d, i))), Mul(b, Mul(f, g)),
         Mul(c, Mul(d, h)), Mul(Num(-1), Mul(c, Mul(e, g)))});
}

std::string riemannPlain(const Ex& e) { return toPlain(e); }

double riemannNumber(const Ex& e, const Ex& u0, const Ex& v0, bool* ok) {
    return geom::realValue(atPoint(e, u0, v0), ok);
}

bool riemannZeroAt(const Ex& e, const Ex& u0, const Ex& v0) {
    const Ex local = atPoint(e, u0, v0);
    if (geom::isZeroEx(local)) return true;
    return geom::nearEqual(local, Num(0), 1e-9);
}

Result geomRiemannMetricTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, kU);
    RiemannMetric m;
    if (!buildRiemannMetric(req, &m, r)) return r;

    const Ex u0 = geom::parseCoord(req, "u0", "1");
    const Ex v0 = geom::parseCoord(req, "v0", "0.5");
    if (riemannZeroAt(m.W, u0, v0)) {
        geom::failCode(r, "geom_singular_metric",
                       geom::point2Text(u0, v0));
        return r;
    }

    RiemannTask task;
    if (!riemannTaskOf(req.text("task", "all"), &task)) {
        geom::failCode(r, "geom_bad_data", req.text("task", "all"));
        return r;
    }

    geom::addStep(
        r, "step.title.geom_riemann_metric",
        Sym("g_uu = " + riemannPlain(m.E) + ", g_uv = " + riemannPlain(m.F) +
            ", g_vv = " + riemannPlain(m.G) + ", det g = " +
            riemannPlain(m.W)),
        "step.note.geom_riemann_metric");
    geom::addStep(
        r, "step.title.geom_riemann_inverse",
        Sym("g^uu = " + riemannPlain(simplifyStrong(Mul(m.G, Pow(m.W, Num(-1))))) +
            ", g^uv = " +
            riemannPlain(simplifyStrong(
                Mul(Num(-1), Mul(m.F, Pow(m.W, Num(-1)))))) +
            ", g^vv = " +
            riemannPlain(simplifyStrong(Mul(m.E, Pow(m.W, Num(-1)))))),
        "step.note.geom_riemann_inverse");

    // First derivatives of the Christoffel symbols, indexed by the derivative
    // direction last: dgamma[k][i][j][l] = d_l Gamma^k_ij.
    Ex dgamma[2][2][2][2];
    for (int k = 0; k < 2; ++k) {
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                dgamma[k][i][j][0] =
                    simplifyStrong(diff(m.gamma[k][i][j], kU));
                dgamma[k][i][j][1] =
                    simplifyStrong(diff(m.gamma[k][i][j], kV));
            }
        }
    }

    if (task != RiemannTask::Geodesic) {
        std::ostringstream symbols;
        const char* names[2][2][2] = {
            {{"Gamma^u_uu", "Gamma^u_uv"}, {"Gamma^u_uv", "Gamma^u_vv"}},
            {{"Gamma^v_uu", "Gamma^v_uv"}, {"Gamma^v_uv", "Gamma^v_vv"}},
        };
        bool first = true;
        for (int k = 0; k < 2; ++k) {
            for (int i = 0; i < 2; ++i) {
                for (int j = i; j < 2; ++j) {
                    if (!first) symbols << "; ";
                    first = false;
                    symbols << std::string(names[k][i][j]) << " = "
                            << riemannPlain(m.gamma[k][i][j]);
                }
            }
        }
        geom::addStep(r, "step.title.geom_riemann_symbols", Sym(symbols.str()),
                      "step.note.geom_riemann_symbols");
    }

    // Symmetry of the lower pair and metric compatibility: both are stated
    // with the symbols that were printed, not with the metric again.
    bool symmetry = true;
    if (task != RiemannTask::Geodesic)
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                if (!riemannZeroAt(Add({m.gamma[k][i][j],
                                        Mul(Num(-1), m.gamma[k][j][i])}),
                                   u0, v0))
                    symmetry = false;
    if (task != RiemannTask::Geodesic)
        addCheck(r, "check.geom_riemann_symmetry", symmetry, "", "",
                 "Gamma^k_ij = Gamma^k_ji");

    const Ex gComp[2][2] = {{m.E, m.F}, {m.F, m.G}};
    const Ex dgComp[2][2][2] = {
        {{m.Eu, m.Ev}, {m.Fu, m.Fv}}, {{m.Fu, m.Fv}, {m.Gu, m.Gv}}};
    bool compatibility = true;
    if (task != RiemannTask::Geodesic)
    for (int k = 0; k < 2; ++k) {
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                Ex sum = dgComp[i][j][k];
                for (int l = 0; l < 2; ++l) {
                    sum = Add({sum,
                               Mul(Num(-1), Mul(m.gamma[l][k][i], gComp[l][j])),
                               Mul(Num(-1), Mul(m.gamma[l][k][j], gComp[l][i]))});
                }
                if (!riemannZeroAt(sum, u0, v0)) compatibility = false;
            }
        }
    }
    if (task != RiemannTask::Geodesic)
        addCheck(r, "check.geom_riemann_compatibility", compatibility, "", "",
                 "nabla_k g_ij = 0");

    // R^k_{i j l} = d_j Gamma^k_il - d_l Gamma^k_ij
    //             + Gamma^k_jm Gamma^m_il - Gamma^k_lm Gamma^m_ij.
    Ex riemannUp[2][2][2][2];
    for (int k = 0; k < 2; ++k) {
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                for (int l = 0; l < 2; ++l) {
                    Ex sum = Add({dgamma[k][i][l][j],
                                  Mul(Num(-1), dgamma[k][i][j][l])});
                    for (int mm = 0; mm < 2; ++mm) {
                        sum = Add({sum,
                                   Mul(m.gamma[k][j][mm], m.gamma[mm][i][l]),
                                   Mul(Num(-1),
                                       Mul(m.gamma[k][l][mm],
                                           m.gamma[mm][i][j]))});
                    }
                    riemannUp[k][i][j][l] = riemannSum({sum});
                }
            }
        }
    }
    const Ex riemannUVUV = riemannSum(
        {Mul(m.E, riemannUp[0][1][0][1]),
         Mul(m.F, riemannUp[1][1][0][1])});
    const Ex gaussK = simplifyStrong(Mul(riemannUVUV, Pow(m.W, Num(-1))));

    // Ricci R_il = R^k_{i k l} and the scalar trace g^{il} R_il.
    Ex ricci[2][2];
    for (int i = 0; i < 2; ++i) {
        for (int l = 0; l < 2; ++l) {
            Ex sum = Num(0);
            for (int k = 0; k < 2; ++k) {
                sum = Add({sum, dgamma[k][i][l][k],
                           Mul(Num(-1), dgamma[k][i][k][l])});
                for (int mm = 0; mm < 2; ++mm) {
                    sum = Add({sum,
                               Mul(m.gamma[k][k][mm], m.gamma[mm][i][l]),
                               Mul(Num(-1),
                                   Mul(m.gamma[k][l][mm], m.gamma[mm][i][k]))});
                }
            }
            ricci[i][l] = riemannSum({sum});
        }
    }
    Ex scalar = Add({Mul(m.G, ricci[0][0]),
                     Mul(Num(-2), Mul(m.F, ricci[0][1])),
                     Mul(m.E, ricci[1][1])});
    scalar = simplifyStrong(Mul(scalar, Pow(m.W, Num(-1))));

    // Brioschi's formula for the Gaussian curvature from the metric alone:
    // an independent route that never forms a Christoffel symbol.
    const Ex Evv = simplifyStrong(diff(diff(m.E, kV), kV));
    const Ex Fuv = simplifyStrong(diff(diff(m.F, kU), kV));
    const Ex Guu = simplifyStrong(diff(diff(m.G, kU), kU));
    const Ex A[3][3] = {
        {Add({Mul(Num(Rational(-1, 2)), Evv), Fuv,
              Mul(Num(Rational(-1, 2)), Guu)}),
         Mul(Num(Rational(1, 2)), m.Eu),
         Add({m.Fu, Mul(Num(Rational(-1, 2)), m.Ev)})},
        {Add({m.Fv, Mul(Num(Rational(-1, 2)), m.Gu)}), m.E, m.F},
        {Mul(Num(Rational(1, 2)), m.Gv), m.F, m.G}};
    const Ex B[3][3] = {
        {Num(0), Mul(Num(Rational(1, 2)), m.Ev), Mul(Num(Rational(1, 2)), m.Gu)},
        {Mul(Num(Rational(1, 2)), m.Ev), m.E, m.F},
        {Mul(Num(Rational(1, 2)), m.Gu), m.F, m.G}};
    const Ex brioschiK = simplifyStrong(Mul(
        Add({riemannDet3(A), Mul(Num(-1), riemannDet3(B))}),
        Pow(Mul(m.W, m.W), Num(-1))));

    const bool wantsCurvature =
        task == RiemannTask::All || task == RiemannTask::Curvature;
    if (wantsCurvature) {
        geom::addStep(
            r, "step.title.geom_riemann_tensor",
            Sym("R_uvuv = " + riemannPlain(riemannUVUV) + ", K = " +
                riemannPlain(gaussK)),
            "step.note.geom_riemann_tensor");
        geom::addStep(
            r, "step.title.geom_riemann_ricci",
            Sym("Ricci_uu = " + riemannPlain(ricci[0][0]) + ", Ricci_uv = " +
                riemannPlain(ricci[0][1]) + ", Ricci_vv = " +
                riemannPlain(ricci[1][1]) + ", R = " + riemannPlain(scalar)),
            "step.note.geom_riemann_ricci");

        bool okK = false, okB = false, okR = false;
        const double kValue = riemannNumber(gaussK, u0, v0, &okK);
        const double bValue = riemannNumber(brioschiK, u0, v0, &okB);
        const double rValue = riemannNumber(scalar, u0, v0, &okR);
        const double tolerance =
            1e-7 * (1.0 + std::fabs(bValue) + std::fabs(kValue));
        addCheck(r, "check.geom_riemann_brioschi",
                 okK && okB && std::fabs(kValue - bValue) <= tolerance, "",
                 "", "K matches Brioschi's formula");
        addCheck(r, "check.geom_riemann_scalar_trace",
                 okK && okR && std::fabs(rValue - 2.0 * kValue) <= tolerance,
                 "", "", "R = 2K in two dimensions");
    }

    const bool wantsGeodesic =
        task == RiemannTask::All || task == RiemannTask::Geodesic;
    if (wantsGeodesic) {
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
        geom::addStep(r, "step.title.geom_riemann_geodesic",
                      Sym(gu + " = 0; " + gv + " = 0"),
                      "step.note.geom_riemann_geodesic");

        // Independent route: the geodesic equations are the Euler-Lagrange
        // equations of L = E u'^2 + 2F u'v' + G v'^2.  The left side is
        // doubled so the u'' coefficient is 2E.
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
        auto matches = [&](const Ex& difference) {
            const Ex local = atPoint(difference, u0, v0);
            if (geom::isZeroEx(local)) return true;
            auto witness = [&](double a, double b, double c, double d) {
                bool ok = false;
                const double value = evalReal(
                    local, {{"du", a}, {"dv", b}, {"ddu", c}, {"ddv", d}},
                    &ok);
                return ok && std::isfinite(value) && std::fabs(value) <= 1e-6;
            };
            return witness(1.3, -0.7, 0.4, -0.2) &&
                   witness(-0.6, 1.1, -0.9, 0.3);
        };
        // Lower the coordinate equations with the metric before comparing:
        // EL_i = 2 (E gu + F gv, F gu + G gv)_i.
        const Ex covU = Add({Mul(m.E, guEx), Mul(m.F, gvEx)});
        const Ex covV = Add({Mul(m.F, guEx), Mul(m.G, gvEx)});
        addCheck(r, "check.geom_riemann_geodesic_euler",
                 matches(Add({Mul(Num(2), covU), Mul(Num(-1), elU)})) &&
                     matches(Add({Mul(Num(2), covV), Mul(Num(-1), elV)})),
                 "", "", "the geodesic equations are the Euler-Lagrange "
                         "equations of the metric");

        r.solution = Sym("geodesic_u: " + gu + " = 0");
        r.functions.push_back("geodesic_u = " + gu + " = 0");
        r.functions.push_back("geodesic_v = " + gv + " = 0");
    } else if (wantsCurvature) {
        r.solution = Sym("K = " + riemannPlain(gaussK));
    } else {
        r.solution = Sym("Gamma^u_uu = " + riemannPlain(m.gamma[0][0][0]));
    }

    r.functions.push_back("g_uu = " + riemannPlain(m.E));
    r.functions.push_back("g_uv = " + riemannPlain(m.F));
    r.functions.push_back("g_vv = " + riemannPlain(m.G));
    r.functions.push_back("det_g = " + riemannPlain(m.W));
    if (task != RiemannTask::Geodesic) {
        r.functions.push_back("Gamma^u_uu = " + riemannPlain(m.gamma[0][0][0]));
        r.functions.push_back("Gamma^u_uv = " + riemannPlain(m.gamma[0][0][1]));
        r.functions.push_back("Gamma^u_vv = " + riemannPlain(m.gamma[0][1][1]));
        r.functions.push_back("Gamma^v_uu = " + riemannPlain(m.gamma[1][0][0]));
        r.functions.push_back("Gamma^v_uv = " + riemannPlain(m.gamma[1][0][1]));
        r.functions.push_back("Gamma^v_vv = " + riemannPlain(m.gamma[1][1][1]));
    }
    if (wantsCurvature) {
        r.functions.push_back("R_uvuv = " + riemannPlain(riemannUVUV));
        r.functions.push_back("K = " + riemannPlain(gaussK));
        r.functions.push_back("Ricci_uu = " + riemannPlain(ricci[0][0]));
        r.functions.push_back("Ricci_uv = " + riemannPlain(ricci[0][1]));
        r.functions.push_back("Ricci_vv = " + riemannPlain(ricci[1][1]));
        r.functions.push_back("R_scalar = " + riemannPlain(scalar));
    }
    r.functions.push_back("at_u0 = " + riemannPlain(u0));
    r.functions.push_back("at_v0 = " + riemannPlain(v0));
    if (wantsCurvature) {
        bool ok = false;
        const double kValue = riemannNumber(gaussK, u0, v0, &ok);
        r.functions.push_back("K_at_point = " +
                              (ok ? geom::decimalText(kValue, 6) : "?"));
        bool okScalar = false;
        const double rValue = riemannNumber(scalar, u0, v0, &okScalar);
        r.functions.push_back("R_at_point = " +
                              (okScalar ? geom::decimalText(rValue, 6) : "?"));
        if (ok) {
            r.hasNumeric = true;
            r.numericValue = kValue;
        }
    }
    r.closedForm = true;
    return r;
}

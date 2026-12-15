// Fragment of geometry_lin.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// --------------------------------------------------- conic properties
//
// Foci, directrices, latus rectum, tangents from a point, the polar line and
// the reflection property of a non-degenerate conic.  The classification, the
// centre and the eigenvalue frame come from the exact machinery above; the
// metric elements (foci, directrices) are numeric because their coordinates
// are irrational in general, while the polar, the tangents and the reflection
// datum are exact whenever the input point is rational.

enum class ConicPropTask { Elements, Polar, Tangents, Reflection };

std::string conicLowerTrim(const std::string& text) {
    std::string out = text;
    for (char& ch : out)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const std::size_t first = out.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const std::size_t last = out.find_last_not_of(" \t\r\n");
    return out.substr(first, last - first + 1);
}

bool conicPropTaskOf(const std::string& text, ConicPropTask* out) {
    const std::string name = conicLowerTrim(text);
    if (name.empty() || name == "elements" || name == "summary" ||
        name == "foci") {
        *out = ConicPropTask::Elements;
    } else if (name == "polar" || name == "pole") {
        *out = ConicPropTask::Polar;
    } else if (name == "tangents" || name == "tangent") {
        *out = ConicPropTask::Tangents;
    } else if (name == "reflection" || name == "optics") {
        *out = ConicPropTask::Reflection;
    } else {
        return false;
    }
    return true;
}

double conicValueAt(const Conic& c, double x, double y) {
    const double A = c.A.n / static_cast<double>(c.A.d);
    const double B = c.B.n / static_cast<double>(c.B.d);
    const double C = c.C.n / static_cast<double>(c.C.d);
    const double D = c.D.n / static_cast<double>(c.D.d);
    const double E = c.E.n / static_cast<double>(c.E.d);
    const double F = c.F.n / static_cast<double>(c.F.d);
    return A * x * x + B * x * y + C * y * y + D * x + E * y + F;
}

Ex conicValueEx(const Conic& c, const Ex& x, const Ex& y) {
    const Ex A = Num(c.A), B = Num(c.B), C = Num(c.C);
    const Ex D = Num(c.D), E = Num(c.E), F = Num(c.F);
    return simplifyStrong(
        Add({Mul(A, Mul(x, x)), Mul(B, Mul(x, y)), Mul(C, Mul(y, y)),
             Mul(D, x), Mul(E, y), F}));
}

// The exact bilinear form T(P, Q) whose zero set is the polar of P.
Ex conicBilinear(const Conic& c, const Ex& x0, const Ex& y0, const Ex& x,
                 const Ex& y) {
    const Ex A = Num(c.A), B = Num(c.B), C = Num(c.C);
    const Ex D = Num(c.D), E = Num(c.E), F = Num(c.F);
    return simplifyStrong(Add(
        {Mul(A, Mul(x0, x)),
         Mul(B, Mul(Num(Rational(1, 2)),
                    Add(Mul(x0, y), Mul(x, y0)))),
         Mul(C, Mul(y0, y)),
         Mul(D, Mul(Num(Rational(1, 2)), Add(x, x0))),
         Mul(E, Mul(Num(Rational(1, 2)), Add(y, y0))), F}));
}

struct PolarLine {
    Rational a, b, c;
};

PolarLine conicPolarOf(const Conic& k, const Rational& x0,
                       const Rational& y0) {
    const Rational half(1, 2);
    PolarLine line;
    line.a = k.A * x0 + k.B * y0 * half + k.D * half;
    line.b = k.B * x0 * half + k.C * y0 + k.E * half;
    line.c = k.D * x0 * half + k.E * y0 * half + k.F;
    return line;
}

struct ConicFrame {
    std::string type;
    bool valid = false;
    bool central = false;
    bool parabola = false;
    double a = 0.0;   // semi-major / transverse semi-axis / radius
    double b = 0.0;   // semi-minor / conjugate semi-axis
    double p = 0.0;   // parabola focal parameter, signed
    double cx = 0.0, cy = 0.0;
    double ux = 0.0, uy = 0.0; // major/transverse/axis-of-symmetry direction
    double wx = 0.0, wy = 0.0; // conjugate / directrix direction
    double vx = 0.0, vy = 0.0; // parabola vertex
    double f1x = 0.0, f1y = 0.0, f2x = 0.0, f2y = 0.0;
    double e = 0.0;
    double lr = 0.0;
    bool twoFoci = false;
    bool hasDirectrix = false;
    double dnx = 0.0, dny = 0.0, dc1 = 0.0, dc2 = 0.0;
};

double conicNorm(double x, double y) { return std::hypot(x, y); }

void conicEigenvector(double A, double B, double C, double lambda, double* vx,
                      double* vy) {
    double x = B / 2.0;
    double y = lambda - A;
    if (std::fabs(x) < 1e-14 && std::fabs(y) < 1e-14) {
        x = lambda - C;
        y = B / 2.0;
    }
    const double len = conicNorm(x, y);
    if (len < 1e-14) {
        *vx = 1.0;
        *vy = 0.0;
        return;
    }
    *vx = x / len;
    *vy = y / len;
}

ConicFrame conicFrameOf(const Conic& c, const std::string& type) {
    ConicFrame f;
    f.type = type;
    const double A = c.A.n / static_cast<double>(c.A.d);
    const double B = c.B.n / static_cast<double>(c.B.d);
    const double C = c.C.n / static_cast<double>(c.C.d);
    const double D = c.D.n / static_cast<double>(c.D.d);
    const double E = c.E.n / static_cast<double>(c.E.d);
    const double F = c.F.n / static_cast<double>(c.F.d);

    if (type == "circle" || type == "ellipse" || type == "hyperbola") {
        const geom::Solve2Result centre = geom::solve2x2(
            Num(Rational(2) * c.A), Num(c.B), Num(-c.D), Num(c.B),
            Num(Rational(2) * c.C), Num(-c.E));
        bool okCentre = false;
        f.cx = geom::realValue(centre.x, &okCentre);
        bool okY = false;
        f.cy = geom::realValue(centre.y, &okY);
        if (!centre.unique || !okCentre || !okY) return f;
        f.central = true;
        const double constant = F + 0.5 * (D * f.cx + E * f.cy);
        const double tr = A + C;
        const double disc = std::hypot(A - C, B);
        const double l1 = 0.5 * (tr + disc);
        const double l2 = 0.5 * (tr - disc);
        if (type == "circle") {
            if (l1 <= 0.0 || constant >= 0.0) return f;
            f.a = f.b = std::sqrt(-constant / l1);
            conicEigenvector(A, B, C, l1, &f.ux, &f.uy);
            conicEigenvector(A, B, C, l2, &f.wx, &f.wy);
            f.e = 0.0;
            f.f1x = f.f2x = f.cx;
            f.f1y = f.f2y = f.cy;
            f.twoFoci = true;
            f.lr = 2.0 * f.a;
            f.valid = true;
            return f;
        }
        if (type == "ellipse") {
            if (l1 <= 0.0 || l2 <= 0.0 || constant >= 0.0) return f;
            const double s1 = std::sqrt(-constant / l1);
            const double s2 = std::sqrt(-constant / l2);
            const bool firstMajor = s1 >= s2;
            f.a = firstMajor ? s1 : s2;
            f.b = firstMajor ? s2 : s1;
            const double lamMajor = firstMajor ? l1 : l2;
            const double lamMinor = firstMajor ? l2 : l1;
            conicEigenvector(A, B, C, lamMajor, &f.ux, &f.uy);
            conicEigenvector(A, B, C, lamMinor, &f.wx, &f.wy);
            const double cc = std::sqrt(std::max(0.0, f.a * f.a - f.b * f.b));
            f.e = cc / f.a;
            f.f1x = f.cx + cc * f.ux;
            f.f1y = f.cy + cc * f.uy;
            f.f2x = f.cx - cc * f.ux;
            f.f2y = f.cy - cc * f.uy;
            f.twoFoci = true;
            f.lr = 2.0 * f.b * f.b / f.a;
            if (f.e > 1e-14) {
                f.hasDirectrix = true;
                f.dnx = f.ux;
                f.dny = f.uy;
                const double base = f.ux * f.cx + f.uy * f.cy;
                f.dc1 = -(base + f.a / f.e);
                f.dc2 = -(base - f.a / f.e);
            }
            f.valid = true;
            return f;
        }
        // Hyperbola.
        const bool firstPositive = l1 > 0.0;
        const double lp = firstPositive ? l1 : l2;
        const double ln = firstPositive ? l2 : l1;
        if (lp <= 0.0 || ln >= 0.0) return f;
        const double a2 = -constant / lp;
        const double b2 = constant / ln;
        if (!(a2 > 0.0) || !(b2 > 0.0)) return f;
        f.a = std::sqrt(a2);
        f.b = std::sqrt(b2);
        conicEigenvector(A, B, C, lp, &f.ux, &f.uy);
        conicEigenvector(A, B, C, ln, &f.wx, &f.wy);
        const double cc = std::sqrt(a2 + b2);
        f.e = cc / f.a;
        f.f1x = f.cx + cc * f.ux;
        f.f1y = f.cy + cc * f.uy;
        f.f2x = f.cx - cc * f.ux;
        f.f2y = f.cy - cc * f.uy;
        f.twoFoci = true;
        f.lr = 2.0 * f.b * f.b / f.a;
        f.hasDirectrix = true;
        f.dnx = f.ux;
        f.dny = f.uy;
        const double base = f.ux * f.cx + f.uy * f.cy;
        f.dc1 = -(base + f.a / f.e);
        f.dc2 = -(base - f.a / f.e);
        f.valid = true;
        return f;
    }

    if (type != "parabola" || (std::fabs(A) < 1e-14 && std::fabs(B) < 1e-14 &&
                               std::fabs(C) < 1e-14))
        return f;
    const double tr = A + C;
    const double disc = std::hypot(A - C, B);
    const double l1 = 0.5 * (tr + disc);
    const double l2 = 0.5 * (tr - disc);
    const bool firstNonzero = std::fabs(l1) >= std::fabs(l2);
    const double lambda = firstNonzero ? l1 : l2;
    if (std::fabs(lambda) < 1e-14) return f;
    double ux = 1.0, uy = 0.0, wx = 0.0, wy = 1.0;
    conicEigenvector(A, B, C, lambda, &ux, &uy);
    conicEigenvector(A, B, C, 0.0, &wx, &wy);
    f.ux = ux;
    f.uy = uy;
    f.wx = wx;
    f.wy = wy;
    const double d = D * ux + E * uy;
    const double e = D * wx + E * wy;
    if (std::fabs(e) < 1e-14) return f;
    const double shiftX = -d / (2.0 * lambda);
    const double shiftY = -(F - d * d / (4.0 * lambda)) / e;
    const double p = -e / (4.0 * lambda);
    f.p = p;
    f.parabola = true;
    f.vx = shiftX * ux + shiftY * wx;
    f.vy = shiftX * uy + shiftY * wy;
    f.f1x = f.vx + p * wx;
    f.f1y = f.vy + p * wy;
    f.e = 1.0;
    f.lr = 4.0 * std::fabs(p);
    f.hasDirectrix = true;
    f.dnx = wx;
    f.dny = wy;
    f.dc1 = -(wx * f.vx + wy * f.vy) + p;
    f.valid = true;
    return f;
}

// The signed value of a*x + b*y + c at a point, normalised by the normal.
double conicLineDistance(double x, double y, double a, double b, double c) {
    const double len = std::hypot(a, b);
    if (len < 1e-14) return 0.0;
    return std::fabs(a * x + b * y + c) / len;
}

// Length of the chord of the conic through (px,py) along direction (dx,dy).
double conicChordLength(const Conic& c, double px, double py, double dx,
                        double dy) {
    const double A = c.A.n / static_cast<double>(c.A.d);
    const double B = c.B.n / static_cast<double>(c.B.d);
    const double C = c.C.n / static_cast<double>(c.C.d);
    const double D = c.D.n / static_cast<double>(c.D.d);
    const double E = c.E.n / static_cast<double>(c.E.d);
    const double q2 = A * dx * dx + B * dx * dy + C * dy * dy;
    if (std::fabs(q2) < 1e-14) return -1.0;
    const double q1 = 2.0 * A * px * dx + B * (px * dy + py * dx) +
                      2.0 * C * py * dy + D * dx + E * dy;
    const double q0 = conicValueAt(c, px, py);
    const double disc = q1 * q1 - 4.0 * q2 * q0;
    if (disc < 0.0) return -1.0;
    return std::sqrt(disc) / std::fabs(q2);
}

std::string conicLineText(const Ex& a, const Ex& b, const Ex& c) {
    return geom::sumTerms({{a, "x"}, {b, "y"}, {c, ""}}) + " = 0";
}

std::string conicNum(double value, int digits = 6) {
    if (std::fabs(value) < 1e-12) return "0";
    return geom::decimalText(value, digits);
}

std::string conicNumericLine(double a, double b, double c) {
    std::ostringstream out;
    auto add = [&](double v, const std::string& body) {
        if (std::fabs(v) < 1e-12) return;
        const bool negative = v < 0.0;
        const bool first = out.str().empty();
        if (!first) out << (negative ? " - " : " + ");
        else if (negative) out << "-";
        const double magnitude = std::fabs(v);
        if (magnitude != 1.0 || body.empty()) out << conicNum(magnitude);
        if (!body.empty()) {
            if (magnitude != 1.0) out << " ";
            out << body;
        }
    };
    add(a, "x");
    add(b, "y");
    add(c, "");
    if (out.str().empty()) out << "0";
    out << " = 0";
    return out.str();
}

Result conicPropFailure(Result& r, const std::string& code,
                        const std::string& detail = "") {
    geom::failCode(r, code, detail);
    return r;
}

Result conicPropsElements(Result& r, const Conic& c) {
    const ConicFrame f = conicFrameOf(c, conicType(c));
    if (!f.valid) return conicPropFailure(r, "geom_degenerate_conic");
    geom::addStep(r, "step.title.geom_conic_props_type",
            Sym("type = " + f.type + ", e = " + conicNum(f.e, 6)),
            "step.note.geom_conic_props_type");
    std::ostringstream axes;
    if (f.central) {
        if (f.type == "circle")
            axes << "centre (" << conicNum(f.cx, 6) << ", "
                 << conicNum(f.cy, 6) << "), radius "
                 << conicNum(f.a, 6);
        else
            axes << "centre (" << conicNum(f.cx, 6) << ", "
                 << conicNum(f.cy, 6) << "), a = "
                 << conicNum(f.a, 6) << ", b = "
                 << conicNum(f.b, 6);
    } else {
        axes << "vertex (" << conicNum(f.vx, 6) << ", "
             << conicNum(f.vy, 6) << "), p = "
             << conicNum(f.p, 6);
    }
    geom::addStep(r, "step.title.geom_conic_props_axes", Sym(axes.str()),
            "step.note.geom_conic_props_axes");

    if (f.twoFoci) {
        geom::addStep(r, "step.title.geom_conic_props_foci",
                Sym("F1 ~ (" + conicNum(f.f1x, 6) + ", " +
                    conicNum(f.f1y, 6) + "), F2 ~ (" +
                    conicNum(f.f2x, 6) + ", " +
                    conicNum(f.f2y, 6) + ")"),
                "step.note.geom_conic_props_foci");
    } else {
        geom::addStep(r, "step.title.geom_conic_props_foci",
                Sym("F ~ (" + conicNum(f.f1x, 6) + ", " +
                    conicNum(f.f1y, 6) + ")"),
                "step.note.geom_conic_props_foci");
    }

    std::ostringstream directrix;
    if (f.hasDirectrix) {
        if (f.type == "parabola") {
            directrix << "directrix ~ "
                      << conicNumericLine(f.dnx, f.dny, f.dc1);
        } else {
            directrix << "directrix_1 ~ "
                      << conicNumericLine(f.dnx, f.dny, f.dc1)
                      << "; directrix_2 ~ "
                      << conicNumericLine(f.dnx, f.dny, f.dc2);
        }
    } else {
        directrix << "no directrix: a circle is the e = 0 case";
    }
    geom::addStep(r, "step.title.geom_conic_props_directrix", Sym(directrix.str()),
            "step.note.geom_conic_props_directrix");

    std::ostringstream metric;
    metric << "latus rectum = " << conicNum(f.lr, 6)
           << ", eccentricity = " << conicNum(f.e, 6);
    geom::addStep(r, "step.title.geom_conic_props_metric", Sym(metric.str()),
            "step.note.geom_conic_props_metric");

    // Focus-directrix definition: |QF| / dist(Q, directrix) = e at the vertex
    // on that focus's side.
    bool focusDirectrix = true;
    if (f.hasDirectrix && f.type != "parabola" && f.twoFoci) {
        const double q1x = f.cx + f.a * f.ux;
        const double q1y = f.cy + f.a * f.uy;
        const double q2x = f.cx - f.a * f.ux;
        const double q2y = f.cy - f.a * f.uy;
        const double d1 = std::hypot(q1x - f.f1x, q1y - f.f1y);
        const double d2 = std::hypot(q2x - f.f2x, q2y - f.f2y);
        const double l1 = conicLineDistance(q1x, q1y, f.dnx, f.dny, f.dc1);
        const double l2 = conicLineDistance(q2x, q2y, f.dnx, f.dny, f.dc2);
        focusDirectrix = l1 > 1e-12 && l2 > 1e-12 &&
                         std::fabs(d1 / l1 - f.e) <= 1e-7 &&
                         std::fabs(d2 / l2 - f.e) <= 1e-7;
    } else if (f.type == "parabola") {
        const double d1 = std::hypot(f.vx - f.f1x, f.vy - f.f1y);
        const double l1 = conicLineDistance(f.vx, f.vy, f.dnx, f.dny, f.dc1);
        focusDirectrix = l1 > 1e-12 && std::fabs(d1 / l1 - 1.0) <= 1e-7;
    }
    addCheck(r, "check.geom_conic_props_focus_directrix", focusDirectrix, "",
             "", "|QF| = e dist(Q, directrix)");

    // The chord through a focus perpendicular to the axis is the latus rectum.
    bool latusOk = false;
    if (f.twoFoci && f.type != "circle") {
        const double length = conicChordLength(c, f.f1x, f.f1y, f.wx, f.wy);
        latusOk = length > 0.0 && std::fabs(length - f.lr) <= 1e-7 * f.lr;
    } else if (f.type == "parabola") {
        const double length = conicChordLength(c, f.f1x, f.f1y, f.ux, f.uy);
        latusOk = length > 0.0 && std::fabs(length - f.lr) <= 1e-7 * f.lr;
    } else {
        const double length = conicChordLength(c, f.f1x, f.f1y, f.wx, f.wy);
        latusOk = length > 0.0 && std::fabs(length - 2.0 * f.a) <= 1e-7;
    }
    addCheck(r, "check.geom_conic_props_latus_rectum", latusOk, "", "",
             "the focal chord perpendicular to the axis has the printed length");

    const bool classOk =
        f.type == "circle"       ? std::fabs(f.e) <= 1e-12
        : f.type == "ellipse"    ? f.e > 0.0 && f.e < 1.0
        : f.type == "hyperbola"  ? f.e > 1.0
                                 : std::fabs(f.e - 1.0) <= 1e-12;
    addCheck(r, "check.geom_conic_props_eccentricity", classOk, "", "",
             "the eccentricity matches the class");

    std::ostringstream plain;
    plain << f.type << ": e = " << conicNum(f.e, 6)
          << ", latus rectum = " << conicNum(f.lr, 6);
    r.solution = Sym(plain.str());
    r.functions.push_back("focus_1 ~ (" + conicNum(f.f1x, 6) + ", " +
                          conicNum(f.f1y, 6) + ")");
    if (f.twoFoci)
        r.functions.push_back("focus_2 ~ (" + conicNum(f.f2x, 6) +
                              ", " + conicNum(f.f2y, 6) + ")");
    if (f.central && f.type != "circle")
        r.functions.push_back("semi-axes = (" + conicNum(f.a, 6) +
                              ", " + conicNum(f.b, 6) + ")");
    r.functions.push_back("eccentricity = " + conicNum(f.e, 6));
    r.functions.push_back("latus rectum = " + conicNum(f.lr, 6));
    r.hasNumeric = true;
    r.numericValue = f.e;
    r.closedForm = false;
    r.warnings.push_back("warning.geom_conic_props_numeric");
    return r;
}

Result conicPropsPolar(Result& r, const Conic& c, const ConicFrame& f,
                       const Rational& x0, const Rational& y0) {
    (void)f;
    const PolarLine line = conicPolarOf(c, x0, y0);
    const Rational value = c.A * x0 * x0 + c.B * x0 * y0 + c.C * y0 * y0 +
                           c.D * x0 + c.E * y0 + c.F;
    const Ex pa = Num(line.a), pb = Num(line.b), pc = Num(line.c);
    geom::addStep(r, "step.title.geom_conic_props_polar",
            Sym("P = (" + ratText(x0) + ", " + ratText(y0) + "), F(P) = " +
                ratText(value)),
            "step.note.geom_conic_props_polar");
    geom::addStep(r, "step.title.geom_conic_props_polar_line",
            Sym(conicLineText(pa, pb, pc)),
            "step.note.geom_conic_props_polar_line");

    const bool onConic = value.isZero();
    if (onConic) {
        // At a point of the conic the polar is the tangent: the gradient at P
        // is twice the polar's normal and the constant follows from P.
        const Rational gx = Rational(2) * c.A * x0 + c.B * y0 + c.D;
        const Rational gy = c.B * x0 + Rational(2) * c.C * y0 + c.E;
        geom::addStep(r, "step.title.geom_conic_props_polar_tangent_line",
                Sym("grad F(P) = (" + ratText(gx) + ", " + ratText(gy) + ")"),
                "step.note.geom_conic_props_polar_tangent_line");
        addCheck(r, "check.geom_conic_props_polar_tangent",
                 line.a * Rational(2) == gx && line.b * Rational(2) == gy, "",
                 "", "the polar of a point on the conic is its tangent");
    } else {
        geom::addStep(r, "step.title.geom_conic_props_polar_chord",
                Sym("T(P, Q) = 0: the polar is the chord of contact for the "
                    "tangents drawn from P"),
                "step.note.geom_conic_props_polar_chord");
    }

    // Incidence: the polar evaluated at P is the conic value at P.
    addCheck(r, "check.geom_conic_props_polar_incidence",
             geom::isZeroEx(Add({Mul(pa, Num(x0)), Mul(pb, Num(y0)), pc,
                                 Num(-value)})),
             "", "", "polar(P) at P = F(P)");

    // Reciprocity: T(P, Q) = T(Q, P) on two probe points, computed through
    // the polar of each point in turn.
    bool symmetric = true;
    for (const auto& probe : {std::pair<Rational, Rational>(1, 0),
                              std::pair<Rational, Rational>(0, 1)}) {
        const PolarLine other = conicPolarOf(c, probe.first, probe.second);
        const Rational pq = line.a * probe.first + line.b * probe.second + line.c;
        const Rational qp = other.a * x0 + other.b * y0 + other.c;
        if (!(pq == qp)) symmetric = false;
    }
    addCheck(r, "check.geom_conic_props_polar_symmetry", symmetric, "", "",
             "T(P, Q) = T(Q, P)");

    std::ostringstream plain;
    plain << "polar: " << conicLineText(pa, pb, pc);
    r.solution = Sym(plain.str());
    r.functions.push_back("polar = " + conicLineText(pa, pb, pc));
    r.functions.push_back("F(P) = " + ratText(value));
    r.closedForm = true;
    return r;
}

Result conicPropsTangents(Result& r, const Conic& c, const ConicFrame& f,
                          const Rational& x0, const Rational& y0) {
    (void)f;
    const PolarLine chord = conicPolarOf(c, x0, y0);
    if (chord.a.isZero() && chord.b.isZero())
        return conicPropFailure(r, "geom_no_real_tangents");
    const Rational value = c.A * x0 * x0 + c.B * x0 * y0 + c.C * y0 * y0 +
                           c.D * x0 + c.E * y0 + c.F;
    geom::addStep(r, "step.title.geom_conic_props_chord",
            Sym("P = (" + ratText(x0) + ", " + ratText(y0) +
                "); chord of contact: " +
                conicLineText(Num(chord.a), Num(chord.b), Num(chord.c))),
            "step.note.geom_conic_props_chord");

    // A point on the line, then the direction along it.
    Ex px, py;
    if (!chord.a.isZero()) {
        px = Num(-chord.c / chord.a);
        py = Num(0);
    } else if (!chord.b.isZero()) {
        px = Num(0);
        py = Num(-chord.c / chord.b);
    } else {
        return conicPropFailure(r, "geom_no_real_tangents");
    }
    const Ex dx = Num(chord.b);
    const Ex dy = Num(-chord.a);
    const Rational q2 = c.A * chord.b * chord.b - c.B * chord.a * chord.b +
                        c.C * chord.a * chord.a;
    Rational q1, q0;
    // Coefficients of the restriction to the chord, as exact rationals.
    const Rational bx = chord.b;
    const Rational by = -chord.a;
    Rational sx, sy;
    if (!chord.a.isZero()) {
        sx = -chord.c / chord.a;
        sy = Rational(0);
    } else {
        sx = Rational(0);
        sy = -chord.c / chord.b;
    }
    q1 = Rational(2) * c.A * sx * bx + c.B * (sx * by + sy * bx) +
         Rational(2) * c.C * sy * by + c.D * bx + c.E * by;
    q0 = c.A * sx * sx + c.B * sx * sy + c.C * sy * sy + c.D * sx + c.E * sy +
         c.F;
    if (!q2.isZero() && (q1 * q1 - Rational(4) * q2 * q0).isNeg())
        return conicPropFailure(r, "geom_no_real_tangents");
    const std::vector<Ex> roots = solveQuadraticExact(q2, q1, q0);
    if (roots.empty()) return conicPropFailure(r, "geom_no_real_tangents");

    std::vector<std::pair<Ex, Ex>> contacts;
    for (const Ex& t : roots) {
        const Ex qx = simplifyStrong(Add(px, Mul(t, dx)));
        const Ex qy = simplifyStrong(Add(py, Mul(t, dy)));
        contacts.push_back({qx, qy});
    }
    std::ostringstream contactText;
    for (std::size_t i = 0; i < contacts.size(); ++i) {
        if (i) contactText << "; ";
        contactText << "Q_" << (i + 1) << " = "
                    << geom::point2Text(contacts[i].first, contacts[i].second);
    }
    geom::addStep(r, "step.title.geom_conic_props_contact", Sym(contactText.str()),
            "step.note.geom_conic_props_contact");

    std::vector<Ex> la, lb, lc;
    for (const auto& q : contacts) {
        const Ex a = simplifyStrong(Add(
            {Mul(Num(c.A), q.first),
             Mul(Num(c.B / Rational(2)), q.second), Num(c.D / Rational(2))}));
        const Ex b = simplifyStrong(Add(
            {Mul(Num(c.B / Rational(2)), q.first),
             Mul(Num(c.C), q.second), Num(c.E / Rational(2))}));
        const Ex cc = simplifyStrong(Add(
            {Mul(Num(c.D / Rational(2)), q.first),
             Mul(Num(c.E / Rational(2)), q.second), Num(c.F)}));
        la.push_back(a);
        lb.push_back(b);
        lc.push_back(cc);
    }
    std::ostringstream lines;
    for (std::size_t i = 0; i < la.size(); ++i) {
        if (i) lines << "; ";
        lines << "tangent_" << (i + 1) << ": "
              << conicLineText(la[i], lb[i], lc[i]);
    }
    geom::addStep(r, "step.title.geom_conic_props_tangent_lines", Sym(lines.str()),
            "step.note.geom_conic_props_tangent_lines");

    // The chord of contact is the polar: substituting the tangent at Q_i into
    // the conic must have a double root, and each tangent must pass P.
    bool contactOk = true;
    bool incidenceOk = true;
    bool discriminantOk = true;
    for (std::size_t i = 0; i < contacts.size(); ++i) {
        const Ex at = conicValueEx(c, contacts[i].first, contacts[i].second);
        bool okValue = false;
        const double numeric = geom::realValue(at, &okValue);
        if (!okValue || std::fabs(numeric) > 1e-8) contactOk = false;

        const Ex atP = simplifyStrong(
            Add({Mul(la[i], Num(x0)), Mul(lb[i], Num(y0)), lc[i]}));
        bool okP = false;
        const double numericP = geom::realValue(atP, &okP);
        if (!okP || std::fabs(numericP) > 1e-8) incidenceOk = false;

        // Direction along the tangent: (b, -a); evaluate the restricted
        // quadratic and require zero discriminant.
        const Ex rdx = lb[i];
        const Ex rdy = Mul(Num(-1), la[i]);
        // Point on the tangent: solve a x + b y + c = 0.
        Ex tx, ty;
        if (!la[i]->isZero()) {
            tx = simplifyStrong(Mul(Num(-1), Mul(lc[i], Pow(la[i], Num(-1)))));
            ty = Num(0);
        } else if (!lb[i]->isZero()) {
            tx = Num(0);
            ty = simplifyStrong(Mul(Num(-1), Mul(lc[i], Pow(lb[i], Num(-1)))));
        } else {
            discriminantOk = false;
            continue;
        }
        const Ex q2e = simplifyStrong(Add(
            {Mul(Num(c.A), Mul(rdx, rdx)), Mul(Num(c.B), Mul(rdx, rdy)),
             Mul(Num(c.C), Mul(rdy, rdy))}));
        const Ex q1e = simplifyStrong(Add(
            {Mul(Num(Rational(2) * c.A), Mul(tx, rdx)),
             Mul(Num(c.B), Add(Mul(tx, rdy), Mul(ty, rdx))),
             Mul(Num(Rational(2) * c.C), Mul(ty, rdy)),
             Mul(Num(c.D), rdx), Mul(Num(c.E), rdy)}));
        const Ex q0e = conicValueEx(c, tx, ty);
        const Ex disc = simplifyStrong(
            Add({Mul(q1e, q1e),
                 Mul(Num(-4), Mul(q2e, q0e))}));
        bool okDisc = false;
        const double discValue = geom::realValue(disc, &okDisc);
        const double scale = 1.0 + std::fabs(geom::realValue(q1e));
        if (!okDisc || std::fabs(discValue) > 1e-7 * scale * scale)
            discriminantOk = false;
    }
    addCheck(r, "check.geom_conic_props_tangent_contact", contactOk, "", "",
             "each contact point lies on the conic");
    addCheck(r, "check.geom_conic_props_tangent_incidence", incidenceOk, "",
             "", "each tangent passes through P");
    addCheck(r, "check.geom_conic_props_tangent_discriminant",
             discriminantOk, "", "",
             "each tangent meets the conic in a double point");

    // The tangent lines are rational exactly when both roots of the
    // restriction are rational, which solveQuadraticExact reports by returning
    // plain numbers.
    const bool exact = std::all_of(
        roots.begin(), roots.end(), [](const Ex& e) { return e && e->isNum(); });

    r.functions.push_back("contact chord = " +
                          conicLineText(Num(chord.a), Num(chord.b),
                                        Num(chord.c)));
    for (std::size_t i = 0; i < la.size(); ++i)
        r.functions.push_back("tangent_" + std::to_string(i + 1) + " = " +
                              conicLineText(la[i], lb[i], lc[i]));
    std::ostringstream plain;
    plain << contacts.size() << " tangent(s) from (" << ratText(x0) << ", "
          << ratText(y0) << ")";
    r.solution = Sym(plain.str());
    r.closedForm = exact;
    return r;
}

Result conicPropsReflection(Result& r, const Conic& c, const ConicFrame& f,
                            const Rational& x0, const Rational& y0) {
    if (!f.valid) return conicPropFailure(r, "geom_degenerate_conic");
    const double x = x0.n / static_cast<double>(x0.d);
    const double y = y0.n / static_cast<double>(y0.d);
    const double value = conicValueAt(c, x, y);
    const double scale = 1.0 + std::fabs(x) + std::fabs(y);
    addCheck(r, "check.geom_conic_props_point_on_conic",
             std::fabs(value) <= 1e-9 * scale * scale, "", "",
             "the reflection property is stated at a point of the conic");
    if (std::fabs(value) > 1e-9 * scale * scale)
        return conicPropFailure(r, "geom_point_off_conic");

    const PolarLine tangent = conicPolarOf(c, x0, y0);
    const double na =
        (Rational(2) * c.A * x0 + c.B * y0 + c.D).n /
        static_cast<double>((Rational(2) * c.A * x0 + c.B * y0 + c.D).d);
    const double nb =
        (c.B * x0 + Rational(2) * c.C * y0 + c.E).n /
        static_cast<double>((c.B * x0 + Rational(2) * c.C * y0 + c.E).d);
    geom::addStep(r, "step.title.geom_conic_props_reflection_tangent",
            Sym("tangent: " + conicLineText(Num(tangent.a), Num(tangent.b),
                                            Num(tangent.c)) +
                "; normal = (" + conicNum(na, 6) + ", " +
                conicNum(nb, 6) + ")"),
            "step.note.geom_conic_props_reflection_tangent");

    const double n2 = na * na + nb * nb;
    if (n2 < 1e-24) return conicPropFailure(r, "geom_degenerate_conic");
    double dx = x - f.f1x;
    double dy = y - f.f1y;
    const double dlen = std::hypot(dx, dy);
    if (dlen < 1e-12) return conicPropFailure(r, "geom_degenerate_conic");
    dx /= dlen;
    dy /= dlen;
    const double projection = dx * na + dy * nb;
    const double rx = dx - 2.0 * projection * na / n2;
    const double ry = dy - 2.0 * projection * nb / n2;

    double gx = 0.0, gy = 0.0;
    std::string target;
    if (f.type == "parabola") {
        gx = f.wx;
        gy = f.wy;
        if (rx * gx + ry * gy < 0.0) {
            gx = -gx;
            gy = -gy;
        }
        target = "parallel to the axis";
    } else if (f.type == "circle") {
        gx = x - f.cx;
        gy = y - f.cy;
        target = "along the diameter away from the centre";
    } else if (f.type == "hyperbola") {
        gx = x - f.f2x;
        gy = y - f.f2y;
        target = "away from focus_2";
    } else {
        gx = f.f2x - x;
        gy = f.f2y - y;
        target = "toward focus_2";
    }
    const double glen = std::hypot(gx, gy);
    if (glen < 1e-12) return conicPropFailure(r, "geom_degenerate_conic");
    geom::addStep(r, "step.title.geom_conic_props_reflection_ray",
            Sym("reflected direction = (" + conicNum(rx, 6) + ", " +
                conicNum(ry, 6) + "), target: " + target),
            "step.note.geom_conic_props_reflection_ray");

    const double cross = rx * gy - ry * gx;
    const double dot = rx * gx + ry * gy;
    const double sine = std::fabs(cross) / (glen * std::hypot(rx, ry));
    const double incidence = std::acos(std::max(
        -1.0, std::min(1.0, std::fabs(projection) /
                                std::max(1e-15, std::hypot(na, nb)))));
    const double outgoing = std::acos(std::max(
        -1.0, std::min(1.0, std::fabs(-rx * na - ry * nb) /
                                std::max(1e-15, std::hypot(na, nb)))));
    geom::addStep(r, "step.title.geom_conic_props_reflection_check",
            Sym("angle to the normal: in = " +
                conicNum(incidence * 180.0 / geom::kPi, 6) +
                " deg, out = " +
                conicNum(outgoing * 180.0 / geom::kPi, 6) + " deg"),
            "step.note.geom_conic_props_reflection_check");
    addCheck(r, "check.geom_conic_props_reflection",
             sine <= 1e-7 && dot > 0.0, "", "",
             "the reflected ray follows the stated target direction");
    addCheck(r, "check.geom_conic_props_reflection_angle",
             std::fabs(incidence - outgoing) <= 1e-7, "", "",
             "the angle with the normal is preserved");

    r.solution = Sym("reflection at (" + ratText(x0) + ", " + ratText(y0) +
                     "): the ray leaves " + target);
    r.functions.push_back("normal = (" + conicNum(na, 6) + ", " +
                          conicNum(nb, 6) + ")");
    r.functions.push_back("reflected = (" + conicNum(rx, 6) + ", " +
                          conicNum(ry, 6) + ")");
    r.functions.push_back("angle = " +
                          conicNum(outgoing * 180.0 / geom::kPi, 6) +
                          " deg");
    r.hasNumeric = true;
    r.numericValue = outgoing * 180.0 / geom::kPi;
    r.closedForm = false;
    return r;
}

Result geomConicPropertiesTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_conic_properties", "x");
    const Ex ea = requireRational(req, "a", "1");
    const Ex eb = requireRational(req, "b", "0");
    const Ex ec = requireRational(req, "c", "4");
    const Ex ed = requireRational(req, "d", "0");
    const Ex ee = requireRational(req, "e", "0");
    const Ex ef = requireRational(req, "f", "-4");
    Conic c;
    rationalOf(ea, &c.A);
    rationalOf(eb, &c.B);
    rationalOf(ec, &c.C);
    rationalOf(ed, &c.D);
    rationalOf(ee, &c.E);
    rationalOf(ef, &c.F);

    const std::string type = conicType(c);
    if (type != "circle" && type != "ellipse" && type != "hyperbola" &&
        type != "parabola")
        return conicPropFailure(r, "geom_degenerate_conic");

    ConicPropTask task;
    if (!conicPropTaskOf(req.text("task", "elements"), &task))
        return conicPropFailure(r, "geom_bad_data");

    const std::string defaultX =
        task == ConicPropTask::Reflection ? "2" : "3";
    const Ex epx = requireRational(req, "px", defaultX);
    const Ex epy = requireRational(req, "py", "0");
    Rational x0, y0;
    rationalOf(epx, &x0);
    rationalOf(epy, &y0);

    const ConicFrame frame = conicFrameOf(c, type);
    if (!frame.valid) return conicPropFailure(r, "geom_degenerate_conic");
    switch (task) {
        case ConicPropTask::Elements:
            return conicPropsElements(r, c);
        case ConicPropTask::Polar:
            return conicPropsPolar(r, c, frame, x0, y0);
        case ConicPropTask::Tangents:
            return conicPropsTangents(r, c, frame, x0, y0);
        case ConicPropTask::Reflection:
            return conicPropsReflection(r, c, frame, x0, y0);
    }
    return conicPropFailure(r, "geom_bad_data");
}

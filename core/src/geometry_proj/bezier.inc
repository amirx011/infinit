// Fragment of geometry_proj.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------------------- Bezier

long long binomial(int n, int k) {
    if (k < 0 || k > n) return 0;
    if (k > n - k) k = n - k;
    long long result = 1;
    for (int i = 1; i <= k; ++i) result = result * (n - k + i) / i;
    return result;
}

Ex bernstein(int n, int i, const Ex& t) {
    return Mul(Num(binomial(n, i)), Pow(t, Num(i)),
               Pow(Add({Num(1), Mul(Num(-1), t)}), Num(n - i)));
}

Vec2 bezierPoint(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    Vec2 out{Num(0), Num(0)};
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, t));
        out.x = Add({out.x, Mul(b, points[static_cast<size_t>(i)].x)});
        out.y = Add({out.y, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    return {simplifyStrong(out.x), simplifyStrong(out.y)};
}

std::vector<Vec2> bezierDerivativeControl(const std::vector<Vec2>& points) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<Vec2> out;
    for (int i = 0; i < n; ++i) {
        out.push_back({Add({points[static_cast<size_t>(i + 1)].x,
                            Mul(Num(-1), points[static_cast<size_t>(i)].x)}),
                       Add({points[static_cast<size_t>(i + 1)].y,
                            Mul(Num(-1), points[static_cast<size_t>(i)].y)})});
    }
    return out;
}

Vec2 bezierDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    const std::vector<Vec2> d = bezierDerivativeControl(points);
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    return {simplifyStrong(Mul(Num(n), out.x)),
            simplifyStrong(Mul(Num(n), out.y))};
}

Vec2 bezierSecondDerivative(const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    if (n < 2) return {Num(0), Num(0)};
    std::vector<Vec2> d;
    for (int i = 0; i < n - 1; ++i) {
        d.push_back(
            {Add({points[static_cast<size_t>(i + 2)].x,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].x),
                  points[static_cast<size_t>(i)].x}),
             Add({points[static_cast<size_t>(i + 2)].y,
                  Mul(Num(-2), points[static_cast<size_t>(i + 1)].y),
                  points[static_cast<size_t>(i)].y})});
    }
    Vec2 out{Num(0), Num(0)};
    for (size_t i = 0; i < d.size(); ++i) {
        const Ex b =
            simplifyStrong(bernstein(static_cast<int>(d.size()) - 1,
                                     static_cast<int>(i), t));
        out.x = Add({out.x, Mul(b, d[i].x)});
        out.y = Add({out.y, Mul(b, d[i].y)});
    }
    const Ex scale = Num(n * (n - 1));
    return {simplifyStrong(Mul(scale, out.x)),
            simplifyStrong(Mul(scale, out.y))};
}

// Signed curvature of a plane curve: kappa = (x' y'' - y' x'') / |r'|^3.
// A vanishing tangent leaves it undefined rather than dividing by zero.
Ex signedCurvature(const Vec2& d, const Vec2& dd, bool* ok) {
    const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
    if (geom::isZeroEx(speed2)) {
        *ok = false;
        return Num(0);
    }
    const Ex numerator = simplifyStrong(
        Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
    const Ex denominator = simplifyStrong(Mul(Sqrt(speed2), speed2));
    *ok = true;
    return simplifyStrong(Mul(numerator, Pow(denominator, Num(-1))));
}

std::pair<std::vector<Vec2>, std::vector<Vec2>> deCasteljauSplit(
    const std::vector<Vec2>& points, const Ex& t) {
    const int n = static_cast<int>(points.size()) - 1;
    std::vector<std::vector<Vec2>> levels;
    levels.push_back(points);
    for (int level = 1; level <= n; ++level) {
        std::vector<Vec2> next;
        for (int i = 0; i <= n - level; ++i) {
            const Vec2& p = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i)];
            const Vec2& q = levels[static_cast<size_t>(level - 1)]
                                  [static_cast<size_t>(i + 1)];
            next.push_back(
                {simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.x),
                                     Mul(t, q.x)})),
                 simplifyStrong(Add({Mul(Add({Num(1), Mul(Num(-1), t)}), p.y),
                                     Mul(t, q.y)}))});
        }
        levels.push_back(next);
    }
    std::vector<Vec2> left, right;
    for (int level = 0; level <= n; ++level)
        left.push_back(levels[static_cast<size_t>(level)][0]);
    for (int level = n; level >= 0; --level)
        right.push_back(levels[static_cast<size_t>(level)]
                              [static_cast<size_t>(n - level)]);
    return {left, right};
}

double bezierSpeed(const std::vector<Vec2>& derivative, double t) {
    bool ok = true;
    const Ex ts = Num(Rational::fromDouble(t));
    Ex dx = Num(0), dy = Num(0);
    const int n = static_cast<int>(derivative.size()) - 1;
    for (int i = 0; i <= n; ++i) {
        const Ex b = simplifyStrong(bernstein(n, i, ts));
        dx = Add({dx, Mul(b, derivative[static_cast<size_t>(i)].x)});
        dy = Add({dy, Mul(b, derivative[static_cast<size_t>(i)].y)});
    }
    const double vx = geom::realValue(dx, &ok);
    const double vy = geom::realValue(dy, &ok);
    if (!ok || !std::isfinite(vx) || !std::isfinite(vy)) return NAN;
    // The difference polygon is the derivative divided by the curve degree.
    return static_cast<double>(derivative.size()) * std::hypot(vx, vy);
}

double simpson(const std::vector<Vec2>& derivative, double a, double b,
               double eps, int depth) {
    const double c = (a + b) / 2.0;
    const double fa = bezierSpeed(derivative, a);
    const double fb = bezierSpeed(derivative, b);
    const double fc = bezierSpeed(derivative, c);
    if (!std::isfinite(fa) || !std::isfinite(fb) || !std::isfinite(fc))
        return NAN;
    const double whole = (b - a) * (fa + 4.0 * fc + fb) / 6.0;
    const double left = (c - a) * (fa + 4.0 * bezierSpeed(derivative, (a + c) / 2.0) + fc) / 6.0;
    const double right = (b - c) * (fc + 4.0 * bezierSpeed(derivative, (c + b) / 2.0) + fb) / 6.0;
    if (depth <= 0 || std::fabs(left + right - whole) <= 15.0 * eps)
        return left + right + (left + right - whole) / 15.0;
    return simpson(derivative, a, c, eps / 2.0, depth - 1) +
           simpson(derivative, c, b, eps / 2.0, depth - 1);
}

double bezierLength(const std::vector<Vec2>& points, bool* ok) {
    const std::vector<Vec2> derivative = bezierDerivativeControl(points);
    const double value = simpson(derivative, 0.0, 1.0, 1e-10, 20);
    *ok = std::isfinite(value);
    return value;
}

// ------------------------------------------------------------- B-splines
//
// A B-spline is evaluated in homogeneous coordinates (w x, w y, w), so a
// NURBS curve reuses the de Boor code of a polynomial one and the Euclidean
// point is the homogeneous point divided by its weight.  Knots, weights and
// parameters are exact rationals, so every reported value stays exact.

struct BsplineCurve {
    std::vector<Rational> knots;
    std::vector<Ex> x, y, w;
};

std::string bsplineTrim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<Rational> parseRationalNumbers(const std::string& raw,
                                           const std::string& key) {
    std::vector<Rational> out;
    for (const std::string& token : geom::listTokens(raw)) {
        const Ex e = simplify(parseExpr(token));
        if (!e || !e->isNum())
            throw EngineError("geom_bad_data", "the entries must be rational",
                              key);
        out.push_back(e->num);
    }
    return out;
}

std::string rationalListText(const std::vector<Rational>& values) {
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out += ", ";
        out += rationalToString(values[i]);
    }
    return out;
}

std::vector<Rational> clampedKnots(int n, int p) {
    std::vector<Rational> knots(static_cast<std::size_t>(p) + 1, Rational(0));
    const int interior = n - p;
    for (int j = 1; j <= interior; ++j)
        knots.push_back(Rational(j, interior + 1));
    for (int j = 0; j <= p; ++j) knots.push_back(Rational(1));
    return knots;
}

int bsplineSpan(const std::vector<Rational>& knots, int p, int n,
                const Rational& t) {
    if (!(knots[static_cast<std::size_t>(p)] < t)) return p;
    if (!(t < knots[static_cast<std::size_t>(n + 1)])) return n;
    int low = p, high = n;
    while (true) {
        const int mid = (low + high) / 2;
        if (t < knots[static_cast<std::size_t>(mid)])
            high = mid;
        else if (t < knots[static_cast<std::size_t>(mid + 1)])
            return mid;
        else
            low = mid + 1;
    }
}

Rational bsplineBasis(const std::vector<Rational>& knots, int p, int i,
                      const Rational& t) {
    if (p == 0) {
        const Rational& left = knots[static_cast<std::size_t>(i)];
        const Rational& right = knots[static_cast<std::size_t>(i + 1)];
        if (!(t < left) && t < right) return Rational(1);
        // The right endpoint belongs to the last non-empty span.
        if (t == knots.back() && t == right && left < right) return Rational(1);
        return Rational(0);
    }
    Rational value(0);
    const Rational leftWidth = knots[static_cast<std::size_t>(i + p)] -
                               knots[static_cast<std::size_t>(i)];
    if (!leftWidth.isZero())
        value = value + (t - knots[static_cast<std::size_t>(i)]) / leftWidth *
                            bsplineBasis(knots, p - 1, i, t);
    const Rational rightWidth =
        knots[static_cast<std::size_t>(i + p + 1)] -
        knots[static_cast<std::size_t>(i + 1)];
    if (!rightWidth.isZero())
        value = value +
                (knots[static_cast<std::size_t>(i + p + 1)] - t) / rightWidth *
                    bsplineBasis(knots, p - 1, i + 1, t);
    return value;
}

Ex deBoorCoordinate(const std::vector<Ex>& control,
                    const std::vector<Rational>& knots, int p, int n,
                    const Rational& t) {
    const int k = bsplineSpan(knots, p, n, t);
    std::vector<Ex> d(static_cast<std::size_t>(p) + 1);
    for (int j = 0; j <= p; ++j)
        d[static_cast<std::size_t>(j)] =
            control[static_cast<std::size_t>(k - p + j)];
    for (int r = 1; r <= p; ++r) {
        for (int j = p; j >= r; --j) {
            const Rational width =
                knots[static_cast<std::size_t>(j + 1 + k - r)] -
                knots[static_cast<std::size_t>(j + k - p)];
            Rational alpha(0);
            if (!width.isZero())
                alpha =
                    (t - knots[static_cast<std::size_t>(j + k - p)]) / width;
            d[static_cast<std::size_t>(j)] = simplifyStrong(Add(
                {Mul(Num(Rational(1) - alpha),
                     d[static_cast<std::size_t>(j - 1)]),
                 Mul(Num(alpha), d[static_cast<std::size_t>(j)])}));
        }
    }
    return d[static_cast<std::size_t>(p)];
}

std::array<Ex, 3> bsplineHomogeneous(const BsplineCurve& curve, int p,
                                     const Rational& t) {
    const int n = static_cast<int>(curve.x.size()) - 1;
    return {deBoorCoordinate(curve.x, curve.knots, p, n, t),
            deBoorCoordinate(curve.y, curve.knots, p, n, t),
            deBoorCoordinate(curve.w, curve.knots, p, n, t)};
}

Vec2 bsplinePoint(const std::array<Ex, 3>& homogeneous) {
    const Ex inverse = Pow(homogeneous[2], Num(-1));
    return {simplifyStrong(Mul(homogeneous[0], inverse)),
            simplifyStrong(Mul(homogeneous[1], inverse))};
}

std::vector<Ex> bsplineDerivativeControl(const std::vector<Ex>& control,
                                         const std::vector<Rational>& knots,
                                         int p) {
    std::vector<Ex> out;
    const int n = static_cast<int>(control.size()) - 1;
    for (int i = 0; i < n; ++i) {
        const Rational width = knots[static_cast<std::size_t>(i + p + 1)] -
                               knots[static_cast<std::size_t>(i + 1)];
        if (width.isZero()) {
            out.push_back(Num(0));
            continue;
        }
        out.push_back(simplifyStrong(Mul(
            Num(Rational(p) / width),
            Add({control[static_cast<std::size_t>(i + 1)],
                 Mul(Num(-1), control[static_cast<std::size_t>(i)])}))));
    }
    return out;
}

std::vector<Rational> innerKnots(const std::vector<Rational>& knots) {
    if (knots.size() <= 2) return {};
    return std::vector<Rational>(knots.begin() + 1, knots.end() - 1);
}

// Bohm's single knot insertion: one extra control point, same curve.
BsplineCurve insertKnot(const BsplineCurve& curve, int p, const Rational& u) {
    const int n = static_cast<int>(curve.x.size()) - 1;
    const int k = bsplineSpan(curve.knots, p, n, u);
    BsplineCurve out;
    out.knots = curve.knots;
    out.knots.insert(out.knots.begin() + k + 1, u);
    out.x.assign(static_cast<std::size_t>(n) + 2, Num(0));
    out.y.assign(static_cast<std::size_t>(n) + 2, Num(0));
    out.w.assign(static_cast<std::size_t>(n) + 2, Num(0));
    auto blend = [&](std::size_t index, const std::vector<Ex>& source,
                     std::vector<Ex>* target) {
        const Rational alpha =
            (u - curve.knots[index]) /
            (curve.knots[index + static_cast<std::size_t>(p)] -
             curve.knots[index]);
        (*target)[index] = simplifyStrong(
            Add({Mul(Num(alpha), source[index]),
                 Mul(Num(Rational(1) - alpha), source[index - 1])}));
    };
    for (std::size_t i = 0; i <= static_cast<std::size_t>(k - p); ++i) {
        out.x[i] = curve.x[i];
        out.y[i] = curve.y[i];
        out.w[i] = curve.w[i];
    }
    for (std::size_t i = static_cast<std::size_t>(k - p + 1);
         i <= static_cast<std::size_t>(k); ++i) {
        blend(i, curve.x, &out.x);
        blend(i, curve.y, &out.y);
        blend(i, curve.w, &out.w);
    }
    for (std::size_t i = static_cast<std::size_t>(k + 1);
         i <= static_cast<std::size_t>(n + 1); ++i) {
        out.x[i] = curve.x[i - 1];
        out.y[i] = curve.y[i - 1];
        out.w[i] = curve.w[i - 1];
    }
    return out;
}

// The Bezier control points of the span that contains t: both ends are
// raised to multiplicity p by repeated knot insertion.
BsplineCurve bezierSegment(const BsplineCurve& curve, int p,
                           const Rational& t) {
    const int n = static_cast<int>(curve.x.size()) - 1;
    const int span = bsplineSpan(curve.knots, p, n, t);
    const Rational left = curve.knots[static_cast<std::size_t>(span)];
    const Rational right = curve.knots[static_cast<std::size_t>(span + 1)];
    BsplineCurve work = curve;
    for (int end = 0; end < 2; ++end) {
        const Rational u = end == 0 ? left : right;
        int multiplicity = 0;
        for (const Rational& knot : work.knots)
            if (knot == u) ++multiplicity;
        for (int m = multiplicity; m < p; ++m) work = insertKnot(work, p, u);
    }
    const Rational middle = (left + right) / Rational(2);
    const int index =
        bsplineSpan(work.knots, p, static_cast<int>(work.x.size()) - 1, middle);
    BsplineCurve out;
    for (int i = 0; i <= p; ++i) {
        const std::size_t at = static_cast<std::size_t>(index - p + i);
        out.x.push_back(work.x[at]);
        out.y.push_back(work.y[at]);
        out.w.push_back(work.w[at]);
    }
    return out;
}

BsplineCurve elevateBezier(const BsplineCurve& segment, int p) {
    BsplineCurve out;
    for (int i = 0; i <= p + 1; ++i) {
        const Rational weight = Rational(i, p + 1);
        Ex x = Num(0), y = Num(0), w = Num(0);
        if (i > 0) {
            x = Add({x, Mul(Num(weight),
                           segment.x[static_cast<std::size_t>(i - 1)])});
            y = Add({y, Mul(Num(weight),
                           segment.y[static_cast<std::size_t>(i - 1)])});
            w = Add({w, Mul(Num(weight),
                           segment.w[static_cast<std::size_t>(i - 1)])});
        }
        if (i <= p) {
            const Rational keep = Rational(1) - weight;
            x = Add({x, Mul(Num(keep),
                           segment.x[static_cast<std::size_t>(i)])});
            y = Add({y, Mul(Num(keep),
                           segment.y[static_cast<std::size_t>(i)])});
            w = Add({w, Mul(Num(keep),
                           segment.w[static_cast<std::size_t>(i)])});
        }
        out.x.push_back(simplifyStrong(x));
        out.y.push_back(simplifyStrong(y));
        out.w.push_back(simplifyStrong(w));
    }
    return out;
}

Ex bezierCoordinate(const std::vector<Ex>& control, int p,
                    const Rational& s) {
    Ex value = Num(0);
    for (int i = 0; i <= p; ++i) {
        Rational coefficient(binomial(p, i));
        Rational power(1);
        for (int j = 0; j < i; ++j) power = power * s;
        coefficient = coefficient * power;
        Rational other(1);
        for (int j = 0; j < p - i; ++j) other = other * (Rational(1) - s);
        coefficient = coefficient * other;
        value = Add({value, Mul(Num(coefficient),
                                control[static_cast<std::size_t>(i)])});
    }
    return simplifyStrong(value);
}

std::string controlText(const BsplineCurve& curve) {
    std::string out;
    for (std::size_t i = 0; i < curve.x.size(); ++i) {
        if (i) out += ", ";
        const Ex inverse = Pow(curve.w[i], Num(-1));
        out += geom::point2Text(simplifyStrong(Mul(curve.x[i], inverse)),
                                simplifyStrong(Mul(curve.y[i], inverse)));
    }
    return out;
}

std::string weightText(const BsplineCurve& curve) {
    std::string out;
    for (std::size_t i = 0; i < curve.w.size(); ++i) {
        if (i) out += ", ";
        out += toPlain(curve.w[i]);
    }
    return out;
}

// Samples every basis function on a fixed grid so the app can draw them.
void addBasisSamples(Result& r, const BsplineCurve& curve, int p) {
    const int n = static_cast<int>(curve.x.size()) - 1;
    const Rational start = curve.knots[static_cast<std::size_t>(p)];
    const Rational end = curve.knots[static_cast<std::size_t>(n + 1)];
    const Rational width = end - start;
    std::string gridText;
    for (int j = 0; j <= 20; ++j) {
        if (j) gridText += ", ";
        gridText += geom::decimalText(
            (start + width * Rational(j, 20)).toDouble(), 6);
    }
    r.functions.push_back("basis_grid = " + gridText);
    for (int i = 0; i <= n; ++i) {
        std::string values;
        for (int j = 0; j <= 20; ++j) {
            if (j) values += ", ";
            const Rational t = start + width * Rational(j, 20);
            values += geom::decimalText(
                bsplineBasis(curve.knots, p, i, t).toDouble(), 6);
        }
        r.functions.push_back("basis_" + std::to_string(i) + " = " + values);
    }
}

Result geomBsplineTopic(const TopicRequest& req,
                        const std::vector<Vec2>& points) {
    Result r;
    geom::baseId(r, req.topic, "t");
    const int n = static_cast<int>(points.size()) - 1;

    int p = std::min(3, n);
    if (req.strs.count("degree") || req.nums.count("degree")) {
        const std::string text = bsplineTrim(req.text("degree", ""));
        const Ex parsed = text.empty() ? nullptr : simplify(parseExpr(text));
        if (!parsed || !parsed->isNum() || !parsed->num.isInt() ||
            parsed->num.n < 1 || parsed->num.n > 10) {
            geom::failCode(r, "geom_bad_data",
                           "the degree must be an integer from 1 to 10");
            return r;
        }
        p = static_cast<int>(parsed->num.n);
    }
    if (p > n) {
        geom::failCode(r, "geom_bad_data",
                       "the degree exceeds the number of control points minus "
                       "one");
        return r;
    }

    std::vector<Rational> knots;
    if (req.strs.count("knots") || req.nums.count("knots")) {
        const std::string raw = bsplineTrim(req.listText("knots", ""));
        if (raw.empty()) {
            geom::failCode(r, "geom_bad_data", "the knot vector is empty");
            return r;
        }
        knots = parseRationalNumbers(raw, "knots");
        if (static_cast<int>(knots.size()) != n + p + 2) {
            geom::failCode(r, "geom_bad_data",
                           "a degree p curve with n + 1 control points needs "
                           "n + p + 2 knots");
            return r;
        }
        for (std::size_t i = 1; i < knots.size(); ++i) {
            if (knots[i] < knots[i - 1]) {
                geom::failCode(r, "geom_bad_data",
                               "the knot vector must be non-decreasing");
                return r;
            }
        }
        for (std::size_t i = 0; i < knots.size();) {
            std::size_t j = i;
            while (j + 1 < knots.size() && knots[j + 1] == knots[i]) ++j;
            if (j - i + 1 > static_cast<std::size_t>(p) + 1) {
                geom::failCode(r, "geom_bad_data",
                               "a knot repeats more than p + 1 times");
                return r;
            }
            i = j + 1;
        }
        if (!(knots[static_cast<std::size_t>(p)] <
              knots[static_cast<std::size_t>(n + 1)])) {
            geom::failCode(r, "geom_bad_data", "the knot domain is empty");
            return r;
        }
    } else {
        knots = clampedKnots(n, p);
    }

    const bool nurbs = req.strs.count("weights") || req.nums.count("weights");
    std::vector<Rational> weights(static_cast<std::size_t>(n) + 1, Rational(1));
    if (nurbs) {
        const std::string raw = bsplineTrim(req.listText("weights", ""));
        if (raw.empty()) {
            geom::failCode(r, "geom_bad_data", "the weight list is empty");
            return r;
        }
        weights = parseRationalNumbers(raw, "weights");
        if (static_cast<int>(weights.size()) != n + 1) {
            geom::failCode(r, "geom_bad_data",
                           "the weight list needs one entry per control point");
            return r;
        }
        for (const Rational& weight : weights) {
            if (!(Rational(0) < weight)) {
                geom::failCode(r, "geom_bad_data",
                               "the weights must be positive");
                return r;
            }
        }
    }

    const Rational start = knots[static_cast<std::size_t>(p)];
    const Rational end = knots[static_cast<std::size_t>(n + 1)];
    const std::string tText = bsplineTrim(req.text("t", ""));
    Rational t = (start + end) / Rational(2);
    if (!tText.empty()) {
        const Ex parsed = simplify(parseExpr(tText));
        if (!parsed || !parsed->isNum()) {
            geom::failCode(r, "geom_bad_parameter", tText);
            return r;
        }
        t = parsed->num;
    }
    if (t < start || end < t) {
        geom::failCode(r, "geom_bad_parameter", toPlain(Num(t)));
        return r;
    }

    BsplineCurve curve;
    curve.knots = knots;
    for (int i = 0; i <= n; ++i) {
        const Rational weight = weights[static_cast<std::size_t>(i)];
        curve.x.push_back(Mul(Num(weight), points[static_cast<std::size_t>(i)].x));
        curve.y.push_back(Mul(Num(weight), points[static_cast<std::size_t>(i)].y));
        curve.w.push_back(Num(weight));
    }

    geom::addStep(r, "step.title.geom_bspline_definition",
                  Sym("C(t) = sum_i N_{i,p}(t) P_i"),
                  "step.note.geom_bspline_definition");

    const std::array<Ex, 3> homogeneous = bsplineHomogeneous(curve, p, t);
    const Vec2 point = bsplinePoint(homogeneous);
    const std::vector<Ex> dx = bsplineDerivativeControl(curve.x, knots, p);
    const std::vector<Ex> dy = bsplineDerivativeControl(curve.y, knots, p);
    const std::vector<Ex> dw = bsplineDerivativeControl(curve.w, knots, p);
    const std::vector<Rational> derivativeKnots = innerKnots(knots);
    const int derivativeN = n - 1;
    const std::array<Ex, 3> derivativeHomogeneous = {
        deBoorCoordinate(dx, derivativeKnots, p - 1, derivativeN, t),
        deBoorCoordinate(dy, derivativeKnots, p - 1, derivativeN, t),
        deBoorCoordinate(dw, derivativeKnots, p - 1, derivativeN, t)};
    const Ex w = homogeneous[2];
    const Ex wPrime = derivativeHomogeneous[2];
    const Ex inverseW2 = Pow(Mul(w, w), Num(-1));
    const Vec2 derivative = {
        simplifyStrong(Mul(
            Add({Mul(derivativeHomogeneous[0], w),
                 Mul(Num(-1), Mul(homogeneous[0], wPrime))}),
            inverseW2)),
        simplifyStrong(Mul(
            Add({Mul(derivativeHomogeneous[1], w),
                 Mul(Num(-1), Mul(homogeneous[1], wPrime))}),
            inverseW2))};

    Vec2 second{Num(0), Num(0)};
    if (p >= 2) {
        const std::vector<Ex> ddx =
            bsplineDerivativeControl(dx, derivativeKnots, p - 1);
        const std::vector<Ex> ddy =
            bsplineDerivativeControl(dy, derivativeKnots, p - 1);
        const std::vector<Ex> ddw =
            bsplineDerivativeControl(dw, derivativeKnots, p - 1);
        const std::vector<Rational> secondKnots = innerKnots(derivativeKnots);
        const int secondN = n - 2;
        const std::array<Ex, 3> secondHomogeneous = {
            deBoorCoordinate(ddx, secondKnots, p - 2, secondN, t),
            deBoorCoordinate(ddy, secondKnots, p - 2, secondN, t),
            deBoorCoordinate(ddw, secondKnots, p - 2, secondN, t)};
        const Ex wSecond = secondHomogeneous[2];
        const Ex inverseW3 = Pow(Mul(w, Mul(w, w)), Num(-1));
        auto quotient = [&](const Ex& a, const Ex& aPrime, const Ex& aSecond,
                            const Ex& b, const Ex& bPrime,
                            const Ex& bSecond) {
            const Ex first = Mul(Add({Mul(aSecond, b),
                                      Mul(Num(-1), Mul(a, bSecond))}),
                                 inverseW2);
            const Ex secondTerm =
                Mul(Num(2),
                    Mul(bPrime,
                        Mul(Add({Mul(aPrime, b),
                                 Mul(Num(-1), Mul(a, bPrime))}),
                            inverseW3)));
            return simplifyStrong(Add({first, Mul(Num(-1), secondTerm)}));
        };
        second = {quotient(homogeneous[0], derivativeHomogeneous[0],
                           secondHomogeneous[0], w, wPrime, wSecond),
                  quotient(homogeneous[1], derivativeHomogeneous[1],
                           secondHomogeneous[1], w, wPrime, wSecond)};
    }
    bool curvatureOk = true;
    const Ex curvature = signedCurvature(derivative, second, &curvatureOk);
    if (!curvatureOk)
        r.warnings.push_back("warning.geom_bezier_curvature_undefined");

    // Basis values at t, and the partition + basis-expansion identities.
    Rational basisTotal(0);
    Ex basisX = Num(0), basisY = Num(0), basisW = Num(0);
    std::string basisText;
    for (int i = 0; i <= n; ++i) {
        const Rational value = bsplineBasis(knots, p, i, t);
        basisTotal = basisTotal + value;
        basisX = Add({basisX, Mul(Num(value), curve.x[static_cast<std::size_t>(i)])});
        basisY = Add({basisY, Mul(Num(value), curve.y[static_cast<std::size_t>(i)])});
        basisW = Add({basisW, Mul(Num(value), curve.w[static_cast<std::size_t>(i)])});
        if (i) basisText += ", ";
        basisText += toPlain(Num(value));
    }
    addCheck(r, "check.geom_bspline_partition",
                   basisTotal == Rational(1), "", "",
                   "sum_i N_i(t) = 1");
    addCheck(
        r, "check.geom_bspline_basis",
        geom::isZeroEx(Add({basisX, Mul(Num(-1), homogeneous[0])})) &&
            geom::isZeroEx(Add({basisY, Mul(Num(-1), homogeneous[1])})) &&
            geom::isZeroEx(Add({basisW, Mul(Num(-1), homogeneous[2])})),
        "", "", "the basis expansion equals the de Boor evaluation");

    bool inserted = false;
    Rational insertedKnot(0);
    BsplineCurve insertedCurve;
    if (req.strs.count("insert") || req.nums.count("insert")) {
        const std::string raw = bsplineTrim(req.text("insert", ""));
        const Ex parsed = raw.empty() ? nullptr : simplify(parseExpr(raw));
        if (!parsed || !parsed->isNum()) {
            geom::failCode(r, "geom_bad_data",
                           "the inserted knot must be rational");
            return r;
        }
        insertedKnot = parsed->num;
        if (insertedKnot < start || end < insertedKnot) {
            geom::failCode(r, "geom_bad_parameter", toPlain(Num(insertedKnot)));
            return r;
        }
        int multiplicity = 0;
        for (const Rational& knot : knots)
            if (knot == insertedKnot) ++multiplicity;
        if (multiplicity >= p + 1) {
            geom::failCode(r, "geom_bad_data",
                           "the knot already has multiplicity p + 1");
            return r;
        }
        insertedCurve = insertKnot(curve, p, insertedKnot);
        inserted = true;
    }

    const int span = bsplineSpan(knots, p, n, t);
    const Rational left = knots[static_cast<std::size_t>(span)];
    const Rational right = knots[static_cast<std::size_t>(span + 1)];
    const Rational local = (t - left) / (right - left);
    const BsplineCurve segment = bezierSegment(curve, p, t);
    const BsplineCurve elevated = elevateBezier(segment, p);
    auto segmentAt = [&](const BsplineCurve& bezier, int degree) {
        return std::array<Ex, 3>{
            bezierCoordinate(bezier.x, degree, local),
            bezierCoordinate(bezier.y, degree, local),
            bezierCoordinate(bezier.w, degree, local)};
    };
    const std::array<Ex, 3> segmentValue = segmentAt(segment, p);
    const std::array<Ex, 3> elevatedValue = segmentAt(elevated, p + 1);
    auto samePoint = [](const std::array<Ex, 3>& a,
                        const std::array<Ex, 3>& b) {
        for (int i = 0; i < 3; ++i)
            if (!geom::isZeroEx(Add({a[static_cast<std::size_t>(i)],
                                     Mul(Num(-1), b[static_cast<std::size_t>(i)])})))
                return false;
        return true;
    };
    addCheck(r, "check.geom_bspline_elevation",
                   samePoint(segmentValue, homogeneous) &&
                       samePoint(elevatedValue, homogeneous),
                   "", "",
                   "the Bezier segment and its degree elevation both reproduce "
                   "C(t)");

    r.solution = Sym("C(" + toPlain(Num(t)) + ") = " +
                     geom::point2Text(point.x, point.y));
    r.functions.push_back("degree = " + std::to_string(p));
    r.functions.push_back("domain = [" + rationalToString(start) + ", " +
                          rationalToString(end) + "]");
    r.functions.push_back("knots = " + rationalListText(knots));
    r.functions.push_back("control = " + controlText(curve));
    if (nurbs) r.functions.push_back("weights = " + weightText(curve));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back("derivative = " +
                          geom::point2Text(derivative.x, derivative.y));
    r.functions.push_back("second_derivative = " +
                          geom::point2Text(second.x, second.y));
    r.functions.push_back(
        "curvature = " +
        (curvatureOk ? toPlain(curvature) : std::string("undefined")));
    r.functions.push_back("basis = " + basisText);
    addBasisSamples(r, curve, p);
    if (inserted) {
        geom::addStep(r, "step.title.geom_bspline_knot_insertion",
                      Sym("insert " + rationalToString(insertedKnot) +
                          " once"),
                      "step.note.geom_bspline_knot_insertion");
        addCheck(
            r, "check.geom_bspline_insertion",
            [&] {
                const Rational probes[3] = {start, (start + end) / Rational(2),
                                            end};
                for (const Rational& probe : probes) {
                    const std::array<Ex, 3> before =
                        bsplineHomogeneous(curve, p, probe);
                    const std::array<Ex, 3> after =
                        bsplineHomogeneous(insertedCurve, p, probe);
                    if (!samePoint(before, after)) return false;
                }
                return true;
            }(),
            "", "", "the inserted curve is the same curve");
        r.functions.push_back("inserted_knots = " +
                              rationalListText(insertedCurve.knots));
        r.functions.push_back("inserted_control = " +
                              controlText(insertedCurve));
    }
    geom::addStep(r, "step.title.geom_bspline_elevation",
                  Sym("degree " + std::to_string(p) + " -> " +
                      std::to_string(p + 1)),
                  "step.note.geom_bspline_elevation");
    r.functions.push_back("segment_control = " + controlText(segment));
    r.functions.push_back("elevated_control = " + controlText(elevated));
    if (nurbs)
        r.functions.push_back("elevated_weights = " + weightText(elevated));
    return r;
}

Result geomBezierSplineTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "t");
    const std::vector<Vec2> points =
        parsePoints(req.listText("points", "0,0; 1,2; 2,2; 3,0"), "points");
    if (points.size() < 2 || points.size() > 20) {
        geom::failCode(r, "geom_bad_data",
                       "a Bezier curve needs between 2 and 20 control points");
        return r;
    }
    // A degree, knot vector or weight list selects the general B-spline /
    // NURBS branch; without them the Bezier answer is unchanged.
    if (req.strs.count("degree") || req.nums.count("degree") ||
        req.strs.count("knots") || req.strs.count("weights"))
        return geomBsplineTopic(req, points);
    const Ex t = geom::parseCoord(req, "t", "1/2");
    bool okT = false;
    const double td = geom::realValue(t, &okT);
    if (!okT || !std::isfinite(td) || td < -1e-12 || td > 1.0 + 1e-12) {
        geom::failCode(r, "geom_bad_parameter", toPlain(t));
        return r;
    }
    const int n = static_cast<int>(points.size()) - 1;

    geom::addStep(r, "step.title.geom_bezier_bernstein",
                  Sym("B(t) = sum_i C(n,i) t^i (1-t)^{n-i} P_i"),
                  "step.note.geom_bezier_bernstein");
    geom::addStep(r, "step.title.geom_bezier_subdivision",
                  Sym("de Casteljau at t"),
                  "step.note.geom_bezier_subdivision");

    const Vec2 point = bezierPoint(points, t);
    const Vec2 derivative = bezierDerivative(points, t);
    const Vec2 second = bezierSecondDerivative(points, t);
    const Vec2 startDerivative = bezierDerivative(points, Num(0));
    const Vec2 startSecond = bezierSecondDerivative(points, Num(0));
    const Vec2 endDerivative = bezierDerivative(points, Num(1));
    const Vec2 endSecond = bezierSecondDerivative(points, Num(1));
    bool curvatureOk = true, startCurvatureOk = true, endCurvatureOk = true;
    const Ex curvature = signedCurvature(derivative, second, &curvatureOk);
    const Ex startCurvature =
        signedCurvature(startDerivative, startSecond, &startCurvatureOk);
    const Ex endCurvature =
        signedCurvature(endDerivative, endSecond, &endCurvatureOk);
    const auto split = deCasteljauSplit(points, t);
    const Vec2 atZero = bezierPoint(points, Num(0));
    const Vec2 atOne = bezierPoint(points, Num(1));

    // The polynomial derivative must agree with the difference form.
    Ex curvePoly = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePoly = Add({curvePoly, Mul(b, points[static_cast<size_t>(i)].x)});
    }
    Ex curvePolyY = Num(0);
    for (int i = 0; i <= n; ++i) {
        const Ex b = bernstein(n, i, Sym("t"));
        curvePolyY = Add({curvePolyY, Mul(b, points[static_cast<size_t>(i)].y)});
    }
    const Ex dxPoly = substituteMany(diff(curvePoly, "t"), {{"t", t}});
    const Ex dyPoly = substituteMany(diff(curvePolyY, "t"), {{"t", t}});

    std::string leftText, rightText;
    auto polygonText = [](const std::vector<Vec2>& v) {
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) out += ", ";
            out += geom::point2Text(v[i].x, v[i].y);
        }
        return out;
    };
    leftText = polygonText(split.first);
    rightText = polygonText(split.second);

    bool lengthOk = true;
    const double length = bezierLength(points, &lengthOk);
    const Vec2 first = points.front(), last = points.back();
    bool chordOk = false;
    const double chord = std::hypot(
        geom::realValue(Add({last.x, Mul(Num(-1), first.x)}), &chordOk),
        geom::realValue(Add({last.y, Mul(Num(-1), first.y)}), &chordOk));
    double polygon = 0.0;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        bool ok = false;
        const double dx = geom::realValue(
            Add({points[i + 1].x, Mul(Num(-1), points[i].x)}), &ok);
        const double dy = geom::realValue(
            Add({points[i + 1].y, Mul(Num(-1), points[i].y)}), &ok);
        if (!ok) {
            polygon = NAN;
            break;
        }
        polygon += std::hypot(dx, dy);
    }

    r.solution = Sym("B(" + toPlain(t) + ") = " +
                     geom::point2Text(point.x, point.y));
    r.functions.push_back("degree = " + std::to_string(n));
    r.functions.push_back("control = " + polygonText(points));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back(
        "derivative = " + geom::point2Text(derivative.x, derivative.y));
    r.functions.push_back(
        "second_derivative = " + geom::point2Text(second.x, second.y));
    r.functions.push_back(
        "curvature = " + (curvatureOk ? toPlain(curvature)
                                      : std::string("undefined")));
    r.functions.push_back(
        "curvature_start = " + (startCurvatureOk ? toPlain(startCurvature)
                                                 : std::string("undefined")));
    r.functions.push_back(
        "curvature_end = " + (endCurvatureOk ? toPlain(endCurvature)
                                             : std::string("undefined")));
    if (!curvatureOk || !startCurvatureOk || !endCurvatureOk)
        r.warnings.push_back("warning.geom_bezier_curvature_undefined");
    r.functions.push_back("left_control = " + leftText);
    r.functions.push_back("right_control = " + rightText);
    r.functions.push_back("start = " + geom::point2Text(atZero.x, atZero.y));
    r.functions.push_back("end = " + geom::point2Text(atOne.x, atOne.y));
    if (lengthOk) {
        r.functions.push_back("arc_length ~ " + geom::decimalText(length, 6));
        r.functions.push_back("chord ~ " + geom::decimalText(chord, 6));
        r.functions.push_back("control_polygon ~ " +
                              geom::decimalText(polygon, 6));
        r.closedForm = false;
        r.warnings.push_back("warning.geom_bezier_numeric_length");
    } else {
        r.warnings.push_back("warning.geom_bezier_length_unavailable");
    }

    addCheck(r, "check.geom_bezier_endpoints",
             geom::isZeroEx(Add({atZero.x, Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({atZero.y, Mul(Num(-1), first.y)})) &&
                 geom::isZeroEx(Add({atOne.x, Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({atOne.y, Mul(Num(-1), last.y)})),
             "", "", "B(0) = P_0 and B(1) = P_n");
    Ex basisSum = Num(0);
    for (int i = 0; i <= n; ++i) basisSum = Add({basisSum, bernstein(n, i, t)});
    addCheck(r, "check.geom_bezier_partition",
             geom::isZeroEx(Add({basisSum, Num(-1)})), "", "",
             "sum_i B_i(t) = 1");
    addCheck(r, "check.geom_bezier_derivative",
             geom::isZeroEx(Add({derivative.x, Mul(Num(-1), dxPoly)})) &&
                 geom::isZeroEx(Add({derivative.y, Mul(Num(-1), dyPoly)})),
             "", "", "the difference form matches dB/dt");
    addCheck(r, "check.geom_bezier_subdivision",
             geom::isZeroEx(Add({split.first.back().x,
                                 Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.first.back().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.second.front().x,
                                     Mul(Num(-1), point.x)})) &&
                 geom::isZeroEx(Add({split.second.front().y,
                                     Mul(Num(-1), point.y)})) &&
                 geom::isZeroEx(Add({split.first.front().x,
                                     Mul(Num(-1), first.x)})) &&
                 geom::isZeroEx(Add({split.second.back().x,
                                     Mul(Num(-1), last.x)})) &&
                 geom::isZeroEx(Add({split.second.back().y,
                                     Mul(Num(-1), last.y)})),
             "", "", "the two control polygons meet at B(t)");
    auto curvatureIdentity = [](const Ex& k, const Vec2& d, const Vec2& dd,
                                bool ok) {
        if (!ok) return true;
        const Ex speed2 = simplifyStrong(Add({geom::sq(d.x), geom::sq(d.y)}));
        const Ex numerator = simplifyStrong(
            Add({Mul(d.x, dd.y), Mul(Num(-1), Mul(d.y, dd.x))}));
        return geom::isZeroEx(Add(
            {Mul(k, Mul(Sqrt(speed2), speed2)), Mul(Num(-1), numerator)}));
    };
    addCheck(r, "check.geom_bezier_curvature",
             curvatureIdentity(curvature, derivative, second, curvatureOk) &&
                 curvatureIdentity(startCurvature, startDerivative, startSecond,
                                   startCurvatureOk) &&
                 curvatureIdentity(endCurvature, endDerivative, endSecond,
                                   endCurvatureOk),
             "", "", "kappa |B'|^3 = x' y'' - y' x''");
    if (lengthOk && std::isfinite(chord) && std::isfinite(polygon)) {
        addCheck(r, "check.geom_bezier_length",
                 length >= chord - 1e-7 && length <= polygon + 1e-7, "", "",
                 "chord <= length <= control polygon");
    }
    // A clamped Bezier is the degree-n B-spline with a single span; sampling
    // its basis gives the app the same figure as the general branch.
    BsplineCurve legacyCurve;
    legacyCurve.knots = clampedKnots(n, n);
    for (const Vec2& control : points) {
        legacyCurve.x.push_back(control.x);
        legacyCurve.y.push_back(control.y);
        legacyCurve.w.push_back(Num(1));
    }
    addBasisSamples(r, legacyCurve, n);
    return r;
}


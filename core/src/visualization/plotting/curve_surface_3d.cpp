// Infinit Lab — parametric 3D curves and surfaces.
// SPDX-License-Identifier: Apache-2.0
#include "visualization/plotting/graph.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace ode {
namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// Parses one coordinate expression, rejects any symbol outside the declared
// variables (plus the constants the evaluator understands) and compiles it to
// RPN once.  A syntax error is reported like any other unsupported form.
bool compileCoordinate(const std::string& text, const std::string& indep,
                       const std::vector<std::string>& allowed, RealProgram* program,
                       std::string* error) {
    if (text.empty()) {
        *error = "plot.unsupported_form";
        return false;
    }
    try {
        const Ex f = parseODEExpr(text, indep, nullptr, allowed);
        std::vector<std::string> symbols;
        collectSymbols(f, symbols);
        for (const auto& symbol : symbols) {
            if (std::find(allowed.begin(), allowed.end(), symbol) == allowed.end()) {
                *error = "plot.unsupported_form";
                return false;
            }
        }
        *program = compileReal(f);
    } catch (const std::exception&) {
        *error = "plot.unsupported_form";
        return false;
    }
    if (!program->ok) {
        *error = "plot.unsupported_form";
        return false;
    }
    return true;
}

int slotOf(const RealProgram& program, const std::string& name) {
    const auto it = program.vars.find(name);
    return it == program.vars.end() ? -1 : it->second;
}

void padAxis(double* lo, double* hi) {
    const double span = *hi - *lo;
    if (!(span > 1e-12) || !std::isfinite(span)) {
        *lo -= 0.5;
        *hi += 0.5;
    } else {
        *lo -= 0.05 * span;
        *hi += 0.05 * span;
    }
}

using Vec3 = std::array<double, 3>;

Vec3 cross3(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]};
}

bool normalize3(Vec3* v) {
    const double len = std::sqrt((*v)[0] * (*v)[0] + (*v)[1] * (*v)[1] +
                                 (*v)[2] * (*v)[2]);
    if (!(len > 1e-14) || !std::isfinite(len)) return false;
    (*v)[0] /= len;
    (*v)[1] /= len;
    (*v)[2] /= len;
    return true;
}

} // namespace

Curve3DOutput buildCurve3D(const std::string& xExpr, const std::string& yExpr,
                           const std::string& zExpr, const std::string& var,
                           double t0, double t1, int samples) {
    Curve3DOutput out;
    if (!(t0 < t1)) {
        out.error = "plot.empty_window";
        return out;
    }
    const std::string v = var.empty() ? "t" : var;
    const std::vector<std::string> allowed = {v, "e", "pi"};

    RealProgram px, py, pz;
    std::string error;
    if (!compileCoordinate(xExpr, v, allowed, &px, &error) ||
        !compileCoordinate(yExpr, v, allowed, &py, &error) ||
        !compileCoordinate(zExpr, v, allowed, &pz, &error)) {
        out.error = error;
        return out;
    }

    const int count = std::max(16, std::min(samples, 2000));
    std::vector<double> slotsX(px.vars.size(), 0.0);
    std::vector<double> slotsY(py.vars.size(), 0.0);
    std::vector<double> slotsZ(pz.vars.size(), 0.0);
    const int sx = slotOf(px, v);
    const int sy = slotOf(py, v);
    const int sz = slotOf(pz, v);

    Curve3DSeries series;
    series.role = "primary";
    series.numericOnly = true;
    series.ts.resize(count);
    series.xs.resize(count);
    series.ys.resize(count);
    series.zs.resize(count);

    double lo[3] = {std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::infinity()};
    double hi[3] = {-std::numeric_limits<double>::infinity(),
                    -std::numeric_limits<double>::infinity(),
                    -std::numeric_limits<double>::infinity()};
    int finite = 0;
    const double step = (t1 - t0) / (double)(count - 1);
    for (int i = 0; i < count; ++i) {
        const double t = i == count - 1 ? t1 : t0 + step * (double)i;
        if (sx >= 0) slotsX[(size_t)sx] = t;
        if (sy >= 0) slotsY[(size_t)sy] = t;
        if (sz >= 0) slotsZ[(size_t)sz] = t;
        double x = px.eval(slotsX.data());
        double y = py.eval(slotsY.data());
        double z = pz.eval(slotsZ.data());
        const bool ok = std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
        if (ok) {
            ++finite;
            const double values[3] = {x, y, z};
            for (int k = 0; k < 3; ++k) {
                lo[k] = std::min(lo[k], values[k]);
                hi[k] = std::max(hi[k], values[k]);
            }
        } else {
            x = y = z = kNaN;
        }
        series.ts[(size_t)i] = t;
        series.xs[(size_t)i] = x;
        series.ys[(size_t)i] = y;
        series.zs[(size_t)i] = z;
    }
    if (finite == 0) {
        out.error = "plot.empty_curve";
        return out;
    }

    padAxis(&lo[0], &hi[0]);
    padAxis(&lo[1], &hi[1]);
    padAxis(&lo[2], &hi[2]);
    out.xmin = lo[0];
    out.xmax = hi[0];
    out.ymin = lo[1];
    out.ymax = hi[1];
    out.zmin = lo[2];
    out.zmax = hi[2];
    out.curves.push_back(std::move(series));
    out.ok = true;
    return out;
}

ParamSurface3DOutput buildParamSurface3D(
    const std::string& xExpr, const std::string& yExpr, const std::string& zExpr,
    const std::string& u, const std::string& v, double u0, double u1, double v0,
    double v1, int nu, int nv, bool curvature) {
    ParamSurface3DOutput out;
    if (!(u0 < u1) || !(v0 < v1)) {
        out.error = "plot.empty_window";
        return out;
    }
    const std::string vu = u.empty() ? "u" : u;
    const std::string vv = v.empty() ? "v" : v;
    if (vu == vv) {
        out.error = "plot.unsupported_form";
        return out;
    }
    const std::vector<std::string> allowed = {vu, vv, "e", "pi"};

    RealProgram px, py, pz;
    std::string error;
    if (!compileCoordinate(xExpr, vu, allowed, &px, &error) ||
        !compileCoordinate(yExpr, vu, allowed, &py, &error) ||
        !compileCoordinate(zExpr, vu, allowed, &pz, &error)) {
        out.error = error;
        return out;
    }

    const int nU = std::max(4, std::min(nu, 96));
    const int nV = std::max(4, std::min(nv, 96));
    const int cols = nU + 1;
    const int rows = nV + 1;
    const size_t vertexCount = (size_t)cols * (size_t)rows;

    std::vector<double> slotsX(px.vars.size(), 0.0);
    std::vector<double> slotsY(py.vars.size(), 0.0);
    std::vector<double> slotsZ(pz.vars.size(), 0.0);
    const int sx = slotOf(px, vu);
    const int sy = slotOf(py, vu);
    const int sz = slotOf(pz, vu);
    const int tx = slotOf(px, vv);
    const int ty = slotOf(py, vv);
    const int tz = slotOf(pz, vv);

    std::vector<double> vertices(vertexCount * 3, kNaN);
    std::vector<double> normals(vertexCount * 3, 0.0);
    std::vector<char> finite(vertexCount, 0);

    double lo[3] = {std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::infinity()};
    double hi[3] = {-std::numeric_limits<double>::infinity(),
                    -std::numeric_limits<double>::infinity(),
                    -std::numeric_limits<double>::infinity()};

    const double du = (u1 - u0) / (double)nU;
    const double dv = (v1 - v0) / (double)nV;
    for (int j = 0; j < rows; ++j) {
        const double vVal = j == nV ? v1 : v0 + dv * (double)j;
        for (int i = 0; i < cols; ++i) {
            const double uVal = i == nU ? u1 : u0 + du * (double)i;
            if (sx >= 0) slotsX[(size_t)sx] = uVal;
            if (sy >= 0) slotsY[(size_t)sy] = uVal;
            if (sz >= 0) slotsZ[(size_t)sz] = uVal;
            if (tx >= 0) slotsX[(size_t)tx] = vVal;
            if (ty >= 0) slotsY[(size_t)ty] = vVal;
            if (tz >= 0) slotsZ[(size_t)tz] = vVal;
            const double x = px.eval(slotsX.data());
            const double y = py.eval(slotsY.data());
            const double z = pz.eval(slotsZ.data());
            const size_t index = (size_t)j * (size_t)cols + (size_t)i;
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
                continue;
            }
            finite[index] = 1;
            vertices[index * 3] = x;
            vertices[index * 3 + 1] = y;
            vertices[index * 3 + 2] = z;
            const double values[3] = {x, y, z};
            for (int k = 0; k < 3; ++k) {
                lo[k] = std::min(lo[k], values[k]);
                hi[k] = std::max(hi[k], values[k]);
            }
        }
    }

    if (curvature) {
        // Numeric K and H from central differences of the parametrization.
        // They are a presentation of the same surface, so they never claim a
        // closed form and stay NaN where a partial is undefined.
        out.gaussianCurvature.assign(vertexCount, kNaN);
        out.meanCurvature.assign(vertexCount, kNaN);
        auto evalCoord = [&](RealProgram& p, std::vector<double>& slots,
                             double uArg, double vArg) {
            const int iu = slotOf(p, vu);
            const int iv = slotOf(p, vv);
            if (iu >= 0) slots[(size_t)iu] = uArg;
            if (iv >= 0) slots[(size_t)iv] = vArg;
            return p.eval(slots.data());
        };
        auto samplePoint = [&](double uArg, double vArg, Vec3* p) -> bool {
            const double x = evalCoord(px, slotsX, uArg, vArg);
            const double y = evalCoord(py, slotsY, uArg, vArg);
            const double z = evalCoord(pz, slotsZ, uArg, vArg);
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
                return false;
            *p = {x, y, z};
            return true;
        };
        const double hu = std::max(1e-9, du * 0.5);
        const double hv = std::max(1e-9, dv * 0.5);
        for (int j = 1; j < nV; ++j) {
            const double vVal = v0 + dv * (double)j;
            for (int i = 1; i < nU; ++i) {
                const double uVal = u0 + du * (double)i;
                Vec3 p0, puPlus, pvPlus, puMinus, pvMinus, puPlusVPlus;
                if (!samplePoint(uVal, vVal, &p0) ||
                    !samplePoint(uVal + hu, vVal, &puPlus) ||
                    !samplePoint(uVal - hu, vVal, &puMinus) ||
                    !samplePoint(uVal, vVal + hv, &pvPlus) ||
                    !samplePoint(uVal, vVal - hv, &pvMinus) ||
                    !samplePoint(uVal + hu, vVal + hv, &puPlusVPlus))
                    continue;
                Vec3 puMinusVPlus, puPlusVMinus, puMinusVMinus;
                if (!samplePoint(uVal - hu, vVal + hv, &puMinusVPlus) ||
                    !samplePoint(uVal + hu, vVal - hv, &puPlusVMinus) ||
                    !samplePoint(uVal - hu, vVal - hv, &puMinusVMinus))
                    continue;
                Vec3 ru, rv, ruu, rvv, ruv;
                for (int k = 0; k < 3; ++k) {
                    ru[k] = (puPlus[k] - puMinus[k]) / (2.0 * hu);
                    rv[k] = (pvPlus[k] - pvMinus[k]) / (2.0 * hv);
                    ruu[k] =
                        (puPlus[k] - 2.0 * p0[k] + puMinus[k]) / (hu * hu);
                    rvv[k] =
                        (pvPlus[k] - 2.0 * p0[k] + pvMinus[k]) / (hv * hv);
                    ruv[k] = (puPlusVPlus[k] - puPlusVMinus[k] -
                              puMinusVPlus[k] + puMinusVMinus[k]) /
                             (4.0 * hu * hv);
                }
                const double E = ru[0] * ru[0] + ru[1] * ru[1] + ru[2] * ru[2];
                const double F = ru[0] * rv[0] + ru[1] * rv[1] + ru[2] * rv[2];
                const double G = rv[0] * rv[0] + rv[1] * rv[1] + rv[2] * rv[2];
                const double denom = E * G - F * F;
                if (!(denom > 1e-18) || !std::isfinite(denom)) continue;
                const double nx = ru[1] * rv[2] - ru[2] * rv[1];
                const double ny = ru[2] * rv[0] - ru[0] * rv[2];
                const double nz = ru[0] * rv[1] - ru[1] * rv[0];
                const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (!(len > 1e-12) || !std::isfinite(len)) continue;
                const double ux = nx / len, uy = ny / len, uz = nz / len;
                const double e = ux * ruu[0] + uy * ruu[1] + uz * ruu[2];
                const double f = ux * ruv[0] + uy * ruv[1] + uz * ruv[2];
                const double g = ux * rvv[0] + uy * rvv[1] + uz * rvv[2];
                const double K = (e * g - f * f) / denom;
                const double H = (e * G - 2.0 * f * F + g * E) / (2.0 * denom);
                if (!std::isfinite(K) || !std::isfinite(H)) continue;
                const size_t index = (size_t)j * (size_t)cols + (size_t)i;
                out.gaussianCurvature[index] = K;
                out.meanCurvature[index] = H;
            }
        }
        out.curvatureNumeric = true;
    }

    auto point = [&](int i, int j) -> Vec3 {
        const size_t index = (size_t)j * (size_t)cols + (size_t)i;
        return {vertices[index * 3], vertices[index * 3 + 1], vertices[index * 3 + 2]};
    };
    auto valid = [&](int i, int j) -> bool {
        return finite[(size_t)j * (size_t)cols + (size_t)i] != 0;
    };

    for (int j = 0; j < rows; ++j) {
        for (int i = 0; i < cols; ++i) {
            if (!valid(i, j)) continue;
            const int i0 = std::max(i - 1, 0);
            const int i1 = std::min(i + 1, nU);
            const int j0 = std::max(j - 1, 0);
            const int j1 = std::min(j + 1, nV);
            if (!valid(i0, j) || !valid(i1, j) || !valid(i, j0) || !valid(i, j1)) {
                continue;
            }
            const Vec3 a = point(i0, j);
            const Vec3 b = point(i1, j);
            const Vec3 c = point(i, j0);
            const Vec3 d = point(i, j1);
            const Vec3 duVec = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
            const Vec3 dvVec = {d[0] - c[0], d[1] - c[1], d[2] - c[2]};
            Vec3 normal = cross3(duVec, dvVec);
            if (!normalize3(&normal)) continue;
            const size_t index = ((size_t)j * (size_t)cols + (size_t)i) * 3;
            normals[index] = normal[0];
            normals[index + 1] = normal[1];
            normals[index + 2] = normal[2];
        }
    }

    // Poles and seams can leave a vertex with no usable partials.  Borrow the
    // normal from an adjacent valid vertex, growing the search over four
    // passes; a last resort keeps the shading finite.
    for (int pass = 0; pass < 4; ++pass) {
        std::vector<double> next = normals;
        std::vector<char> nextValid(finite.size(), 0);
        for (size_t k = 0; k < finite.size(); ++k) {
            if (finite[k] && (normals[k * 3] != 0 || normals[k * 3 + 1] != 0 ||
                              normals[k * 3 + 2] != 0)) {
                nextValid[k] = 1;
            }
        }
        for (int j = 0; j < rows; ++j) {
            for (int i = 0; i < cols; ++i) {
                const size_t index = (size_t)j * (size_t)cols + (size_t)i;
                if (!finite[index] || nextValid[index]) continue;
                double sum[3] = {0, 0, 0};
                int used = 0;
                const int neighbours[4][2] = {
                    {i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}};
                for (const auto& n : neighbours) {
                    if (n[0] < 0 || n[0] > nU || n[1] < 0 || n[1] > nV) continue;
                    const size_t other = (size_t)n[1] * (size_t)cols + (size_t)n[0];
                    if (!finite[other] || !nextValid[other]) continue;
                    sum[0] += next[other * 3];
                    sum[1] += next[other * 3 + 1];
                    sum[2] += next[other * 3 + 2];
                    ++used;
                }
                if (used == 0) continue;
                Vec3 borrowed = {sum[0], sum[1], sum[2]};
                if (!normalize3(&borrowed)) continue;
                next[index * 3] = borrowed[0];
                next[index * 3 + 1] = borrowed[1];
                next[index * 3 + 2] = borrowed[2];
                nextValid[index] = 1;
            }
        }
        normals.swap(next);
    }
    // A parameterisation such as the sphere collapses one whole column to a
    // pole.  The ring around it is symmetric, so averaging the neighbouring
    // column recovers the true pole normal instead of a tilted copy.
    const double extent = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], 1.0});
    const double poleTol = 1e-9 * extent;
    auto collapsedColumn = [&](int i) -> bool {
        if (!valid(i, 0)) return false;
        const Vec3 first = point(i, 0);
        for (int j = 1; j <= nV; ++j) {
            if (!valid(i, j)) return false;
            const Vec3 p = point(i, j);
            const double dx = p[0] - first[0];
            const double dy = p[1] - first[1];
            const double dz = p[2] - first[2];
            if (std::sqrt(dx * dx + dy * dy + dz * dz) > poleTol) return false;
        }
        return true;
    };
    auto averageColumnInto = [&](int source, int target) {
        Vec3 sum = {0, 0, 0};
        int used = 0;
        for (int j = 0; j <= nV; ++j) {
            if (!valid(source, j)) continue;
            const size_t k = ((size_t)j * (size_t)cols + (size_t)source) * 3;
            sum[0] += normals[k];
            sum[1] += normals[k + 1];
            sum[2] += normals[k + 2];
            ++used;
        }
        if (used == 0 || !normalize3(&sum)) return;
        for (int j = 0; j <= nV; ++j) {
            if (!valid(target, j)) continue;
            const size_t k = ((size_t)j * (size_t)cols + (size_t)target) * 3;
            normals[k] = sum[0];
            normals[k + 1] = sum[1];
            normals[k + 2] = sum[2];
        }
    };
    if (collapsedColumn(0)) averageColumnInto(1, 0);
    if (collapsedColumn(nU)) averageColumnInto(nU - 1, nU);

    // The same collapse can happen along v instead of u: a parameterisation
    // that turns one whole row into a pole has zero-area triangles there.  The
    // ring is symmetric, so average the neighbouring row.
    auto collapsedRow = [&](int j) -> bool {
        if (!valid(0, j)) return false;
        const Vec3 first = point(0, j);
        for (int i = 1; i <= nU; ++i) {
            if (!valid(i, j)) return false;
            const Vec3 p = point(i, j);
            const double dx = p[0] - first[0];
            const double dy = p[1] - first[1];
            const double dz = p[2] - first[2];
            if (std::sqrt(dx * dx + dy * dy + dz * dz) > poleTol) return false;
        }
        return true;
    };
    auto averageRowInto = [&](int source, int target) {
        Vec3 sum = {0, 0, 0};
        int used = 0;
        for (int i = 0; i <= nU; ++i) {
            if (!valid(i, source)) continue;
            const size_t k = ((size_t)source * (size_t)cols + (size_t)i) * 3;
            sum[0] += normals[k];
            sum[1] += normals[k + 1];
            sum[2] += normals[k + 2];
            ++used;
        }
        if (used == 0 || !normalize3(&sum)) return;
        for (int i = 0; i <= nU; ++i) {
            if (!valid(i, target)) continue;
            const size_t k = ((size_t)target * (size_t)cols + (size_t)i) * 3;
            normals[k] = sum[0];
            normals[k + 1] = sum[1];
            normals[k + 2] = sum[2];
        }
    };
    if (nV >= 1 && collapsedRow(0)) averageRowInto(1, 0);
    if (nV >= 1 && collapsedRow(nV)) averageRowInto(nV - 1, nV);

    for (size_t k = 0; k < finite.size(); ++k) {
        if (!finite[k]) continue;
        if (normals[k * 3] == 0 && normals[k * 3 + 1] == 0 &&
            normals[k * 3 + 2] == 0) {
            normals[k * 3 + 2] = 1;
        }
    }

    auto at = [&](int i, int j) -> int { return j * cols + i; };
    for (int j = 0; j < nV; ++j) {
        for (int i = 0; i < nU; ++i) {
            const int a = at(i, j);
            const int b = at(i + 1, j);
            const int c = at(i + 1, j + 1);
            const int d = at(i, j + 1);
            if (!finite[a] || !finite[b] || !finite[c] || !finite[d]) continue;
            out.indices.push_back(a);
            out.indices.push_back(b);
            out.indices.push_back(c);
            out.indices.push_back(a);
            out.indices.push_back(c);
            out.indices.push_back(d);
        }
    }
    if (out.indices.empty()) {
        out.error = "plot.empty_mesh";
        return out;
    }

    padAxis(&lo[0], &hi[0]);
    padAxis(&lo[1], &hi[1]);
    padAxis(&lo[2], &hi[2]);
    out.xmin = lo[0];
    out.xmax = hi[0];
    out.ymin = lo[1];
    out.ymax = hi[1];
    out.zmin = lo[2];
    out.zmax = hi[2];
    out.nu = nU;
    out.nv = nV;

    auto closedIn = [&](bool alongU) -> bool {
        const double scale = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], 1.0});
        const double tol = 1e-7 * scale;
        const int fixed = alongU ? nV : nU;
        for (int k = 0; k <= fixed; ++k) {
            const int i0 = alongU ? 0 : k;
            const int j0 = alongU ? k : 0;
            const int i1 = alongU ? nU : k;
            const int j1 = alongU ? k : nV;
            if (!valid(i0, j0) || !valid(i1, j1)) return false;
            const Vec3 p = point(i0, j0);
            const Vec3 q = point(i1, j1);
            const double dx = p[0] - q[0];
            const double dy = p[1] - q[1];
            const double dz = p[2] - q[2];
            if (std::sqrt(dx * dx + dy * dy + dz * dz) > tol) return false;
        }
        return true;
    };
    out.uClosed = closedIn(true);
    out.vClosed = closedIn(false);
    out.vertices = std::move(vertices);
    out.normals = std::move(normals);
    out.ok = true;
    return out;
}

} // namespace ode

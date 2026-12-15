// Infinit Lab — implicit 3D surfaces by marching tetrahedra.
// SPDX-License-Identifier: Apache-2.0
#include "visualization/plotting/graph.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <utility>
#include <vector>

namespace ode {
namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct Corner {
    long long id = 0;
    double x = 0;
    double y = 0;
    double z = 0;
    double value = 0;
    bool valid = false;
};

double dot3(const std::array<double, 3>& a, const std::array<double, 3>& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

std::array<double, 3> cross3(const std::array<double, 3>& a,
                             const std::array<double, 3>& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0]};
}

bool normalize3(std::array<double, 3>& v) {
    const double len = std::sqrt(dot3(v, v));
    if (!(len > 1e-14) || !std::isfinite(len)) return false;
    v[0] /= len;
    v[1] /= len;
    v[2] /= len;
    return true;
}

// The six tetrahedra around the body diagonal 000-111.  Each entry names the
// four cube corners (bit 0 = x, bit 1 = y, bit 2 = z).
constexpr int kTetrahedra[6][4] = {
    {0, 1, 3, 7}, {0, 3, 2, 7}, {0, 2, 6, 7},
    {0, 6, 4, 7}, {0, 4, 5, 7}, {0, 5, 1, 7},
};

} // namespace

Implicit3DMeshOutput buildImplicit3DMesh(const std::string& input, const std::string& x,
                                         const std::string& y, const std::string& z,
                                         double xmin, double xmax, double ymin, double ymax,
                                         double zmin, double zmax, int resolution,
                                         int maxTriangles) {
    Implicit3DMeshOutput out;
    try {
        if (!(xmin < xmax) || !(ymin < ymax) || !(zmin < zmax)) {
            out.error = "plot.empty_window";
            return out;
        }
        const std::string vx = x.empty() ? "x" : x;
        const std::string vy = y.empty() ? "y" : y;
        const std::string vz = z.empty() ? "z" : z;
        if (vx == vy || vx == vz || vy == vz) {
            out.error = "plot.unsupported_form";
            return out;
        }

        const Ex f = parseODEExpr(input, vx, nullptr, {vx, vy, vz, "e", "pi"});
        std::vector<std::string> symbols;
        collectSymbols(f, symbols);
        for (const auto& symbol : symbols) {
            if (symbol != vx && symbol != vy && symbol != vz && symbol != "e" &&
                symbol != "pi") {
                out.error = "plot.unsupported_form";
                return out;
            }
        }
        const RealProgram program = compileReal(f);
        if (!program.ok) {
            out.error = "plot.unsupported_form";
            return out;
        }
        auto slot = [&](const std::string& name) {
            const auto it = program.vars.find(name);
            return it == program.vars.end() ? -1 : it->second;
        };
        const int sx = slot(vx), sy = slot(vy), sz = slot(vz);

        const int n = std::max(8, std::min(resolution, 48));
        const int nodes = n + 1;
        const int cap = std::max(500, std::min(maxTriangles, 24000));
        out.xmin = xmin;
        out.xmax = xmax;
        out.ymin = ymin;
        out.ymax = ymax;
        out.zmin = zmin;
        out.zmax = zmax;
        out.nx = n;
        out.ny = n;
        out.nz = n;

        const double dx = (xmax - xmin) / (double)n;
        const double dy = (ymax - ymin) / (double)n;
        const double dz = (zmax - zmin) / (double)n;

        std::vector<double> values((size_t)nodes * nodes * nodes, kNaN);
        std::vector<double> slots(program.vars.size(), 0.0);
        auto evalAt = [&](double px, double py, double pz, bool* ok) -> double {
            if (sx >= 0) slots[(size_t)sx] = px;
            if (sy >= 0) slots[(size_t)sy] = py;
            if (sz >= 0) slots[(size_t)sz] = pz;
            const double v = program.eval(slots.data());
            const bool finite = std::isfinite(v);
            if (ok) *ok = finite;
            return finite ? v : kNaN;
        };
        auto gridId = [&](int i, int j, int k) -> long long {
            return (long long)i + (long long)nodes * ((long long)j + (long long)nodes * k);
        };
        auto coord = [&](int i, int j, int k) -> std::array<double, 3> {
            return {xmin + dx * (double)i, ymin + dy * (double)j, zmin + dz * (double)k};
        };

        for (int k = 0; k < nodes; ++k) {
            const double pz = zmin + dz * (double)k;
            for (int j = 0; j < nodes; ++j) {
                const double py = ymin + dy * (double)j;
                for (int i = 0; i < nodes; ++i) {
                    bool ok = false;
                    const double px = xmin + dx * (double)i;
                    const double v = evalAt(px, py, pz, &ok);
                    if (ok) values[(size_t)gridId(i, j, k)] = v;
                }
            }
        }

        std::vector<std::array<double, 3>> vertices;
        std::vector<std::array<double, 3>> normalSum;
        std::vector<std::array<double, 3>> normalFallback;
        std::map<std::pair<long long, long long>, int> edgeVertex;
        std::vector<int> indices;
        bool capped = false;
        bool full = false;

        auto vertexFor = [&](const Corner& a, const Corner& b) -> int {
            const long long lo = std::min(a.id, b.id);
            const long long hi = std::max(a.id, b.id);
            const auto key = std::make_pair(lo, hi);
            const auto found = edgeVertex.find(key);
            if (found != edgeVertex.end()) return found->second;
            const double denom = a.value - b.value;
            double t = std::fabs(denom) > 1e-15 ? a.value / denom : 0.5;
            t = std::max(0.0, std::min(1.0, t));
            const std::array<double, 3> p = {
                a.x + t * (b.x - a.x),
                a.y + t * (b.y - a.y),
                a.z + t * (b.z - a.z),
            };
            const int index = (int)vertices.size();
            vertices.push_back(p);
            normalSum.push_back({0, 0, 0});
            normalFallback.push_back({0, 0, 1});
            edgeVertex.emplace(key, index);
            return index;
        };

        auto addTriangle = [&](int ia, int ib, int ic,
                               const std::array<double, 3>& insideCentre,
                               const std::array<double, 3>& centre) {
            if (full || (int)(indices.size() / 3) >= cap) {
                capped = true;
                full = true;
                return;
            }
            const auto& pa = vertices[(size_t)ia];
            const auto& pb = vertices[(size_t)ib];
            const auto& pc = vertices[(size_t)ic];
            std::array<double, 3> ab = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
            std::array<double, 3> ac = {pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]};
            std::array<double, 3> normal = cross3(ab, ac);
            if (!normalize3(normal)) return;

            std::array<double, 3> gradient = {0, 0, 0};
            bool haveGradient = false;
            const double h = 0.25 * std::min({std::fabs(dx), std::fabs(dy), std::fabs(dz)});
            if (h > 0) {
                // Each evalAt writes its own success flag: passing one flag to
                // both calls in a single expression left the read unsequenced.
                bool okx1 = true, okx2 = true;
                bool oky1 = true, oky2 = true;
                bool okz1 = true, okz2 = true;
                const double gx = (evalAt(centre[0] + h, centre[1], centre[2], &okx1) -
                                   evalAt(centre[0] - h, centre[1], centre[2], &okx2)) /
                                  (2 * h);
                const double gy = (evalAt(centre[0], centre[1] + h, centre[2], &oky1) -
                                   evalAt(centre[0], centre[1] - h, centre[2], &oky2)) /
                                  (2 * h);
                const double gz = (evalAt(centre[0], centre[1], centre[2] + h, &okz1) -
                                   evalAt(centre[0], centre[1], centre[2] - h, &okz2)) /
                                  (2 * h);
                if (okx1 && okx2 && oky1 && oky2 && okz1 && okz2 &&
                    std::isfinite(gx) && std::isfinite(gy) && std::isfinite(gz)) {
                    gradient = {gx, gy, gz};
                    haveGradient = normalize3(gradient);
                }
            }

            std::array<double, 3> outward = {
                centre[0] - insideCentre[0],
                centre[1] - insideCentre[1],
                centre[2] - insideCentre[2],
            };
            const double reference = haveGradient ? dot3(normal, gradient)
                                                  : dot3(normal, outward);
            if (reference < 0) {
                std::swap(ib, ic);
                normal = {-normal[0], -normal[1], -normal[2]};
            }

            for (int idx : {ia, ib, ic}) {
                normalSum[(size_t)idx][0] += normal[0];
                normalSum[(size_t)idx][1] += normal[1];
                normalSum[(size_t)idx][2] += normal[2];
                normalFallback[(size_t)idx] = normal;
            }
            indices.push_back(ia);
            indices.push_back(ib);
            indices.push_back(ic);
            if ((int)(indices.size() / 3) >= cap) {
                capped = true;
                full = true;
            }
        };

        for (int k = 0; k < n && !full; ++k) {
            for (int j = 0; j < n && !full; ++j) {
                for (int i = 0; i < n && !full; ++i) {
                    Corner corners[8];
                    bool skip = false;
                    for (int c = 0; c < 8; ++c) {
                        const int ci = i + (c & 1);
                        const int cj = j + ((c >> 1) & 1);
                        const int ck = k + ((c >> 2) & 1);
                        corners[c].id = gridId(ci, cj, ck);
                        const auto p = coord(ci, cj, ck);
                        corners[c].x = p[0];
                        corners[c].y = p[1];
                        corners[c].z = p[2];
                        corners[c].value = values[(size_t)corners[c].id];
                        corners[c].valid = std::isfinite(corners[c].value);
                        if (!corners[c].valid) skip = true;
                    }
                    if (skip) continue;

                    for (const auto& tet : kTetrahedra) {
                        int inside[4];
                        int outside[4];
                        int insideCount = 0;
                        int outsideCount = 0;
                        for (int m = 0; m < 4; ++m) {
                            if (corners[tet[m]].value < 0) {
                                inside[insideCount++] = tet[m];
                            } else {
                                outside[outsideCount++] = tet[m];
                            }
                        }
                        if (insideCount == 0 || insideCount == 4) continue;

                        std::array<double, 3> insideCentre = {0, 0, 0};
                        for (int m = 0; m < insideCount; ++m) {
                            insideCentre[0] += corners[inside[m]].x;
                            insideCentre[1] += corners[inside[m]].y;
                            insideCentre[2] += corners[inside[m]].z;
                        }
                        insideCentre[0] /= (double)insideCount;
                        insideCentre[1] /= (double)insideCount;
                        insideCentre[2] /= (double)insideCount;

                        int p[4] = {0, 0, 0, 0};
                        int count = 0;
                        auto add = [&](int a, int b) {
                            p[count++] = vertexFor(corners[a], corners[b]);
                        };

                        if (insideCount == 1) {
                            const int in = inside[0];
                            for (int m = 0; m < 3; ++m) add(in, outside[m]);
                        } else if (insideCount == 3) {
                            const int out = outside[0];
                            for (int m = 0; m < 3; ++m) add(out, inside[m]);
                        } else {
                            const int i0 = inside[0], i1 = inside[1];
                            const int o0 = outside[0], o1 = outside[1];
                            add(i0, o0);
                            add(i0, o1);
                            add(i1, o1);
                            add(i1, o0);
                        }

                        if (count == 3) {
                            std::array<double, 3> centre = {
                                (vertices[(size_t)p[0]][0] + vertices[(size_t)p[1]][0] +
                                 vertices[(size_t)p[2]][0]) /
                                    3.0,
                                (vertices[(size_t)p[0]][1] + vertices[(size_t)p[1]][1] +
                                 vertices[(size_t)p[2]][1]) /
                                    3.0,
                                (vertices[(size_t)p[0]][2] + vertices[(size_t)p[1]][2] +
                                 vertices[(size_t)p[2]][2]) /
                                    3.0,
                            };
                            addTriangle(p[0], p[1], p[2], insideCentre, centre);
                        } else if (count == 4) {
                            std::array<double, 3> centre = {
                                (vertices[(size_t)p[0]][0] + vertices[(size_t)p[1]][0] +
                                 vertices[(size_t)p[2]][0] + vertices[(size_t)p[3]][0]) /
                                    4.0,
                                (vertices[(size_t)p[0]][1] + vertices[(size_t)p[1]][1] +
                                 vertices[(size_t)p[2]][1] + vertices[(size_t)p[3]][1]) /
                                    4.0,
                                (vertices[(size_t)p[0]][2] + vertices[(size_t)p[1]][2] +
                                 vertices[(size_t)p[2]][2] + vertices[(size_t)p[3]][2]) /
                                    4.0,
                            };
                            addTriangle(p[0], p[1], p[2], insideCentre, centre);
                            addTriangle(p[0], p[2], p[3], insideCentre, centre);
                        }
                    }
                }
            }
        }

        if (indices.empty()) {
            out.error = "plot.empty_mesh";
            return out;
        }

        out.vertices.reserve(vertices.size() * 3);
        out.normals.reserve(vertices.size() * 3);
        for (size_t v = 0; v < vertices.size(); ++v) {
            out.vertices.push_back(vertices[v][0]);
            out.vertices.push_back(vertices[v][1]);
            out.vertices.push_back(vertices[v][2]);
            std::array<double, 3> normal = normalSum[v];
            if (!normalize3(normal)) normal = normalFallback[v];
            if (!normalize3(normal)) normal = {0, 0, 1};
            out.normals.push_back(normal[0]);
            out.normals.push_back(normal[1]);
            out.normals.push_back(normal[2]);
        }
        out.indices = std::move(indices);
        out.capped = capped;
        out.ok = true;
    } catch (const std::exception&) {
        out.ok = false;
        out.error = "plot.failed";
    }
    return out;
}

} // namespace ode

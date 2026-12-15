// Infinit Lab — projective and 2D geometry workbenches: mesh_simplification implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

Vec3d sub3(const Vec3d& a, const Vec3d& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3d cross3(const Vec3d& a, const Vec3d& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

double dot3(const Vec3d& a, const Vec3d& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

double norm3(const Vec3d& v) { return std::sqrt(dot3(v, v)); }

MeshTopology checkMeshTopology(const std::vector<Vec3d>& verts,
                               const std::vector<Face3>& faces,
                               double areaEps) {
    MeshTopology out;
    std::map<std::pair<int, int>, std::vector<int>> uses;
    for (const Face3& f : faces) {
        for (int k = 0; k < 3; ++k) {
            const int a = f[static_cast<size_t>(k)];
            const int b = f[static_cast<size_t>((k + 1) % 3)];
            if (a < 0 || b < 0 || a >= static_cast<int>(verts.size()) ||
                b >= static_cast<int>(verts.size()) || a == b) {
                out.closed = false;
                out.consistent = false;
                out.code = "geom_bad_data";
                return out;
            }
            if (a < b) {
                uses[{a, b}].push_back(1);
            } else {
                uses[{b, a}].push_back(-1);
            }
        }
    }
    for (const auto& entry : uses) {
        const std::vector<int>& dirs = entry.second;
        if (dirs.size() == 1) {
            out.closed = false;
            if (out.code.empty()) out.code = "geom_open_mesh";
        } else if (dirs.size() > 2) {
            out.closed = false;
            if (out.code.empty()) out.code = "geom_nonmanifold_mesh";
        } else if (dirs[0] == dirs[1]) {
            out.consistent = false;
            if (out.code.empty()) out.code = "geom_inconsistent_mesh";
        }
    }
    for (const Face3& f : faces) {
        const Vec3d a = verts[static_cast<size_t>(f[0])];
        const Vec3d b = verts[static_cast<size_t>(f[1])];
        const Vec3d c = verts[static_cast<size_t>(f[2])];
        if (0.5 * norm3(cross3(sub3(b, a), sub3(c, a))) <= areaEps) {
            out.degenerate = true;
            if (out.code.empty()) out.code = "geom_degenerate_face";
        }
    }
    return out;
}

double meshVolume(const std::vector<Vec3d>& verts,
                  const std::vector<Face3>& faces) {
    double total = 0.0;
    for (const Face3& f : faces) {
        const Vec3d a = verts[static_cast<size_t>(f[0])];
        const Vec3d b = verts[static_cast<size_t>(f[1])];
        const Vec3d c = verts[static_cast<size_t>(f[2])];
        total += dot3(a, cross3(b, c));
    }
    return total / 6.0;
}

Quadric planeQuadric(const Vec3d& a, const Vec3d& b, const Vec3d& c) {
    Quadric out;
    Vec3d n = cross3(sub3(b, a), sub3(c, a));
    const double length = norm3(n);
    if (length <= 0.0) return out;
    n.x /= length;
    n.y /= length;
    n.z /= length;
    const double d = -dot3(n, a);
    out.q = {n.x * n.x, n.x * n.y, n.x * n.z, n.x * d,
             n.y * n.y, n.y * n.z, n.y * d,
             n.z * n.z, n.z * d, d * d};
    return out;
}

void addQuadric(Quadric* a, const Quadric& b) {
    for (size_t i = 0; i < a->q.size(); ++i) a->q[i] += b.q[i];
}

double quadricError(const Quadric& q, const Vec3d& v) {
    const double x = v.x, y = v.y, z = v.z;
    const double value = q.q[0] * x * x + 2.0 * q.q[1] * x * y +
                         2.0 * q.q[2] * x * z + 2.0 * q.q[3] * x +
                         q.q[4] * y * y + 2.0 * q.q[5] * y * z +
                         2.0 * q.q[6] * y + q.q[7] * z * z +
                         2.0 * q.q[8] * z + q.q[9];
    return value > 0.0 ? value : 0.0;
}

bool optimalPosition(const Quadric& q, Vec3d* out) {
    const double m[3][3] = {{q.q[0], q.q[1], q.q[2]},
                            {q.q[1], q.q[4], q.q[5]},
                            {q.q[2], q.q[5], q.q[7]}};
    const double rhs[3] = {-q.q[3], -q.q[6], -q.q[8]};
    auto det3 = [](const double a[3][3]) {
        return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) -
               a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
               a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    };
    const double det = det3(m);
    double scale = 0.0;
    for (const auto& row : m) {
        for (double value : row) scale = std::max(scale, std::fabs(value));
    }
    if (!std::isfinite(det) || std::fabs(det) <= 1e-12 * scale * scale * scale) {
        return false;
    }
    double result[3];
    for (int col = 0; col < 3; ++col) {
        double a[3][3];
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) a[i][j] = m[i][j];
        }
        for (int i = 0; i < 3; ++i) a[i][col] = rhs[i];
        result[col] = det3(a) / det;
        if (!std::isfinite(result[col])) return false;
    }
    out->x = result[0];
    out->y = result[1];
    out->z = result[2];
    return true;
}

bool faceContains(const Face3& f, int v) {
    return f[0] == v || f[1] == v || f[2] == v;
}

bool validCollapse(int i, int j, const Vec3d& pos,
                   const std::vector<Vec3d>& verts,
                   const std::vector<Face3>& faces,
                   const std::vector<bool>& alive, double areaEps) {
    std::set<int> ni;
    std::set<int> nj;
    std::set<int> expected;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        const Face3& f = faces[index];
        const bool hasI = faceContains(f, i);
        const bool hasJ = faceContains(f, j);
        if (hasI) {
            for (int v : f) {
                if (v != i) ni.insert(v);
            }
        }
        if (hasJ) {
            for (int v : f) {
                if (v != j) nj.insert(v);
            }
        }
        if (hasI && hasJ) {
            for (int v : f) {
                if (v != i && v != j) expected.insert(v);
            }
        }
    }
    ni.erase(j);
    nj.erase(i);
    if (expected.size() != 2) return false;
    std::set<int> intersection;
    std::set_intersection(ni.begin(), ni.end(), nj.begin(), nj.end(),
                          std::inserter(intersection, intersection.begin()));
    if (intersection != expected) return false;

    std::set<std::array<int, 3>> triples;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        const Face3& f = faces[index];
        const bool hasI = faceContains(f, i);
        const bool hasJ = faceContains(f, j);
        if (!hasI && !hasJ) continue;
        if (hasI && hasJ) continue;
        Vec3d oldPoints[3];
        Vec3d newPoints[3];
        Face3 next{};
        for (int k = 0; k < 3; ++k) {
            const int v = f[static_cast<size_t>(k)];
            oldPoints[k] = verts[static_cast<size_t>(v)];
            if (v == i || v == j) {
                newPoints[k] = pos;
                next[static_cast<size_t>(k)] = i;
            } else {
                newPoints[k] = verts[static_cast<size_t>(v)];
                next[static_cast<size_t>(k)] = v;
            }
        }
        const Vec3d oldNormal =
            cross3(sub3(oldPoints[1], oldPoints[0]),
                   sub3(oldPoints[2], oldPoints[0]));
        const Vec3d newNormal =
            cross3(sub3(newPoints[1], newPoints[0]),
                   sub3(newPoints[2], newPoints[0]));
        const double newLength = norm3(newNormal);
        if (newLength <= 2.0 * areaEps) return false;
        if (dot3(oldNormal, newNormal) <=
            1e-12 * norm3(oldNormal) * newLength) {
            return false;
        }
        std::array<int, 3> sorted = next;
        std::sort(sorted.begin(), sorted.end());
        if (!triples.insert(sorted).second) return false;
    }
    return true;
}

Result geomMeshSimplifyTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::vector<Ex> vertexNumbers =
        parseNumbers(req.text("vertices", "-1,-1,-1; 1,-1,-1; 1,1,-1; "
                                          "-1,1,-1; -1,-1,1; 1,-1,1; "
                                          "1,1,1; -1,1,1"),
                     "vertices");
    if (vertexNumbers.size() < 12 || vertexNumbers.size() % 3 != 0 ||
        vertexNumbers.size() > 600) {
        geom::failCode(r, "geom_bad_data",
                       "the vertex list needs 4 to 200 points of three "
                       "coordinates each");
        return r;
    }
    const std::vector<Ex> faceNumbers =
        parseNumbers(req.text("faces", "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; "
                                       "1,6,5; 4,7,3; 4,8,7; 1,5,8; 1,8,4; "
                                       "2,3,7; 2,7,6"),
                     "faces");
    if (faceNumbers.size() < 12 || faceNumbers.size() % 3 != 0 ||
        faceNumbers.size() > 1200) {
        geom::failCode(r, "geom_bad_data",
                       "the face list needs 4 to 400 triangles of three "
                       "vertex indices each");
        return r;
    }
    std::vector<Vec3d> verts;
    verts.reserve(vertexNumbers.size() / 3);
    for (size_t i = 0; i + 2 < vertexNumbers.size(); i += 3) {
        bool ok = true;
        Vec3d v;
        v.x = geom::realValue(vertexNumbers[i], &ok);
        v.y = geom::realValue(vertexNumbers[i + 1], &ok);
        v.z = geom::realValue(vertexNumbers[i + 2], &ok);
        if (!ok || !std::isfinite(v.x) || !std::isfinite(v.y) ||
            !std::isfinite(v.z)) {
            geom::failCode(r, "geom_bad_data", "vertices");
            return r;
        }
        verts.push_back(v);
    }
    std::vector<Face3> faces;
    faces.reserve(faceNumbers.size() / 3);
    for (size_t i = 0; i + 2 < faceNumbers.size(); i += 3) {
        bool ok = true;
        const int a = geom::integerValue(faceNumbers[i], &ok) - 1;
        const int b = geom::integerValue(faceNumbers[i + 1], &ok) - 1;
        const int c = geom::integerValue(faceNumbers[i + 2], &ok) - 1;
        if (!ok || a < 0 || b < 0 || c < 0 ||
            a >= static_cast<int>(verts.size()) ||
            b >= static_cast<int>(verts.size()) ||
            c >= static_cast<int>(verts.size()) || a == b || b == c ||
            a == c) {
            geom::failCode(r, "geom_bad_data", "faces");
            return r;
        }
        faces.push_back({a, b, c});
    }
    bool targetOk = true;
    const int target =
        geom::integerValue(geom::parseCoord(req, "target", "8"), &targetOk);
    if (!targetOk || target < 4 ||
        target >= static_cast<int>(faces.size())) {
        geom::failCode(r, "geom_bad_data",
                       "the target must be a whole number between 4 and one "
                       "less than the face count");
        return r;
    }

    double minX = verts[0].x, maxX = verts[0].x;
    double minY = verts[0].y, maxY = verts[0].y;
    double minZ = verts[0].z, maxZ = verts[0].z;
    for (const Vec3d& v : verts) {
        minX = std::min(minX, v.x);
        maxX = std::max(maxX, v.x);
        minY = std::min(minY, v.y);
        maxY = std::max(maxY, v.y);
        minZ = std::min(minZ, v.z);
        maxZ = std::max(maxZ, v.z);
    }
    const double diagonal = std::sqrt((maxX - minX) * (maxX - minX) +
                                      (maxY - minY) * (maxY - minY) +
                                      (maxZ - minZ) * (maxZ - minZ));
    const double areaEps = 1e-12 * std::max(1.0, diagonal * diagonal);
    const double volumeEps =
        1e-12 * std::max(1.0, diagonal * diagonal * diagonal);
    const MeshTopology inputTopology =
        checkMeshTopology(verts, faces, areaEps);
    if (!inputTopology.closed || !inputTopology.consistent ||
        inputTopology.degenerate) {
        geom::failCode(r, inputTopology.code.empty() ? "geom_bad_data"
                                                     : inputTopology.code);
        return r;
    }

    std::vector<Quadric> quadrics(verts.size());
    for (const Face3& f : faces) {
        const Quadric q =
            planeQuadric(verts[static_cast<size_t>(f[0])],
                         verts[static_cast<size_t>(f[1])],
                         verts[static_cast<size_t>(f[2])]);
        for (int v : f) addQuadric(&quadrics[static_cast<size_t>(v)], q);
    }
    const double volumeBefore = meshVolume(verts, faces);
    auto inBounds = [&](const Vec3d& v) {
        return v.x >= minX && v.x <= maxX && v.y >= minY && v.y <= maxY &&
               v.z >= minZ && v.z <= maxZ;
    };
    // The unconstrained quadric optimum can sit outside the input box; the
    // workbench promises every simplified vertex stays inside it, so clamp
    // before the position is scored and used.
    auto clampToBounds = [&](Vec3d v) {
        v.x = std::clamp(v.x, minX, maxX);
        v.y = std::clamp(v.y, minY, maxY);
        v.z = std::clamp(v.z, minZ, maxZ);
        return v;
    };

    std::vector<bool> alive(faces.size(), true);
    int aliveFaces = static_cast<int>(faces.size());
    int collapses = 0;
    double maxError = 0.0;
    while (aliveFaces > target) {
        std::set<std::pair<int, int>> edges;
        for (size_t index = 0; index < faces.size(); ++index) {
            if (!alive[index]) continue;
            for (int k = 0; k < 3; ++k) {
                const int a = faces[index][static_cast<size_t>(k)];
                const int b = faces[index][static_cast<size_t>((k + 1) % 3)];
                edges.insert({std::min(a, b), std::max(a, b)});
            }
        }
        double bestCost = std::numeric_limits<double>::infinity();
        int bestI = -1;
        int bestJ = -1;
        Vec3d bestPos;
        for (const auto& edge : edges) {
            const int i = edge.first;
            const int j = edge.second;
            Quadric combined = quadrics[static_cast<size_t>(i)];
            addQuadric(&combined, quadrics[static_cast<size_t>(j)]);
            std::vector<Vec3d> candidates;
            Vec3d optimal;
            if (optimalPosition(combined, &optimal)) {
                const Vec3d clamped = clampToBounds(optimal);
                if (inBounds(clamped)) candidates.push_back(clamped);
            }
            const Vec3d& a = verts[static_cast<size_t>(i)];
            const Vec3d& b = verts[static_cast<size_t>(j)];
            candidates.push_back({(a.x + b.x) / 2.0, (a.y + b.y) / 2.0,
                                  (a.z + b.z) / 2.0});
            candidates.push_back(a);
            candidates.push_back(b);
            double cost = std::numeric_limits<double>::infinity();
            Vec3d position;
            for (const Vec3d& candidate : candidates) {
                const double value = quadricError(combined, candidate);
                if (value < cost) {
                    cost = value;
                    position = candidate;
                }
            }
            if (!std::isfinite(cost)) continue;
            if (!validCollapse(i, j, position, verts, faces, alive,
                               areaEps)) {
                continue;
            }
            if (cost < bestCost) {
                bestCost = cost;
                bestI = i;
                bestJ = j;
                bestPos = position;
            }
        }
        if (bestI < 0) break;
        verts[static_cast<size_t>(bestI)] = bestPos;
        for (size_t index = 0; index < faces.size(); ++index) {
            if (!alive[index]) continue;
            bool hadDrop = false;
            for (int k = 0; k < 3; ++k) {
                if (faces[index][static_cast<size_t>(k)] == bestJ) {
                    faces[index][static_cast<size_t>(k)] = bestI;
                    hadDrop = true;
                }
            }
            if (hadDrop && (faces[index][0] == faces[index][1] ||
                            faces[index][1] == faces[index][2] ||
                            faces[index][0] == faces[index][2])) {
                alive[index] = false;
                --aliveFaces;
            }
        }
        addQuadric(&quadrics[static_cast<size_t>(bestI)],
                   quadrics[static_cast<size_t>(bestJ)]);
        ++collapses;
        maxError = std::max(maxError, bestCost);
    }

    std::vector<int> remap(verts.size(), -1);
    std::vector<Vec3d> outVerts;
    std::vector<Face3> outFaces;
    for (size_t index = 0; index < faces.size(); ++index) {
        if (!alive[index]) continue;
        Face3 face{};
        for (int k = 0; k < 3; ++k) {
            const int v = faces[index][static_cast<size_t>(k)];
            if (remap[static_cast<size_t>(v)] < 0) {
                remap[static_cast<size_t>(v)] =
                    static_cast<int>(outVerts.size());
                outVerts.push_back(verts[static_cast<size_t>(v)]);
            }
            face[static_cast<size_t>(k)] = remap[static_cast<size_t>(v)];
        }
        outFaces.push_back(face);
    }
    const double volumeAfter = meshVolume(outVerts, outFaces);
    const MeshTopology outputTopology =
        checkMeshTopology(outVerts, outFaces, areaEps);
    const bool volumeSignOk =
        (std::fabs(volumeBefore) <= volumeEps &&
         std::fabs(volumeAfter) <= volumeEps) ||
        (volumeBefore > 0.0 && volumeAfter > 0.0) ||
        (volumeBefore < 0.0 && volumeAfter < 0.0);
    bool boundsOk = true;
    for (const Vec3d& v : outVerts) {
        if (!inBounds(v)) {
            boundsOk = false;
            break;
        }
    }

    geom::addStep(r, "step.title.geom_mesh_validate",
                  Sym("faces = " + std::to_string(faces.size())),
                  "step.note.geom_mesh_validate");
    geom::addStep(r, "step.title.geom_mesh_quadrics",
                  Sym("quadrics = " + std::to_string(verts.size())),
                  "step.note.geom_mesh_quadrics");
    geom::addStep(r, "step.title.geom_mesh_collapse",
                  Sym("collapses = " + std::to_string(collapses)),
                  "step.note.geom_mesh_collapse");
    geom::addStep(r, "step.title.geom_mesh_result",
                  Sym("faces = " + std::to_string(outFaces.size())),
                  "step.note.geom_mesh_result");

    r.closedForm = false;
    r.solution = Sym("faces = " + std::to_string(outFaces.size()));
    r.functions.push_back("faces_before = " + std::to_string(faces.size()));
    r.functions.push_back("faces_after = " +
                          std::to_string(outFaces.size()));
    r.functions.push_back("vertices_before = " +
                          std::to_string(verts.size()));
    r.functions.push_back("vertices_after = " +
                          std::to_string(outVerts.size()));
    r.functions.push_back("target_faces = " + std::to_string(target));
    r.functions.push_back("collapses = " + std::to_string(collapses));
    r.functions.push_back("volume_before ~ " +
                          geom::decimalText(volumeBefore, 8));
    r.functions.push_back("volume_after ~ " +
                          geom::decimalText(volumeAfter, 8));
    r.functions.push_back("volume_change ~ " +
                          geom::decimalText(volumeAfter - volumeBefore, 8));
    r.functions.push_back("max_collapse_error ~ " +
                          geom::decimalText(maxError, 8));
    for (size_t i = 0; i < outVerts.size(); ++i) {
        const Vec3d& v = outVerts[i];
        r.functions.push_back(
            "V" + std::to_string(i + 1) + " ~ (" +
            geom::decimalText(v.x, 6) + ", " + geom::decimalText(v.y, 6) +
            ", " + geom::decimalText(v.z, 6) + ")");
    }
    for (size_t i = 0; i < outFaces.size(); ++i) {
        const Face3& f = outFaces[i];
        r.functions.push_back("F" + std::to_string(i + 1) + " = (" +
                              std::to_string(f[0] + 1) + ", " +
                              std::to_string(f[1] + 1) + ", " +
                              std::to_string(f[2] + 1) + ")");
    }
    r.warnings.push_back("warning.geom_mesh_numeric");
    if (outFaces.size() > static_cast<size_t>(target)) {
        r.warnings.push_back("warning.geom_mesh_target_unreached");
    }
    if (collapses == 0) {
        r.warnings.push_back("warning.geom_mesh_unchanged");
    }
    addCheck(r, "check.geom_mesh_closed", outputTopology.closed, "", "",
             "\\text{every edge belongs to exactly two triangles}");
    addCheck(r, "check.geom_mesh_consistent", outputTopology.consistent, "", "",
             "\\text{shared edges run in opposite directions}");
    addCheck(r, "check.geom_mesh_no_degenerate_faces",
             !outputTopology.degenerate, "", "",
             "\\operatorname{area}(F_i) > 0");
    addCheck(r, "check.geom_mesh_volume_sign", volumeSignOk, "", "",
             "\\operatorname{sign}(V_{\\mathrm{after}}) = "
             "\\operatorname{sign}(V_{\\mathrm{before}})");
    addCheck(r, "check.geom_mesh_bounds", boundsOk, "", "",
             "V_i \\in \\mathrm{bbox}(M)");
    addCheck(r, "check.geom_mesh_reduced", collapses > 0, "", "",
             "\\#F_{\\mathrm{after}} < \\#F_{\\mathrm{before}}");
    if (outFaces.size() <= static_cast<size_t>(target)) {
        addCheck(r, "check.geom_mesh_target", true, "", "",
                 "\\#F_{\\mathrm{after}} \\le \\mathrm{target}");
    }
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode

// infinit — 3D geometry workbenches: coordinates implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

// ---------------------------------------------------------------- coordinates
Result geomCoordsConvertTopic(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_coords_convert", "x");

    const std::string system = lowerText(req.text("system", "polar"));
    const Ex radius = geom::parseCoord(req, "r", "2");
    const Ex theta = geom::parseCoord(req, "theta", "60");
    const Ex z = geom::parseCoord(req, "z", "3");
    const Ex rho = geom::parseCoord(req, "rho", "2");
    const Ex phi = geom::parseCoord(req, "phi", "60");

    const Ex cosTheta = geom::cosDeg(theta);
    const Ex sinTheta = geom::sinDeg(theta);
    const Ex cosPhi = geom::cosDeg(phi);
    const Ex sinPhi = geom::sinDeg(phi);

    Ex x = nullptr;
    Ex y = nullptr;
    Ex zOut = nullptr;
    Ex jacobian = nullptr;
    std::string jacobianText;
    std::string differential;

    if (system == "polar") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        x = simplifyStrong(Mul(radius, cosTheta));
        y = simplifyStrong(Mul(radius, sinTheta));
        zOut = Num(0);
        jacobian = radius;
        jacobianText = "r";
        differential = "dA = r dr dtheta";
        r.solution = Sym("(x, y) = (" + toPlain(x) + ", " + toPlain(y) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("r = " + toPlain(radius));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
    } else if (system == "cylindrical") {
        if (!geom::positive(radius)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        x = simplifyStrong(Mul(radius, cosTheta));
        y = simplifyStrong(Mul(radius, sinTheta));
        zOut = z;
        jacobian = radius;
        jacobianText = "r";
        differential = "dV = r dr dtheta dz";
        r.solution = Sym("(x, y, z) = (" + toPlain(x) + ", " + toPlain(y) +
                         ", " + toPlain(z) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("z = " + toPlain(z));
        r.functions.push_back("r = " + toPlain(radius));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
    } else if (system == "spherical") {
        if (!geom::positive(rho)) {
            geom::failCode(r, "geom_nonpositive_length");
            return r;
        }
        bool phiOk = false;
        const double phiVal = geom::realValue(phi, &phiOk);
        if (!phiOk || !std::isfinite(phiVal) || phiVal < 0.0 ||
            phiVal > 180.0) {
            geom::failCode(r, "geom_invalid_angle");
            return r;
        }
        x = simplifyStrong(Mul(rho, sinPhi, cosTheta));
        y = simplifyStrong(Mul(rho, sinPhi, sinTheta));
        zOut = simplifyStrong(Mul(rho, cosPhi));
        jacobian = simplifyStrong(Mul(geom::sq(rho), sinPhi));
        jacobianText = "rho^2 sin(phi)";
        differential = "dV = rho^2 sin(phi) drho dtheta dphi";
        r.solution = Sym("(x, y, z) = (" + toPlain(x) + ", " + toPlain(y) +
                         ", " + toPlain(zOut) + ")");
        r.functions.push_back("x = " + toPlain(x));
        r.functions.push_back("y = " + toPlain(y));
        r.functions.push_back("z = " + toPlain(zOut));
        r.functions.push_back("rho = " + toPlain(rho));
        r.functions.push_back("theta = " + toPlain(theta) + " deg");
        r.functions.push_back("phi = " + toPlain(phi) + " deg");
    } else {
        geom::failCode(r, "geom_unknown_coordinate_system");
        return r;
    }

    // Differentiate the coordinate map itself.  The symbolic variables stand
    // for the radian coordinates, so the determinant is the true area/volume
    // element; the numeric values are substituted afterwards.
    Ex jacobianDet = nullptr;
    {
        const Ex Rs = Sym("r");
        const Ex Th = Sym("theta");
        const Ex Ph = Sym("phi");
        const Ex Zs = Sym("z");
        Ex mapX = nullptr, mapY = nullptr, mapZ = Num(0);
        const char* varNames[3] = {"r", "theta", "phi"};
        int dim = 2;
        if (system == "polar") {
            mapX = Mul(Rs, Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Th}));
        } else if (system == "cylindrical") {
            mapX = Mul(Rs, Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Th}));
            mapZ = Zs;
            varNames[2] = "z";
            dim = 3;
        } else {
            mapX = Mul(Rs, Fn("sin", {Ph}), Fn("cos", {Th}));
            mapY = Mul(Rs, Fn("sin", {Ph}), Fn("sin", {Th}));
            mapZ = Mul(Rs, Fn("cos", {Ph}));
            dim = 3;
        }
        Ex J[3][3] = {{Num(0), Num(0), Num(0)},
                      {Num(0), Num(0), Num(0)},
                      {Num(0), Num(0), Num(0)}};
        const Ex rows[3] = {mapX, mapY, mapZ};
        for (int i = 0; i < dim; ++i) {
            for (int j = 0; j < dim; ++j) {
                J[i][j] = simplifyStrong(diff(rows[i], varNames[j]));
            }
        }
        const std::map<std::string, Ex> values = {
            {"r", system == "spherical" ? rho : radius},
            {"theta", geom::radians(theta)},
            {"phi", geom::radians(phi)},
            {"z", z}};
        auto subst = [&](const Ex& e) {
            return simplifyStrong(substituteMany(e, values));
        };
        auto rowText = [&](int i) {
            std::string out = "[";
            for (int j = 0; j < dim; ++j) {
                if (j) out += ", ";
                out += toPlain(subst(J[i][j]));
            }
            return out + "]";
        };
        r.functions.push_back("jacobian_matrix = [" + rowText(0) + ", " +
                              rowText(1) +
                              (dim == 3 ? ", " + rowText(2) : "") + "]");
        if (dim == 2) {
            jacobianDet = simplifyStrong(Add(
                {Mul(subst(J[0][0]), subst(J[1][1])),
                 Mul(Num(-1), Mul(subst(J[0][1]), subst(J[1][0])))}));
        } else {
            std::array<std::array<Ex, 3>, 3> M{};
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) M[i][j] = subst(J[i][j]);
            jacobianDet = simplifyStrong(geom::det3(M));
        }
        r.functions.push_back("jacobian_det = " + toPlain(jacobianDet));
    }

    r.functions.push_back("jacobian = " + jacobianText);
    r.functions.push_back(differential);
    bool detOk = false, jacOk = false;
    const double detValue =
        jacobianDet != nullptr ? geom::realValue(jacobianDet, &detOk) : 0.0;
    const double jacValue = geom::realValue(jacobian, &jacOk);
    // The sign is the orientation of the coordinate ordering; the volume
    // element is the magnitude of the determinant.
    addCheck(r, "check.geom_jacobian_determinant",
             detOk && jacOk &&
                 std::fabs(std::fabs(detValue) - std::fabs(jacValue)) <=
                     1e-9 * std::max(1.0, std::fabs(jacValue)),
             "", "", "|det J| = " + jacobianText);

    // Round trip: rebuild the original radius and azimuth from (x, y, z).
    bool okX = false;
    bool okY = false;
    bool okZ = false;
    const double xv = geom::realValue(x, &okX);
    const double yv = geom::realValue(y, &okY);
    const double zv = geom::realValue(zOut, &okZ);
    const double thetaValue = geom::realValue(theta);
    const double thetaBack = geom::atan2Degrees(yv, xv);
    const double cosBack = std::cos(thetaBack * geom::kPi / 180.0);
    const double sinBack = std::sin(thetaBack * geom::kPi / 180.0);
    const double cosOriginal = std::cos(thetaValue * geom::kPi / 180.0);
    const double sinOriginal = std::sin(thetaValue * geom::kPi / 180.0);
    const bool atPole = system == "spherical" &&
                        std::hypot(xv, yv) <=
                            1e-12 * std::max(1.0, std::fabs(zv));
    const bool azimuthRoundTrip =
        atPole || (std::fabs(cosBack - cosOriginal) <= 1e-7 &&
                   std::fabs(sinBack - sinOriginal) <= 1e-7);

    geom::addStep(r, "step.title.geom_coordinate_conversion",
                  Sym("(" + toPlain(x) + ", " + toPlain(y) +
                      (system == "polar" ? "" : ", " + toPlain(zOut)) + ")"),
                  "step.note.geom_coordinate_conversion");
    geom::addStep(r, "step.title.geom_jacobian",
                  Sym(jacobianText + ",  " + differential),
                  "step.note.geom_jacobian");

    if (system == "polar") {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add(geom::sq(x), geom::sq(y))));
        addCheck(r, "check.geom_polar_radius_round_trip",
                 geom::nearEqual(radiusBack, radius), "", "",
                 "sqrt(x^2 + y^2) = r");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_jacobian_positive", geom::positive(jacobian),
                 "", "", "|J| = r > 0");
        addCheck(r, "check.geom_cartesian_identity",
                 geom::nearEqual(Add(geom::sq(x), geom::sq(y)),
                                 geom::sq(radius)),
                 "", "", "x^2 + y^2 = r^2");
    } else if (system == "cylindrical") {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add(geom::sq(x), geom::sq(y))));
        addCheck(r, "check.geom_polar_radius_round_trip",
                 geom::nearEqual(radiusBack, radius), "", "",
                 "sqrt(x^2 + y^2) = r");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_height_round_trip",
                 geom::nearEqual(zOut, z), "", "", "z' = z");
        addCheck(r, "check.geom_jacobian_positive", geom::positive(jacobian),
                 "", "", "|J| = r > 0");
    } else {
        const Ex radiusBack = simplifyStrong(
            Sqrt(Add({geom::sq(x), geom::sq(y), geom::sq(zOut)})));
        addCheck(r, "check.geom_radial_round_trip",
                 geom::nearEqual(radiusBack, rho), "", "",
                 "sqrt(x^2 + y^2 + z^2) = rho");
        addCheck(r, "check.geom_azimuth_round_trip", azimuthRoundTrip, "", "",
                 "atan2(y, x) = theta");
        addCheck(r, "check.geom_polar_angle_round_trip",
                 geom::nearEqual(zOut, Mul(rho, cosPhi)), "", "",
                 "z = rho cos(phi)");
        bool jacNonNegOk = false;
        const double jacNonNegVal = geom::realValue(jacobian, &jacNonNegOk);
        addCheck(r, "check.geom_jacobian_positive",
                 atPole ? (jacNonNegOk && std::isfinite(jacNonNegVal) &&
                           jacNonNegVal >= -1e-12)
                        : geom::positive(jacobian),
                 "", "", "|J| = rho^2 sin(phi) >= 0");
    }
    addCheck(r, "check.geom_coordinate_components_finite",
             okX && okY && okZ && std::isfinite(xv) && std::isfinite(yv) &&
                 std::isfinite(zv),
             "", "", "x, y, z \\in \\mathbb{R}");

    return r;
}

} // namespace ode

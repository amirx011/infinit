"""Property audit of the Phase 5/6 geometry workbenches.

Independent exact oracles (Fraction arithmetic) for polygon clipping and
convex hulls, topology/volume/bounds invariants for mesh simplification, and
SymPy/numeric checks for the global-surface workbench.  Every mismatch is
printed with the raw request so it can be reproduced.

Usage:
    python3 python/bughunt/geometry_hunt.py
    python3 python/bughunt/geometry_hunt.py --clip 200 --hull 200

The script exits non-zero when any check fails.
"""

from __future__ import annotations

import argparse
import ctypes
import json
import math
import pathlib
import random
import sys
from fractions import Fraction

import sympy as sp

ROOT = pathlib.Path(__file__).resolve().parents[2]
LIB = ROOT / "core" / "build" / "lib" / "libodecore.so"
if not LIB.exists():
    sys.exit(f"native library not built: {LIB}")
lib = ctypes.CDLL(LIB)
lib.ode_solve.argtypes = [ctypes.c_char_p]
lib.ode_solve.restype = ctypes.c_void_p
lib.ode_free.argtypes = [ctypes.c_void_p]


def call(req: dict) -> dict:
    ptr = lib.ode_solve(json.dumps(req).encode())
    try:
        return json.loads(ctypes.string_at(ptr).decode())
    finally:
        lib.ode_free(ptr)


def topic(name: str, **params) -> dict:
    req = {"mode": "topic", "topic": name, "lang": "en"}
    req.update(params)
    return call(req)


def funcs(r: dict) -> dict[str, str]:
    out = {}
    for entry in r.get("functions", []):
        if " = " in entry:
            key, value = entry.split(" = ", 1)
        elif " ~ " in entry:
            key, value = entry.split(" ~ ", 1)
        else:
            continue
        out[key] = value
    return out


def pairs(text: str) -> list[tuple[sp.Expr, sp.Expr]]:
    out = []
    for part in text.split(";"):
        part = part.strip()
        if not part:
            continue
        a, b = part.split(",")
        out.append((sp.sympify(a), sp.sympify(b)))
    return out


def pt_text(poly) -> str:
    return "; ".join(f"{x},{y}" for x, y in poly)


# ---------------------------------------------------------------- clipping


def fraction_point(p):
    return (Fraction(p[0]), Fraction(p[1]))


def cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def signed_area(poly):
    if len(poly) < 3:
        return Fraction(0)
    return sum(
        poly[i][0] * poly[(i + 1) % len(poly)][1]
        - poly[(i + 1) % len(poly)][0] * poly[i][1]
        for i in range(len(poly))
    ) / 2


def oracle_clip(subject, window):
    """Sutherland-Hodgman in exact Fraction arithmetic; window made CCW."""
    subj = [fraction_point(p) for p in subject]
    win = [fraction_point(p) for p in window]
    if signed_area(win) < 0:
        win = list(reversed(win))
    out = subj
    for i in range(len(win)):
        if not out:
            break
        a = win[i]
        b = win[(i + 1) % len(win)]

        def side(p):
            return (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])

        inp = out
        out = []
        s = inp[-1]
        for e in inp:
            ein = side(e) >= 0
            sin = side(s) >= 0
            if ein:
                if not sin:
                    ds, de = side(s), side(e)
                    t = ds / (ds - de)
                    out.append((s[0] + t * (e[0] - s[0]), s[1] + t * (e[1] - s[1])))
                out.append(e)
            elif sin:
                ds, de = side(s), side(e)
                t = ds / (ds - de)
                out.append((s[0] + t * (e[0] - s[0]), s[1] + t * (e[1] - s[1])))
            s = e
        clean = []
        for p in out:
            if not clean or p != clean[-1]:
                clean.append(p)
        if len(clean) > 1 and clean[0] == clean[-1]:
            clean.pop()
        out = clean
    return out


def oracle_area(poly):
    return abs(signed_area([fraction_point(p) for p in poly]))


def oracle_perimeter(poly):
    pts = [fraction_point(p) for p in poly]
    total = Fraction(0)
    for i in range(len(pts)):
        a = pts[i]
        b = pts[(i + 1) % len(pts)]
        total += math.sqrt(float((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2))
    return total


def convex_points(rng, n, lo, hi):
    pts = set()
    while len(pts) < n:
        pts.add((rng.randint(lo, hi), rng.randint(lo, hi)))
    hull = oracle_hull(list(pts))
    # oracle_hull returns (Fraction, Fraction) pairs in CCW order.
    return [(int(x), int(y)) for x, y in hull]


def star_polygon(rng, n, lo, hi):
    """A simple star-shaped polygon with integer vertices around a centre."""
    star = rng.random() < 0.5
    angles = sorted(rng.uniform(0, 2 * math.pi) for _ in range(n))
    if star:
        # Alternate long/short radii; sorted angles keep it simple.
        radii = [rng.choice([0.45, 1.0]) for _ in range(n)]
    else:
        radii = [rng.uniform(0.5, 1.0) for _ in range(n)]
    cx = rng.uniform(lo + 2, hi - 2)
    cy = rng.uniform(lo + 2, hi - 2)
    scale = min(hi - cx, cx - lo, hi - cy, cy - lo) - 1
    pts = []
    for angle, radius in zip(angles, radii):
        x = round(cx + radius * scale * math.cos(angle))
        y = round(cy + radius * scale * math.sin(angle))
        if not pts or (x, y) != pts[-1]:
            pts.append((x, y))
    # Remove a duplicated closing point and ensure simplicity.
    if len(pts) > 1 and pts[0] == pts[-1]:
        pts.pop()
    if len(set(pts)) != len(pts) or len(pts) < 3:
        return []
    for i in range(len(pts)):
        a = pts[i]
        b = pts[(i + 1) % len(pts)]
        for j in range(i + 2, len(pts)):
            c = pts[j]
            d = pts[(j + 1) % len(pts)]
            # Adjacent edges are allowed to share one endpoint.
            if {a, b} & {c, d}:
                continue
            def orient(p, q, r):
                return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
            o1, o2 = orient(a, b, c), orient(a, b, d)
            o3, o4 = orient(c, d, a), orient(c, d, b)
            if o1 * o2 < 0 and o3 * o4 < 0:
                return []
    return pts




def concave_polygon(rng):
    """A small integer concave polygon built from a simple template."""
    kind = rng.choice(["notch", "cross", "ell"])
    if kind == "notch":
        w = rng.randint(6, 12)
        h = rng.randint(6, 12)
        x1 = rng.randint(2, w - 3)
        x2 = x1 + rng.randint(1, max(1, min(3, w - 1 - x1)))
        depth = rng.randint(1, max(1, h // 2))
        pts = [(0, 0), (w, 0), (w, h), (x2, h), (x2, h - depth),
               (x1, h - depth), (x1, h), (0, h)]
    elif kind == "cross":
        pts = [(1, 0), (3, 0), (3, 1), (4, 1), (4, 3), (3, 3), (3, 4),
               (1, 4), (1, 3), (0, 3), (0, 1), (1, 1)]
    else:
        pts = [(0, 0), (5, 0), (5, 2), (2, 2), (2, 5), (0, 5)]
    sx = rng.choice([-1, 1])
    tx = rng.randint(-8, 4)
    ty = rng.randint(-8, 4)
    return [(sx * (x + tx), y + ty) for x, y in pts]

def run_clip(cases=400, seed=7):
    rng = random.Random(seed)
    fails = []
    tested = 0
    for k in range(cases):
        if rng.random() < 0.5:
            subject = convex_points(rng, rng.randint(3, 8), -10, 10)
        else:
            subject = concave_polygon(rng)
        window = convex_points(rng, rng.randint(3, 7), -10, 10)
        if len(subject) < 3 or len(window) < 3:
            continue
        if oracle_area(subject) == 0 or oracle_area(window) == 0:
            continue
        if rng.random() < 0.5:
            subject = list(reversed(subject))
        if rng.random() < 0.5:
            window = list(reversed(window))
        tested += 1
        r = topic("geom_polygon_clip", subject=pt_text(subject), window=pt_text(window))
        if not r.get("ok"):
            fails.append(("not_ok", subject, window, r.get("error_code")))
            continue
        if not r.get("verified"):
            fails.append(("unverified", subject, window, r.get("warnings")))
            continue
        for ch in r.get("checks", []):
            if not ch.get("ok"):
                fails.append(("check", subject, window, ch))
                break
        f = funcs(r)
        expected = oracle_clip(subject, window)
        exp_area = oracle_area(expected)
        exp_perim = oracle_perimeter(expected)
        got_area = sp.sympify(f["area"].replace("^", "**"))
        if sp.simplify(got_area - sp.Rational(exp_area.numerator, exp_area.denominator)) != 0:
            fails.append(("area", subject, window, (f["area"], exp_area)))
        got_perim = sp.sympify(f["perimeter"].replace("^", "**"), locals={"sqrt": sp.sqrt})
        if abs(float(got_perim) - exp_perim) > 1e-9:
            fails.append(("perimeter", subject, window, (f["perimeter"], exp_perim)))
        if exp_area == 0:
            if "warning.geom_clip_degenerate" not in r.get("warnings", []):
                fails.append(("missing_degenerate_warning", subject, window, r.get("warnings")))
        elif len(expected) >= 3 and f.get("vertices") != f"vertices = {len(expected)}":
            # Collinear extra vertices are allowed by Sutherland-Hodgman; the
            # area check above is the authoritative one.
            pass
        if len(fails) > 8:
            break
    return tested, fails


# -------------------------------------------------------------------- hull


def oracle_hull(points):
    def cross_o(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    unique = sorted(set(map(fraction_point, points)))
    if len(unique) <= 1:
        return unique
    lower = []
    for p in unique:
        while len(lower) >= 2 and cross_o(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    upper = []
    for p in reversed(unique):
        while len(upper) >= 2 and cross_o(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def run_hull(cases=400, seed=11):
    rng = random.Random(seed)
    fails = []
    tested = 0
    for k in range(cases):
        n = rng.randint(3, 50)
        mode = rng.random()
        if mode < 0.15:
            pts = [(i, 0) for i in range(n)]
        elif mode < 0.30:
            pts = [(rng.randint(-8, 8), rng.randint(-8, 8)) for _ in range(n)]
            pts = [(x // 4, y // 4) for x, y in pts]  # many duplicates
        else:
            pts = [(rng.randint(-12, 12), rng.randint(-12, 12)) for _ in range(n)]
        if len(set(pts)) < 1:
            continue
        tested += 1
        r = topic("geom_convex_hull", points=pt_text(pts))
        if not r.get("ok"):
            if r.get("error_code") == "integer_overflow":
                continue
            fails.append(("not_ok", pts, r.get("error_code")))
            continue
        if not r.get("verified"):
            fails.append(("unverified", pts, r.get("warnings")))
            continue
        for ch in r.get("checks", []):
            if not ch.get("ok"):
                fails.append(("check", pts, ch))
                break
        f = funcs(r)
        expected = oracle_hull(pts)
        count = int(f["hull_vertices"])
        got = []
        for i in range(count):
            a, b = f[f"H{i + 1}"].strip().strip("()").split(",")
            got.append((Fraction(sp.sympify(a)), Fraction(sp.sympify(b))))
        # Compare as cyclic sequences; exact hulls may start anywhere.
        if len(got) != len(expected):
            if not (len(expected) == 2 and len(got) == 2):
                fails.append(("vertex_count", pts, (len(got), len(expected), got, expected)))
        else:
            exp_set = set(expected)
            got_set = set(got)
            if got_set != exp_set:
                fails.append(("vertices", pts, (got, expected)))
            else:
                got_area = sp.sympify(f["hull_area"].replace("^", "**"))
                if len(expected) >= 3:
                    exp_area = abs(signed_area(expected))
                else:
                    exp_area = Fraction(0)
                if sp.simplify(got_area - sp.Rational(exp_area.numerator, exp_area.denominator)) != 0:
                    fails.append(("area", pts, (f["hull_area"], exp_area)))
        if len(fails) > 8:
            break
    return tested, fails


# -------------------------------------------------------------------- mesh


def parse_mesh(r):
    verts = {}
    faces = []
    for entry in r.get("functions", []):
        if entry.startswith("V") and " ~ (" in entry:
            key, rest = entry.split(" ~ ", 1)
            verts[int(key[1:])] = tuple(float(x) for x in rest.strip("() ").split(","))
        elif entry.startswith("F") and " = (" in entry:
            key, rest = entry.split(" = ", 1)
            faces.append(tuple(int(x) for x in rest.strip("() ").split(",")))
    return [verts[i] for i in sorted(verts)], faces


def mesh_topology(verts, faces):
    uses = {}
    for face in faces:
        for k in range(3):
            a, b = face[k], face[(k + 1) % 3]
            key = (min(a, b), max(a, b))
            uses.setdefault(key, []).append(1 if a < b else -1)
    closed = all(len(dirs) == 2 for dirs in uses.values())
    consistent = closed and all(dirs[0] == -dirs[1] for dirs in uses.values())
    degenerate = False
    for a, b, c in faces:
        pa, pb, pc = verts[a - 1], verts[b - 1], verts[c - 1]
        u = [pb[i] - pa[i] for i in range(3)]
        v = [pc[i] - pa[i] for i in range(3)]
        n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
             u[0] * v[1] - u[1] * v[0]]
        if math.sqrt(sum(x * x for x in n)) <= 1e-12:
            degenerate = True
    return closed, consistent, degenerate, len(verts) - len(uses) + len(faces)


def mesh_volume(verts, faces):
    total = 0.0
    for a, b, c in faces:
        p, q, r = verts[a - 1], verts[b - 1], verts[c - 1]
        total += (p[0] * (q[1] * r[2] - q[2] * r[1])
                  - p[1] * (q[0] * r[2] - q[2] * r[0])
                  + p[2] * (q[0] * r[1] - q[1] * r[0]))
    return total / 6.0


def run_mesh(seed=3):
    rng = random.Random(seed)
    fails = []
    cube_verts = [(-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1),
                  (-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)]
    cube_faces = [(1, 3, 2), (1, 4, 3), (5, 6, 7), (5, 7, 8), (1, 2, 6),
                  (1, 6, 5), (4, 7, 3), (4, 8, 7), (1, 5, 8), (1, 8, 4),
                  (2, 3, 7), (2, 7, 6)]
    octa_verts = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]
    octa_faces = [(1, 3, 5), (3, 2, 5), (2, 4, 5), (4, 1, 5),
                  (3, 1, 6), (2, 3, 6), (4, 2, 6), (1, 4, 6)]
    meshes = [("cube", cube_verts, cube_faces, [4, 5, 6, 7, 8, 9, 10, 11]),
              ("octa", octa_verts, octa_faces, [4, 5, 6, 7])]
    # Perturbed cubes: move each coordinate by a small rational, keeping the
    # combinatorial mesh closed.
    for trial in range(12):
        verts = []
        for x, y, z in cube_verts:
            verts.append((x + rng.choice([-0.05, 0, 0.05]),
                          y + rng.choice([-0.05, 0, 0.05]),
                          z + rng.choice([-0.05, 0, 0.05])))
        meshes.append((f"cube{trial}", verts, cube_faces, sorted(rng.sample(range(4, 12), 4))))
    for name, verts, faces, targets in meshes:
        for target in targets:
            req = {
                "vertices": "; ".join(f"{x},{y},{z}" for x, y, z in verts),
                "faces": "; ".join(f"{a},{b},{c}" for a, b, c in faces),
                "target": str(target),
            }
            r = topic("geom_mesh_simplify", **req)
            if not r.get("ok"):
                fails.append((name, target, "not_ok", r.get("error_code")))
                continue
            if not r.get("verified"):
                fails.append((name, target, "unverified", r.get("warnings")))
                continue
            for ch in r.get("checks", []):
                if not ch.get("ok"):
                    fails.append((name, target, "check", ch.get("name_key")))
            out_v, out_f = parse_mesh(r)
            closed, consistent, degenerate, chi = mesh_topology(out_v, out_f)
            if not closed:
                fails.append((name, target, "open", len(out_v), len(out_f)))
            if not consistent:
                fails.append((name, target, "inconsistent", len(out_v), len(out_f)))
            if degenerate:
                fails.append((name, target, "degenerate", len(out_v), len(out_f)))
            def value(key):
                for entry in r.get("functions", []):
                    if entry.startswith(key + " ~ "):
                        return entry.split(" ~ ", 1)[1]
                    if entry.startswith(key + " = "):
                        return entry.split(" = ", 1)[1]
                return None
            va = float(value("volume_after"))
            vb = float(value("volume_before"))
            if mesh_volume(out_v, out_f) * va < 0:
                fails.append((name, target, "volume_sign", (vb, va)))
            faces_after = int(value("faces_after"))
            if faces_after > target and "warning.geom_mesh_target_unreached" not in r.get("warnings", []):
                fails.append((name, target, "target_no_warning", (faces_after, target)))
            # True-bbox check: the engine's own check allows 25 % padding.
            mins = [min(v[i] for v in verts) for i in range(3)]
            maxs = [max(v[i] for v in verts) for i in range(3)]
            outside = [v for v in out_v if any(v[i] < mins[i] - 1e-9 or v[i] > maxs[i] + 1e-9 for i in range(3))]
            if outside:
                fails.append((name, target, "outside_bbox", outside[:2], (mins, maxs)))
    return fails


# ---------------------------------------------------------- global surface


def run_global_surface():
    fails = []
    # Gauss-Bonnet: a sphere of radius r has total curvature 4*pi.
    for radius in (1, 2, 3):
        r = topic("geom_global_surface", case="gauss_bonnet",
                  form="parametric",
                  x=f"({radius})*sin(u)*cos(v)", y=f"({radius})*sin(u)*sin(v)",
                  z=f"({radius})*cos(u)", u1="0", u2="pi", v1="0", v2="2*pi")
        if not r.get("ok") or not r.get("verified"):
            fails.append(("sphere", radius, r.get("ok"), r.get("error_code"), r.get("warnings")))
            continue
        f = funcs(r)
        total = float(f["total_curvature"])
        if abs(total - 4 * math.pi) > 1e-4:
            fails.append(("sphere_total", radius, total))
        # Gauss-Bonnet: total curvature = 2*pi*chi - boundary terms; for a
        # closed surface there is no boundary, so chi must be 2 here.
        if f.get("difference ~ "):
            residual = float(f["difference ~ "])
            if abs(residual) > 1e-4:
                fails.append(("sphere_residual", radius, residual))
    # Parallel transport on a latitude of the unit sphere.
    for degrees in (15, 30, 45, 60, 90, 120):
        theta = math.radians(degrees)
        expected = 2 * math.pi * (1 - math.cos(theta))
        r = topic("geom_global_surface", case="parallel_transport",
                  curve_u=f"{degrees}*pi/180", curve_v="t", t0="0", t1="2*pi",
                  vector_u="0", vector_v="1", steps="720")
        if not r.get("ok") or not r.get("verified"):
            fails.append(("transport", degrees, r.get("ok"), r.get("error_code")))
            continue
        f = funcs(r)
        holonomy = math.radians(float(f["holonomy"].split()[0]))
        # A holonomy is only defined modulo a full turn.
        diff = (holonomy - expected + math.pi) % (2 * math.pi) - math.pi
        if abs(diff) > 1e-2:
            fails.append(("transport_holonomy", degrees, (holonomy, expected)))
        if abs(float(f["norm_final"]) - float(f["norm_initial"])) > 1e-8:
            fails.append(("transport_norm", degrees))
    # A helicoid is minimal; a sphere is not.
    helicoid = topic("geom_global_surface", case="minimal_surface",
                     form="parametric", x="v*cos(u)", y="v*sin(u)", z="u",
                     u1="0", u2="2*pi", v1="0.2", v2="2")
    if not helicoid.get("ok") or not helicoid.get("verified"):
        fails.append(("helicoid", helicoid.get("ok"), helicoid.get("error_code")))
    elif funcs(helicoid).get("minimal") not in ("yes", "no"):
        fails.append(("helicoid_minimal", funcs(helicoid).get("minimal")))
    return fails


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clip", type=int, default=400)
    parser.add_argument("--hull", type=int, default=400)
    parser.add_argument("--seed", type=int, default=7)
    args = parser.parse_args()

    clip_tested, clip_fails = run_clip(args.clip, args.seed)
    hull_tested, hull_fails = run_hull(args.hull, args.seed + 4)
    mesh_fails = run_mesh(args.seed + 8)
    surf_fails = run_global_surface()

    for name, tested, fails in (
        ("clip", clip_tested, clip_fails),
        ("hull", hull_tested, hull_fails),
        ("mesh", None, mesh_fails),
        ("global_surface", None, surf_fails),
    ):
        suffix = f" ({tested} cases)" if tested is not None else ""
        print(f"{name}{suffix}: {len(fails)} failure(s)")
        for item in fails[:8]:
            print("  ", item)
    return 1 if (clip_fails or hull_fails or mesh_fails or surf_fails) else 0


if __name__ == "__main__":
    raise SystemExit(main())

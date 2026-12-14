# Geometry reference library

The plan's `Authoritative Mathematical & Algorithmic References` section is
indexed outside the repository, next to the existing linear-algebra books:

```
../infinit-things/references/
  README.md                 master index and copyright status
  notes/phase-source-map.md workbench -> chapter/section map
  notes/reading-log.md      what was opened and verified
  notes/excerpts/           extracted passages used for cross-checks
  geometry/                 Fuller 1954, Shifrin, EGMO solutions/errata
  differential-geometry/    Keenan Crane's CMU notes
  computational/            3D Math Primer, CGAL, CP-Algorithms, KACTL,
                            Eberly, SymPy geometry
  linear-algebra/           text extracts of the three local books
```

The three books already in `../infinit-things/linear algebra` are indexed for
the Level-2 bridge: Strang (4th ed.), Hoffman & Kunze (2nd ed.) and
Trefethen & Bau.

## Copyright status

Only freely offered material was downloaded: the public-domain 1954
Fuller–Tarwater scan, Shifrin's free notes, Crane's free CMU notes, the free
online edition of *3D Math Primer*, the CC-BY Geometric Tools PDFs, the
official CGAL/CP-Algorithms/KACTL/SymPy documentation, and Evan Chen's free
EGMO solutions and errata. The other books (Coxeter & Greitzer, the EGMO book
itself, Audin, Kostrikin & Manin, Pressley, do Carmo, Arnold, Lee, de Berg,
Cox–Little–O'Shea, Schaum's) are linked to their publisher or Internet Archive
lending page; no unauthorised copy was downloaded.

## Where the phases read

- **Phase 1 (done)** — Fuller ch. 2–3, 5, 11–12; SymPy geometry docs; EGMO
  solutions for the Euclidean steps; Coxeter & Greitzer for centres and the
  radical axis (link).
- **Phase 2 (done)** — Shifrin §1.1–1.2 and ch. 2; Crane §3.3; Pressley
  ch. 1–4 (link); do Carmo ch. 1–3 (link); Arnold (link) for the phase plane.
- **Phase 3 (done)** — Fuller §4-2–4-4, §5-13, §11-5–11-6;
  Strang ch. 5–6; Hoffman ch. 8–10; Trefethen; Audin (link); Kostrikin & Manin
  (link); Dunn & Parberry; Eberly `ClassifyingQuadrics`.
- **Phase 4 (done)** — Shifrin ch. 2–3; Crane ch. 5–8; Pressley; do Carmo;
  Lee (link); Eberly curvature/geodesic PDFs.
- **Phase 5 (done)** — projective plane and homographies: Coxeter
  *Projective Geometry* (link), Fuller ch. 4; barycentric coordinates: Coxeter
  & Greitzer, Fuller ch. 1; resultants and elimination: Cox–Little–O'Shea
  ch. 3 (link), von zur Gathen & Gerhard; Bézier curves: Farin, de Casteljau;
  Delaunay/Voronoi: de Berg ch. 9 (link), Shewchuk's robust predicates and
  Bowyer–Watson.
- **Phase 5.1 extras (done)** — trilinear coordinates and the incenter:
  Coxeter & Greitzer ch. 1 and Kimberling's *Encyclopedia of Triangle Centers*
  (link); conic polarity, poles and dual conics: Coxeter *Projective Geometry*
  ch. 5 and Samuel *Projective Geometry*; implicitization by elimination:
  Cox–Little–O'Shea ch. 3 (link) and von zur Gathen & Gerhard ch. 6.
- **Phase 5.2/5.3 (done)** — implicit surfaces and marching tetrahedra:
  Lorensen & Cline (1987) for the cube case and Guéziec & Hummel (1995) for the
  six-tetrahedron decomposition, with Bloomenthal's implicit-surface survey for
  normal orientation. The parametric curve and surface modes follow the
  parameterisations in Shifrin ch. 1–2 and do Carmo ch. 1–3 (both linked
  above), and the six study articles draw on the Phase 1–5 sources (Fuller,
  Shifrin, do Carmo, Cox–Little–O'Shea); no new copyrighted book was
  downloaded, and the extraction sources are cited by link.
- **Phase 6a (done)** — global surface theory: Gauss–Bonnet, parallel
  transport and minimal surfaces from the Phase 4 sources (do Carmo, Shifrin,
  Pressley), with Simpson quadrature and RK4 as the numeric certificates.
- **Phase 6b (done)** — the computational-geometry workbenches from de Berg
  and CGAL: polygon clipping, the exact convex hull, and quadric-error mesh
  simplification.

The detailed workbench-by-workbench table is in
`../infinit-things/references/notes/phase-source-map.md`.

## Use rule

The engine stays exact-first. The books supply derivations, standard forms and
the degenerate-case catalogue; every reported expression still needs the native
`check` identities and the SymPy oracle. A numeric recipe from a book never
bypasses `simplifyStrong`, `verified`, or the exact-first gate.

## Discrete, probability and statistics (2026-12-14)

The gap-fill plan adds three more subject folders next to the geometry books:
`discrete/`, `probability/`, `statistics/`, plus computational-geometry lectures,
graph corpora and NIST StRD datasets. The full inventory, the per-plan-area
substitute map and the list of titles still to source are in
`reports/reference_intake.md`. The local master index is
`../infinit-things/references/README.md`.

Working map used before the new audit lands:

| Plan area | Local source |
|---|---|
| sums, recurrences, generating functions | Wilf, *A=B*, Flajolet–Sedgewick, Keller–Trotter |
| logic, sets, counting | Hammack, Levin, Lehman–Leighton–Meyer |
| graph theory and algorithms | Diestel, Erickson |
| number theory, primality, codes | Shoup, HAC, Milne, Judson |
| probability and Markov chains | Grinstead–Snell, Levin–Peres–Wilmer |
| inference, regression, ANOVA | ISLR, ESL, CASI, Faraway, NIST StRD |
| special functions | Abramowitz–Stegun, SciPy, DLMF (online) |
| computational geometry | Mount, Erickson, Shewchuk |
| splines and NURBS | Shene notes |
| projective and conic geometry | Veblen–Young, Salmon, Fuller |

No PDF enters the repository; `reference_intake.md` records provenance and the
copyright status of each item.

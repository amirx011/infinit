# Reference intake — discrete, probability/statistics, geometry

Scope: the reference list in `Downloads/INFINIT_DISCRETE_STATS_GEOMETRY_PLAN.md`
(section **Reference books**) against what is available locally. The PDFs live
outside the repository, in `~/Desktop/infinit-things/references/`, and are never
committed or shipped.

Date: 2026-12-14. Plan version: the 344-line draft handed over on the same day.

## 1. Environment and data

Installed or refreshed for this plan:

| Item | Version / location | Used by |
|---|---|---|
| `scipy` | 1.18.1 | `scipy.stats` oracles for distributions, tests, regression |
| `networkx` | 3.7 | graph oracles (traversal, MST, shortest paths, flow, colouring) |
| `numpy` | 2.5.5 | pulled in by SciPy; oracle arrays |
| `sympy` | 1.14.0 | existing exact oracle |
| `infinit-study` | `~/Desktop/infinit-study` (private clone) | Phase 3.2 study articles |

Graph and dataset corpora, downloaded from the publishers:

| Corpus | Files | Location |
|---|---|---|
| NIST StRD linear regression | 11 datasets (`Norris`, `Pontius`, `NoInt1/2`, `Filip`, `Longley`, `Wampler1–5`) | `datasets/nist_strd/` |
| NIST StRD ANOVA | 10 datasets (`SiRstv`, `SmLs01–09`) | `datasets/nist_strd/` |
| SNAP graphs | `facebook_combined`, `wiki-Vote`, `ca-GrQc` | `graphs/` |
| DIMACS colouring | `myciel3/4`, `queen8_8`–`queen16_16`, `fpsol2.i.1–3` | `graphs/coloring/` |

The NIST files carry their certified values, so they serve as regression and
ANOVA certificates without a book. Small graphs are enough for the native tests;
the SNAP files are for scale and for the flow/traversal traces.

## 2. Local library

Page counts and the size of the extracted text layer are from `pdfinfo` and
`pdftotext`; "text" means the PDF is searchable, which is what the workbench
needs.

### Discrete mathematics

| File | Pages | Text | Source / status |
|---|---:|---:|---|
| `Wilf_generatingfunctionology.pdf` | 231 | 423 KB | author, free |
| `Petkovsek_Wilf_Zeilberger_A_eq_B.pdf` | 217 | 386 KB | author (Rutgers), free |
| `Flajolet_Sedgewick_Analytic_Combinatorics.pdf` | 826 | 2.1 MB | authors, free |
| `Shoup_Computational_Number_Theory.pdf` | 598 | 1.3 MB | author, free |
| `Handbook_of_Applied_Cryptography.pdf` | 673 | 2.0 MB | authors, free (chapter PDFs merged) |
| `Diestel_Graph_Theory.pdf` | 428 | 1.0 MB | author's free preview chapters merged |
| `Judson_Abstract_Algebra_Theory_and_Applications.pdf` | 366 | 770 KB | free (Judson) |
| `Hammack_Book_of_Proof.pdf` | 380 | 807 KB | free (Hammack, 3rd ed.) |
| `Levin_Discrete_Mathematics_Open_Introduction.pdf` | 414 | 712 KB | free (Open Textbook) |
| `Lehman_Leighton_Meyer_Mathematics_for_Computer_Science.pdf` | 1048 | 1.7 MB | free (MIT 6.042) |
| `Keller_Trotter_Applied_Combinatorics.pdf` | 393 | 741 KB | free (Keller–Trotter) |
| `Milne_Algebraic_Number_Theory.pdf` | 166 | 371 KB | author, free |

### Probability

| File | Pages | Text | Source / status |
|---|---:|---:|---|
| `Grinstead_Snell_Probability.pdf` | 518 | 1.0 MB | free (GNU FDL) |
| `Levin_Peres_Wilmer_Markov_Chains_Mixing_Times.pdf` | 461 | 1.0 MB | authors, free |
| `Devroye_Non_Uniform_Random_Variate_Generation.pdf` | 857 | 1.3 MB | author, free (chapter PDFs merged) |

### Statistics

| File | Pages | Text | Source / status |
|---|---:|---:|---|
| `James_ISLR.pdf` | 441 | 961 KB | authors, free (statlearning.com) |
| `Hastie_ESL2.pdf` | 764 | 1.8 MB | authors, free |
| `Efron_Hastie_CASI.pdf` | 493 | 919 KB | authors, free |
| `Faraway_Practical_Regression_and_ANOVA.pdf` | 213 | 390 KB | author, free |
| `Abramowitz_Stegun_Handbook.pdf` | 1060 | 3.1 MB | Network Theory Ltd verbatim-copy edition, text layer present |

### Computational geometry and modelling

| File | Pages | Text | Source / status |
|---|---:|---:|---|
| `Mount_Computational_Geometry_Lectures.pdf` | 221 | 610 KB | free course notes (UMD CMSC 754) |
| `Erickson_Algorithms.pdf` | 472 | 991 KB | author, free |
| `Shewchuk_Robust_Predicates.pdf` | — | — | author, free (converted from PS) |
| `geometry/shene-nurbs/` | 97 HTML pages | n/a | free course notes (Michigan Tech) |

### Geometry (already present)

Fuller–Tarwater 1954 (public domain), Shifrin, Crane, EGMO solutions/errata,
Salmon *Treatise on Conic Sections*, Veblen–Young *Projective Geometry* vol. 1,
plus the three linear-algebra books in `infinit-things/linear algebra`.

## 3. Coverage against the plan

The plan's own rule is that a book supplies derivations and the standard-form
catalogue; the exact gate and the oracle still decide every answer. Where a
listed book is missing but a local one covers the same ground, the local book is
the working source and the missing title is only a cross-check.

| Plan area | Working source now | Still missing (cross-check only) |
|---|---|---|
| Sums, recurrences, generating functions | Wilf, *A=B*, Flajolet–Sedgewick, Keller–Trotter, LLM ch. 1–5 | Graham–Knuth–Patashnik, *Concrete Mathematics* |
| Logic, sets, relations, counting | Hammack, Levin, LLM | Rosen; Huth–Ryan (SAT) |
| Graph algorithms | Diestel (theory), Erickson (algorithms), Mount (geometry) | Cormen; West; Bondy–Murty |
| Number theory and primality | Shoup, HAC, Milne | Niven–Zuckerman–Montgomery; Crandall–Pomerance |
| Groups, rings, fields, coding | Judson (incl. coding-theory chapter) | Dummit–Foote; Gallian; MacWilliams–Sloane |
| Probability and conditional probability | Grinstead–Snell | Blitzstein–Hwang; Ross *A First Course* |
| Markov chains, hitting times | Levin–Peres–Wilmer | Norris; Ross *Probability Models* (queues, renewal) |
| Statistical inference, power | ISLR, ESL, CASI | Casella–Berger; Wasserman; Lehmann |
| Regression, ANOVA, diagnostics | Faraway, ESL, NIST StRD | Kutner et al. |
| Categorical data | Faraway (partial), SciPy oracle | Agresti |
| Distribution formulae and special functions | A&S (text), SciPy source, DLMF online | Johnson–Kotz; Press *Numerical Recipes* |
| Computational geometry | Mount, Erickson, Shewchuk | de Berg; O'Rourke; Preparata–Shamos |
| NURBS and splines | Shene notes (Cox–de Boor, knot insertion, NURBS) | Piegl–Tiller; Farin; de Boor |
| Projective and conic geometry | Veblen–Young, Salmon, Fuller | Coxeter *Introduction to Geometry*; Hartley–Zisserman |
| Surface theory and geodesics | Shifrin, Crane, Eberly notes | Pressley; do Carmo; Gray et al. |
| Riemannian metrics, Ricci, scalar | Eberly `RiemannianGeodesics` (partial) | Lee, *Introduction to Riemannian Manifolds* |
| Algebraic curves, Gröbner, resultants | (none locally) | Cox–Little–O'Shea |

Consequences for sequencing:

- Phase 0 and Phase 1 need **no new book**; the audit reads code, and the
  fixes are pinned by tests and the existing oracle.
- `discrete_genfunc`, `discrete_binomial_sums`, `discrete_recurrence` are fully
  covered by Wilf/*A=B*/Flajolet–Sedgewick.
- `discrete_group`, `discrete_ring_field`, `discrete_coding` are covered by
  Judson; Dummit–Foote would only add a second worked-example source.
- `prob_markov` state classification and absorption are covered by
  Levin–Peres–Wilmer; queues and renewal theory (`prob_queue`,
  `prob_poisson_process`) are the one probability gap that no local book fills.
- `prob_regression_multiple` and `prob_anova` can start from Faraway + NIST;
  Kutner is the reference for the diagnostics chapter and the exact ANOVA table
  layout.
- `geom_riemann_metric` is the weakest area: Eberly's note covers the geodesic
  equations on a metric, not Ricci/scalar. Lee is the one geometry book that
  materially changes the implementation notes.
- B-spline/NURBS can be implemented from Shene; Piegl–Tiller is the
  algorithm-level authority for degree elevation and knot insertion edge cases.
- `geom_groebner` and `geom_algebraic_curves` should stay deferred until
  Cox–Little–O'Shea is available, because the elimination and multiplicity
  conventions are easy to get subtly wrong.

## 4. Books to source

Only the titles below are not local. Everything else in the plan's two main
lists is either present or has a working local substitute.

**Highest value (changes what can be implemented well):**

1. Graham, Knuth, Patashnik — *Concrete Mathematics* — recurrence and binomial
   identity tables; the canonical cross-check for Phase 1 `discrete_recurrence`
   and Phase 2 `discrete_genfunc`.
2. Casella, Berger — *Statistical Inference* — power, sufficiency, interval
   derivations for `prob_ztest`/`prob_ttest`/`prob_ci`/`prob_power`.
3. Kutner et al. — *Applied Linear Statistical Models* — ANOVA table, multiple
   regression diagnostics, VIF, prediction intervals.
4. de Berg et al. — *Computational Geometry* — degeneracy catalogue for hull,
   Delaunay/Voronoi, sweep line, triangulation.
5. Lee — *Introduction to Riemannian Manifolds* — Ricci and scalar curvature,
   geodesic equations for an abstract metric.
6. Hartley, Zisserman — *Multiple View Geometry* — DLT, homography
   decomposition, projective 3D for `geom_projective_adv`.
7. Piegl, Tiller — *The NURBS Book* — knot insertion, degree elevation, rational
   basis algorithms.
8. Pressley or do Carmo — *Elementary Differential Geometry* /
   *Differential Geometry of Curves and Surfaces* — second source for the
   surface and geodesic workbenches.

**Useful second sources (not blocking):**

9. Ross — *Introduction to Probability Models* — queues, renewal, Poisson
   process.
10. Cormen et al. — *Introduction to Algorithms* — graph algorithm presentation
    and trace conventions.
11. Dummit, Foote — *Abstract Algebra* — group/ring worked examples and coding
    theory.
12. Rosen — *Discrete Mathematics and Its Applications* — curriculum ordering
    and exercise sets.
13. Blitzstein, Hwang — *Introduction to Probability* — conditional-probability
    intuition and examples.
14. Coxeter — *Introduction to Geometry* — classical, projective and
    non-Euclidean synthesis.
15. Niven–Zuckerman–Montgomery or Ireland–Rosen — number-theory reference.
16. Crandall, Pomerance — *Prime Numbers* — Miller–Rabin and Pollard-rho
    analysis.
17. Agresti — *Categorical Data Analysis* — proportion tests, Fisher, logistic.
18. Johnson, Kotz, Balakrishnan — *Univariate Distributions* — distribution
    definitions and moment tables.
19. Press et al. — *Numerical Recipes* — special-function evaluation recipes.
20. O'Rourke — *Computational Geometry in C*; Edelsbrunner — *Geometry and
    Topology for Mesh Generation*; Farin — *Curves and Surfaces for CAGD*;
    de Boor — *A Practical Guide to Splines*; Cox–Little–O'Shea — *Ideals,
    Varieties, and Algorithms*; Huth–Ryan — *Logic in Computer Science*.

The last group can wait until its topic is scheduled. If a title cannot be
obtained, the report for that topic will name the chapter that was needed and
the substitute that was used instead.

## 5. Format and intake rules

- PDF with a text layer is strongly preferred; a readable scan is usable but
  slow. EPUB/DjVu is a last resort.
- Any edition is acceptable. The workbench map cites chapter and section title,
  never a page number, so a different printing does not break the reference.
- Drop files in `~/Desktop/infinit-things/references/<subject>/` with
  `Author_Title.pdf` naming. Subjects: `discrete/`, `probability/`,
  `statistics/`, `geometry/`, `computational/`, `differential-geometry/`.
- The intake is recorded here; per-workbench "book + chapter actually used"
  notes go in `notes/phase-source-map.md` (or a discrete/statistics companion)
  as each topic lands.
- Nothing from this folder is committed, packaged, or served. Only short
  quotations and derived formulae enter the repository.

## 6. Provenance notes

- Wilf and *A=B*: the UPenn host returns 403 to command-line clients; the copies
  came from the Internet Archive snapshot and the Rutgers author mirror
  respectively.
- Diestel: the author publishes preview chapters; the local file is those
  chapters merged in reading order.
- HAC: the author publishes chapter PDFs; merged into one file.
- Devroye: author's per-chapter PDFs, merged.
- Abramowitz–Stegun: the Network Theory Ltd verbatim-copy edition (copying and
  distribution permitted with the notice preserved), 1060 pages, text layer
  present. The earlier UBC scan was image-only and was replaced.
- Veblen–Young and Salmon: public-domain scans from the Internet Archive.
- NIST StRD: the `.dat` files were taken from the `LINKS/DATA` paths of each
  dataset page; the ANOVA files are at `anova/<name>.dat` and the regression
  files at `lls/data/LINKS/DATA/<name>.dat`.
- SNAP and DIMACS: direct downloads from the Stanford SNAP and CMU COLOR
  instance pages.

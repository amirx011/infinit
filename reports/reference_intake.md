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
| `Graham_Knuth_Patashnik_Concrete_Mathematics.pdf` | 692 | 1.4 MB | supplied by the owner; 2nd ed., scan + OCR |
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
| `Casella_Berger_Statistical_Inference.pdf` | 686 | — | supplied by the owner; 2nd ed., image-only scan (no text layer) |
| `Kutner_Applied_Linear_Statistical_Models.pdf` | 1415 | 3.3 MB | supplied by the owner; 5th ed., OCR |
| `James_ISLR.pdf` | 441 | 961 KB | authors, free (statlearning.com) |
| `Hastie_ESL2.pdf` | 764 | 1.8 MB | authors, free |
| `Efron_Hastie_CASI.pdf` | 493 | 919 KB | authors, free |
| `Faraway_Practical_Regression_and_ANOVA.pdf` | 213 | 390 KB | author, free |
| `Abramowitz_Stegun_Handbook.pdf` | 1060 | 3.1 MB | Network Theory Ltd verbatim-copy edition, text layer present |

### Differential geometry

| File | Pages | Text | Source / status |
|---|---:|---:|---|
| `Lee_Introduction_to_Riemannian_Manifolds_2ed.pdf` | 447 | 1.0 MB | supplied by the owner; GTM 176, corrected 2nd ed. (2018) |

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

Also supplied: `Hartley_Zisserman_CVPR1999_Multiple_View_Geometry_tutorial.pdf`
(240 slides, 66 KB text). This is the authors' 1999 CVPR tutorial, **not** the
*Multiple View Geometry in Computer Vision* book; it covers the camera model,
the fundamental matrix and two-view geometry at survey depth, but not the DLT
chapter, the 3D reconstruction algorithms or the self-calibration material.

## 3. Coverage against the plan

The plan's own rule is that a book supplies derivations and the standard-form
catalogue; the exact gate and the oracle still decide every answer. Where a
listed book is missing but a local one covers the same ground, the local book is
the working source and the missing title is only a cross-check.

| Plan area | Working source now | Still missing (cross-check only) |
|---|---|---|
| Sums, recurrences, generating functions | Concrete Mathematics, Wilf, *A=B*, Flajolet–Sedgewick, Keller–Trotter | — |
| Logic, sets, relations, counting | Hammack, Levin, LLM | Rosen; Huth–Ryan (SAT) |
| Graph algorithms | Diestel (theory), Erickson (algorithms), Mount (geometry) | Cormen; West; Bondy–Murty |
| Number theory and primality | Shoup, HAC, Milne | Niven–Zuckerman–Montgomery; Crandall–Pomerance |
| Groups, rings, fields, coding | Judson (incl. coding-theory chapter) | Dummit–Foote; Gallian; MacWilliams–Sloane |
| Probability and conditional probability | Grinstead–Snell | Blitzstein–Hwang; Ross *A First Course* |
| Markov chains, hitting times | Levin–Peres–Wilmer | Norris; Ross *Probability Models* (queues, renewal) |
| Statistical inference, power | Casella–Berger (image-only scan), ISLR, ESL, CASI | Wasserman; Lehmann |
| Regression, ANOVA, diagnostics | Kutner, Faraway, ESL, NIST StRD | — |
| Categorical data | Faraway (partial), SciPy oracle | Agresti |
| Distribution formulae and special functions | A&S (text), SciPy source, DLMF online | Johnson–Kotz; Press *Numerical Recipes* |
| Computational geometry | Mount, Erickson, Shewchuk | de Berg; O'Rourke; Preparata–Shamos |
| NURBS and splines | Shene notes (Cox–de Boor, knot insertion, NURBS) | Piegl–Tiller; Farin; de Boor |
| Projective and conic geometry | Veblen–Young, Salmon, Fuller, Hartley–Zisserman CVPR tutorial (survey only) | Hartley–Zisserman book; Coxeter *Introduction to Geometry* |
| Surface theory and geodesics | Shifrin, Crane, Eberly notes | Pressley; do Carmo; Gray et al. |
| Riemannian metrics, Ricci, scalar | Lee, *Introduction to Riemannian Manifolds*; Eberly `RiemannianGeodesics` | — |
| Algebraic curves, Gröbner, resultants | (none locally) | Cox–Little–O'Shea |

Consequences for sequencing:

- Phase 0 and Phase 1 need **no new book**; the audit reads code, and the
  fixes are pinned by tests and the existing oracle.
- `discrete_genfunc`, `discrete_binomial_sums`, `discrete_recurrence` are fully
  covered by Concrete Mathematics plus Wilf/*A=B*/Flajolet–Sedgewick.
- `discrete_group`, `discrete_ring_field`, `discrete_coding` are covered by
  Judson; Dummit–Foote would only add a second worked-example source.
- `prob_markov` state classification and absorption are covered by
  Levin–Peres–Wilmer; queues and renewal theory (`prob_queue`,
  `prob_poisson_process`) are the one probability gap that no local book fills.
- `prob_regression_multiple` and `prob_anova` are covered by Kutner (diagnostics
  chapter and exact ANOVA table layout) plus Faraway and NIST StRD.
- `geom_riemann_metric` is now covered by Lee ch. 4–5 (connection, curvature,
  Ricci, scalar, geodesics); Eberly's note stays as the numerical cross-check.
  The supplied copy is the corrected 2nd edition with a text layer.
- Casella–Berger is the inference reference but the supplied scan has **no text
  layer** (one byte per page). It can be read page by page; a searchable copy
  would speed up the `prob_estimation`/`prob_power` work but is not blocking.
- The Hartley–Zisserman PDF is the 1999 CVPR tutorial, not the book. It is
  enough for the camera model and two-view epipolar geometry but not for the
  DLT/homography chapter (`geom_projective_adv`) or 3D reconstruction. The book
  remains the one priority-A item still missing.
- B-spline/NURBS can be implemented from Shene; Piegl–Tiller is the
  algorithm-level authority for degree elevation and knot insertion edge cases.
- `geom_groebner` and `geom_algebraic_curves` should stay deferred until
  Cox–Little–O'Shea is available, because the elimination and multiplicity
  conventions are easy to get subtly wrong.

## 4. Books to source

The owner supplied the five priority-A files on 2026-12-14. Four are the right
book and edition:

- Concrete Mathematics, 2nd ed. — complete (692 pdf pages, back cover and
  index), searchable OCR.
- Casella–Berger, 2nd ed. — complete (index ends at printed 660), but the scan
  has no text layer.
- Kutner et al., 5th ed. — complete (index ends at printed 1396), OCR.
- Lee, *Introduction to Riemannian Manifolds*, corrected 2nd ed. (2018) —
  complete (index ends at 437), text layer.

The fifth file, `tutorial.pdf`, is **not** the Hartley–Zisserman book; it is the
authors' 240-slide CVPR 1999 tutorial. It is useful as a companion but does not
replace the book.

**Still worth sourcing:**

1. Hartley, Zisserman — *Multiple View Geometry in Computer Vision* (2nd ed.) —
   the DLT/homography chapter, 3D reconstruction and self-calibration for
   `geom_projective_adv`. Highest-value remaining title.
2. A searchable copy of Casella–Berger (optional; the current scan is readable
   but image-only).
3. Ross — *Introduction to Probability Models* — queues, renewal, Poisson
   process (`prob_queue`, `prob_poisson_process`); the only probability topic
   with no local book.
4. de Berg et al. — *Computational Geometry* — degeneracy catalogue and sweep
   line; Mount covers the algorithms but not the full case analysis.
5. Piegl, Tiller — *The NURBS Book* — degree elevation and rational-basis edge
   cases; Shene covers the normal path.
6. Pressley or do Carmo — second source for surfaces and geodesics.

Everything else in the plan's lists has an adequate local substitute. The
remaining second sources (Cormen, Dummit–Foote, Rosen, Blitzstein–Hwang,
Coxeter, Niven/Ireland–Rosen, Crandall–Pomerance, Agresti, Johnson–Kotz, Press,
O'Rourke, Edelsbrunner, Farin, de Boor, Cox–Little–O'Shea, Huth–Ryan) can wait
until their topic is scheduled. `geom_groebner` and `geom_algebraic_curves`
stay deferred until Cox–Little–O'Shea is available.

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
- Owner-supplied on 2026-12-14: Graham–Knuth–Patashnik 2nd ed. (scan+OCR),
  Casella–Berger 2nd ed. (image-only scan), Kutner et al. 5th ed. (OCR),
  Lee GTM 176 corrected 2nd ed. (text), Hartley–Zisserman CVPR 1999 tutorial
  slides. These were checked for the title page, edition, final index page and
  page-count consistency before being moved into the subject folders; no file
  was incomplete or truncated.

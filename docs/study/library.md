# Study library

The English study library bundled with infinit is one self-contained HTML
file: 65 articles with formulas, worked examples and 12 interactive figures.
It works offline and has no runtime network access.

## Where the source lives

The source is private, in [`amirx011/infinit-study`](https://github.com/amirx011/infinit-study).
The public `infinit` repository keeps only:

- `scripts/common/stage_study_site.sh` — fetches or builds the artifact;
- `scripts/audit/check_study_site.sh` — proves the artifact is the real library;
- `app/assets/study/placeholder.html` — what a public build shows instead;
- this document — the schema and build contract.

The generated `app/assets/study/study_site.html` is never committed. It is
staged before every release build. The library source is private, but the HTML
inside a published APK is plain text and can be extracted; privacy here is a
maintenance boundary, not content protection.

## Building

```sh
git clone git@github.com:amirx011/infinit-study.git
cd infinit-study
npm ci
node build.mjs
```

`build.mjs` inlines React, ReactDOM, htm, the article data and the three.js
scene bundle, and renders every LaTeX formula to MathML with KaTeX. It writes
`index.html` in the clone. When the clone sits next to the app repository, or
`INFINIT_APP_ASSETS` points at `app/assets/study`, it also copies the file
there. A standalone clone only writes `index.html`.

Size caps are enforced by the build: 4 MiB for the whole HTML and 700 KiB for
the three.js scene bundle. `npm run check` runs the scene tests.

## Staging into the app

```sh
# Prebuilt file (normal local development)
INFINIT_STUDY_SITE=/path/to/study_site.html ./scripts/common/stage_study_site.sh

# Build from a local clone
INFINIT_STUDY_REPO=/path/to/infinit-study ./scripts/common/stage_study_site.sh

# Verified release asset
STUDY_REPO_TOKEN=... STUDY_SITE_REF=site-v1.1.0 ./scripts/common/stage_study_site.sh
```

The release path downloads `study_site.html` and `study_site.html.sha256` from
the private repository, verifies the checksum, then copies the file. Without any
of the three sources the script fails: a release must not ship the placeholder.

`STUDY_SITE_REF` is a repository variable in the app repository, not a secret,
so the pinned tag appears in the workflow log and the release notes.
`STUDY_REPO_TOKEN` is a fine-grained token with read-only access to
`infinit-study` and is stored as a repository secret. One-time setup:

```sh
gh variable set STUDY_SITE_REF --body site-v1.1.0 -R amirx011/infinit
gh secret set STUDY_REPO_TOKEN -R amirx011/infinit
```

The publish workflow in `infinit-study` runs on every `site-v*` tag: `npm ci`,
`node build.mjs`, the size/content guard, then a GitHub release with
`study_site.html` and its `.sha256` file.

## Release and tests

Every app release downloads the pinned asset, verifies the SHA-256, stages it
and runs `RELEASE=1 ./scripts/audit/check_study_site.sh` before Flutter builds.
The release notes record the tag and checksum.

In the public repository, and in pull requests, the real asset is usually
absent. `app/test/study_site_test.dart` detects that (no file, or a file below
900 KiB, or the `infinit-placeholder` meta tag) and skips the tests that need
the real library with a clear message. The placeholder test always runs.
`app/test/study_try_expr_test.dart` checks the same content: it reads
`site/articles.json` when the private clone is present, otherwise the article
payload inlined in the staged HTML, and skips when neither exists.

Local `flutter test` therefore shows six skips (the five real-library tests
plus the `tryExpr` check) until the site is staged. On `main` and in releases,
with `STUDY_REPO_TOKEN` available, the full suite runs.

## Content schema

`articles.json` has two top-level arrays:

- `sections[]`: `id`, `title`, `subtitle`, `groups[]` of `{id, title}`;
- `articles[]`: `id`, `section`, `group`, `title`, `subtitle`, `shortAnswer`,
  `shortMath` (`plain`, `pretty`, `latex`), `keyIdeas[]`, `theory[]`,
  `pitfalls`, `examples[]`, `links[]` and an optional `demo`.

Each example has `problem`, `answer`, `answerMath`, `steps[]` and an optional
`tryExpr`. `tryExpr` is the solver expression behind its "Try in Infinit" link.

An article's `demo` block is:

```json
{
  "scene": "surface-tangent",
  "placement": "after-theory",
  "params": { "surface": "saddle" }
}
```

`placement` is `after-theory` or `after-example:<index>`. `params` is passed to
the scene builder and must be JSON-serialisable. Scene ids are validated at
build time; a demo that names an unknown scene fails the build.

## Demo architecture

Every scene is a pure module under `src/scenes/items/` that returns geometry:

```js
{ camera, lines, meshes, points, arrows }
```

The same data is rendered twice:

- at build time, `src/scenes/svg.js` writes a static SVG poster into the
  article. It uses CSS custom properties, so it follows the light and dark
  themes, and it is what a device without WebGL2 sees.
- at runtime, `src/scenes/runtime.js` mounts a three.js scene into the figure.
  It imports three.js only in the inlined scene bundle; the article app still
  renders when that bundle or WebGL2 is missing.

The camera is fitted from the geometry's bounding box, so a scene is described
by its maths rather than by hand-tuned distances. The figure mounts only when it
scrolls near the viewport, renders on demand, and disposes the renderer,
geometries, materials, observers and listeners when the article unmounts.
`prefers-reduced-motion` disables the optional rotation; drag, wheel and the
keyboard-free Reset button still work.

The 12 scenes and their articles:

| Scene | Article |
| --- | --- |
| `surface-tangent` | `geom_surfaces` |
| `frenet-frame` | `geom_curves` |
| `conic-slice` | `geom_conics` |
| `det-volume` | `la_determinants` |
| `matrix-grid` | `la_transformations` |
| `span-plane` | `la_vector_spaces` |
| `projection` | `la_inner_products` |
| `phase-portrait` | `systems` |
| `damped-orbit` | `second_order` |
| `solid-revolution` | `integral` |
| `slope-field-3d` | `first_order` |
| `geodesic` | `geom_geodesics` |

## Routes and app parameters

- `#/` — home.
- `#/section/<id>` — one shelf.
- `#/article/<id>` — one article.
- `?article=<id>` — fallback used by the Android chooser, which may drop a
  `content://` URI fragment.
- `?theme=dark|light` — initial theme, also written to `localStorage`.
- `?embed=1` — set by the in-app WebView. Only then do worked examples show the
  `infinit://solve?expr=...` link that the app intercepts.
- `infinit://solve?expr=...` — deep link back into the notebook with a seeded
  cell.
- `localStorage` keys `infinit.study.read`, `infinit.study.lastArticle` and
  `infinit.study.scroll:<hash>` store reading progress.

The site is English-only and always left-to-right. It ignores the app locale, so
article text, section names and references stay identical in every app language.

Article IDs are the stable IDs the app used before the migration; do not rename
them without updating links.

## Third-party notices

The app's licence page shows `app/assets/legal/STUDY_NOTICES.txt`, which
reproduces the MIT licence for three.js and React and the Apache-2.0 licence for
htm. KaTeX is used only at build time; its runtime is not distributed.


## Advanced linear algebra workbenches

The private study-library source carries ten advanced linear-algebra articles
whose ids match the public app workbenches; they form the `laAdvanced` group of
the `linearAlgebra` section. In public builds without the private source, the
same topics remain available through the app workbenches and their CustomPaint
diagrams. Each topic has an explanation, default worked example, stable check
keys and a diagram chosen by the catalogue:

| Topic id | Subject | Diagram | Primary reference |
| --- | --- | --- | --- |
| `linalg_complex_hermitian` | Complex inner products, Hermitian and unitary operators | Unit circle with an orthogonal Hermitian eigenbasis and a rotation/reflection pair | Axler, *Linear Algebra Done Right* (4th ed.) Ch. 7; Trefethen & Bau Lectures 4–5, 24–34 |
| `linalg_schur_polar` | Schur and polar decompositions | Invariant-subspace flag, then unit circle → stretched ellipse → rotated ellipse | Golub & Van Loan (4th ed.) §7.1–7.2, §8.6; Higham, “Functions of Matrices” (2005) §7 |
| `linalg_generalized_eigen` | Generalized eigenproblem and QZ | Nested $A$ and $B$ ellipses with a common generalized eigenvector | Golub & Van Loan (4th ed.) §7.7, §8.7 |
| `linalg_jordan` | Jordan canonical form | Shear-plus-scaling grid of a Jordan block with one invariant eigenline | Horn & Johnson, *Matrix Analysis* (2nd ed.) §3.1–3.4 |
| `linalg_preconditioning` | Preconditioning and condition-number geometry | Elongated condition contours collapsing to near-circular contours | Saad, *Iterative Methods* (2nd ed.) Ch. 10 |
| `linalg_krylov` | Krylov subspaces (Lanczos/Arnoldi) | Krylov vectors $v, Av, A^2v$ spanning a growing subspace | Saad, *Numerical Methods for Large Eigenvalue Problems* (2nd ed.) Ch. 6; Trefethen & Bau Lectures 33–37 |
| `linalg_low_rank` | Low-rank approximation and randomized SVD | Singular-value spectrum with the rank-$k$ cutoff | Halko, Martinsson & Tropp (SIAM Review 2011); Trefethen & Bau Lecture 5 |
| `linalg_regularization` | Ill-posed problems and the L-curve | L-curve of residual norm against solution norm with its corner | Trefethen & Bau Lecture 26; Golub & Van Loan §6.1 |
| `linalg_matrix_equations` | Sylvester and Riccati equations in control | Stabilizing vector field of the Hamiltonian flow toward the solution | Bartels & Stewart (CACM 1972, doi:10.1145/361573.361582); Byers (LAA 1987, doi:10.1016/0024-3795(87)90222-9); Golub & Van Loan §7.6.3 |
| `linalg_matrix_functions` | Principal matrix square root and logarithm | Complex plane with unit circle, positive-real branch and negative-real branch cut | Higham, “Functions of Matrices” (2005) §1–2, §4, §7–8; Golub & Van Loan §9.4 |

When the private `infinit-study` checkout is available, these entries map to
the corresponding 65-article library additions; the public workbench pages and
diagrams remain the offline equivalent for public builds.

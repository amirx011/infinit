# Study library

The English study library is hosted separately at <https://amirx011.github.io/infinit-study/> from the public [`amirx011/infinit-study`](https://github.com/amirx011/infinit-study) repository. It is one self-contained HTML page: 65 articles with formulas, worked examples and 12 interactive figures. The `infinit` app does not bundle it; it opens the hosted page directly.

## Where the source lives

The source and built Pages artifact live in [`amirx011/infinit-study`](https://github.com/amirx011/infinit-study). This repository keeps only the client integration:

- `app/lib/src/features/study/study_site.dart` — hosted URL, reader query parameters, navigation allow-list and system-browser fallback;
- `app/lib/src/features/study/pages/study_browser_page.dart` — in-app WebView with load-error fallback and retry;
- `app/lib/src/features/assistant/harness/study_library.dart` — remote `window.STUDY_DATA` loader for conceptual assistant answers;
- `app/test/study_site_test.dart`, `app/test/study_library_test.dart` — URL, navigation, error-filter, retry/cache and fixture tests;
- this document — the schema and build contract.

Nothing from the library ships inside the app or its packages.

## Building and publishing

```sh
git clone https://github.com/amirx011/infinit-study.git
cd infinit-study
npm ci
npm run check
node build.mjs
```

`build.mjs` inlines React, ReactDOM, htm, the article data and the three.js scene bundle, and renders every LaTeX formula to MathML with KaTeX at build time. It writes `index.html` in the clone. The Pages workflow in `infinit-study` runs on every push to `main`: scene checks, build, size and structure guards, then GitHub Pages deploy. Build-enforced size caps are 4 MiB for the whole HTML and 700 KiB for the three.js scene bundle. `npm run check` runs the scene tests.

## Loading and failure handling

- Only HTTP or resource failures on the hosted document path are fatal; a missing favicon, external subresource or Android's missing `isForMainFrame` flag must not replace a loaded library page.
- The in-app error state offers **Try again** (recreate the WebView and reload) and **Open in the system browser**; WebView-unavailable keeps the external-browser fallback.
- The assistant's in-memory library cache stores only a non-empty index, so an offline launch retries on the next turn instead of pinning an empty index for the session.

## Tests

`app/test/study_site_test.dart` checks the public URL, reader query builder, navigation allow-list, main-document error filtering and WebView-unavailable fallback. `app/test/study_library_test.dart` checks remote payload loading and extraction against inline fixtures, retry after an offline failure, and the empty fallback on malformed or unavailable payloads.

## Content schema

`articles.json` has two top-level arrays:

- `sections[]`: `id`, `title`, `subtitle`, `groups[]` of `{id, title}`;
- `articles[]`: `id`, `section`, `group`, `title`, `subtitle`, `shortAnswer`, `shortMath` (`plain`, `pretty`, `latex`), `keyIdeas[]`, `theory[]`, `pitfalls`, `examples[]`, `links[]` and an optional `demo`.

Each example has `problem`, `answer`, `answerMath`, `steps[]` and an optional `tryExpr`, the solver expression behind its "Try in Infinit" link.

An article's `demo` block is:

```json
{
  "scene": "surface-tangent",
  "placement": "after-theory",
  "params": { "surface": "saddle" }
}
```

`placement` is `after-theory` or `after-example:<index>`. `params` is passed to the scene builder and must be JSON-serialisable. Scene ids are validated at build time; a demo naming an unknown scene fails the build.

## Demo architecture

Every scene is a pure module under `src/scenes/items/` returning geometry: `{ camera, lines, meshes, points, arrows }`. The same data is rendered twice:

- at build time, `src/scenes/svg.js` writes a static SVG poster into the article, using CSS custom properties so it follows light and dark themes; it is what a device without WebGL2 sees;
- at runtime, `src/scenes/runtime.js` mounts a three.js scene into the figure. It imports three.js only in the inlined scene bundle; the article app still renders when that bundle or WebGL2 is missing.

The camera is fitted from the geometry's bounding box, so a scene is described by its maths rather than hand-tuned distances. The figure mounts only when it scrolls near the viewport, renders on demand, and disposes the renderer, geometries, materials, observers and listeners when the article unmounts. `prefers-reduced-motion` disables optional rotation; drag, wheel and the keyboard-free Reset button still work.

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
- `?article=<id>` — fallback used by the Android chooser, which may drop a `content://` URI fragment.
- `?theme=dark|light` — initial theme, also written to `localStorage`.
- `?embed=1` — set by the in-app WebView. Only then do worked examples show the `infinit://solve?expr=...` link that the app intercepts.
- `infinit://solve?expr=...` — deep link back into the notebook with a seeded cell.
- `localStorage` keys `infinit.study.read`, `infinit.study.lastArticle` and `infinit.study.scroll:<hash>` store reading progress.

The site is English-only and always left-to-right. It ignores the app locale, so article text, section names and references stay identical in every app language. Article IDs are the stable IDs the app used before the migration; do not rename them without updating links.

## Third-party notices

The hosted study library uses React, ReactDOM, htm and three.js; their notices are maintained in the `infinit-study` repository. The `infinit` app package does not redistribute them. KaTeX is used only at build time; its runtime is not shipped by the site.

## Advanced linear algebra workbenches

The study-library source carries ten advanced linear-algebra articles whose ids match the app workbenches; they form the `laAdvanced` group of the `linearAlgebra` section. The same topics are also available in the app through its workbenches and CustomPaint diagrams. Each topic has an explanation, default worked example, stable check keys and a diagram chosen by the catalogue:

| Topic id | Subject | Diagram | Primary reference |
| --- | --- | --- | --- |
| `linalg_complex_hermitian` | Complex inner products, Hermitian and unitary operators | Unit circle with an orthogonal Hermitian eigenbasis and a rotation/reflection pair | Axler, *Linear Algebra Done Right* (4th ed.) Ch. 7; Trefethen & Bau Lectures 4–5, 24–34 |
| `linalg_schur_polar` | Schur and polar decompositions | Invariant-subspace flag, then unit circle → stretched ellipse → rotated ellipse | Golub & Van Loan (4th ed.) section 7.1–7.2, section 8.6; Higham, “Functions of Matrices” (2005) section 7 |
| `linalg_generalized_eigen` | Generalized eigenproblem and QZ | Nested $A$ and $B$ ellipses with a common generalized eigenvector | Golub & Van Loan (4th ed.) section 7.7, section 8.7 |
| `linalg_jordan` | Jordan canonical form | Shear-plus-scaling grid of a Jordan block with one invariant eigenline | Horn & Johnson, *Matrix Analysis* (2nd ed.) section 3.1–3.4 |
| `linalg_preconditioning` | Preconditioning and condition-number geometry | Elongated condition contours collapsing to near-circular contours | Saad, *Iterative Methods* (2nd ed.) Ch. 10 |
| `linalg_krylov` | Krylov subspaces (Lanczos/Arnoldi) | Krylov vectors $v, Av, A^2v$ spanning a growing subspace | Saad, *Numerical Methods for Large Eigenvalue Problems* (2nd ed.) Ch. 6; Trefethen & Bau Lectures 33–37 |
| `linalg_low_rank` | Low-rank approximation and randomized SVD | Singular-value spectrum with the rank-$k$ cutoff | Halko, Martinsson & Tropp (SIAM Review 2011); Trefethen & Bau Lecture 5 |
| `linalg_regularization` | Ill-posed problems and the L-curve | L-curve of residual norm against solution norm with its corner | Trefethen & Bau Lecture 26; Golub & Van Loan section 6.1 |
| `linalg_matrix_equations` | Sylvester and Riccati equations in control | Stabilizing vector field of the Hamiltonian flow toward the solution | Bartels & Stewart (CACM 1972, doi:10.1145/361573.361582); Byers (LAA 1987, doi:10.1016/0024-3795(87)90222-9); Golub & Van Loan section 7.6.3 |
| `linalg_matrix_functions` | Principal matrix square root and logarithm | Complex plane with unit circle, positive-real branch and negative-real branch cut | Higham, “Functions of Matrices” (2005) section 1–2, section 4, section 7–8; Golub & Van Loan section 9.4 |

These entries map to the corresponding 65-article library additions; the app workbench pages and diagrams remain available without opening the hosted site.

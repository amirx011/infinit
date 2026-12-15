
## D-014 — `method` is additive, `type_id` stays
The UI needs the method name, but the classification (`linear_cc`,
`reduction_missing_y`) is already consumed by tests and the app. `method` is a
new additive field with a stable vocabulary (docs/ode_method_selection.md);
`type_id` keeps its meaning.

## D-015 — Non-elementary integrals are kept, not approximated
Variation of parameters now returns the exact `Integral(...)` node with
`closed_form=false` instead of refusing the equation. The candidate is verified
through the algebraic `u_i'` system, which is equivalent by the theorem, so an
unverified answer is still never shown.

## D-016 — Ambiguous classifications accept both methods
Some equations are correctly solved by two documented methods (a Bernoulli
equation that is also separable, `x y' + y = x^3` that is also exact). The
corpus accepts both and the reader keeps its documented order; this is recorded
in `reports/ode_classification.md`, not hidden.

## D-017 — Reduce a whole rational product once, in 128 bits
Multiplying numeric factors pairwise can overflow on an intermediate that the
complete product cancels: `(a/C)^2 * M` is `a^2/C^2` on the way to `a^2/C`.
`Mul` now multiplies every numeric factor (including a power that collapses to
a number) in one 128-bit accumulator and reduces at the end. This keeps the
exact Gram–Schmidt and Cholesky results for ordinary 6x6 integer matrices
without widening `Rational` itself, so the 32-bit ARM build keeps its checked
64-bit path.

## D-018 — Power iteration certifies dominance or refuses
A converged eigenpair is not enough: the topic promises the *dominant* one.
The spectral radius comes from the characteristic polynomial (Durand–Kerner),
and a pair whose magnitude is smaller is refused with
`linalg_power_iteration_not_converged`. A start vector orthogonal to the
dominant eigenvector converges to the next eigenvalue, so every attempt is kept
and the largest magnitude wins.

## D-019 — Entries are int64, the arithmetic decides overflow
The lexer accepts up to 19 digits (the longest in-range int64) and `stoll`
rejects the rest. A 19-digit entry is legal input; whether the *result* fits is
a property of the computation, reported as `integer_overflow`. This is what the
near-2^63 tests in BUG_HUNT_AND_FIX_PLAN.md §5 need.

## D-020 — Numeric certificates are compared in the field they live in
A numeric diagonalisation stores decimal `P` and `P^{-1}` and complex
eigenvalues. Its certificates (`A P = P D`, `P D^k P^{-1} = A^k`) are checked
in complex arithmetic with a tolerance, and the displayed product is built from
the complex factors. Exact work keeps `matricesEqual`; the two paths never
pretend to be the same check.

## D-021 — A refused topic reports no checks
A topic result with `ok = false` carries an error code, a detail and an empty
`checks` array. A "verified" result therefore always has every check passing.
This replaces the old behaviour where a topic could be refused (or could
present a different quantity) and still list a failing check, which the app
could not distinguish from a wrong answer.

## D-022 — A topic answers the question it names, or refuses
`transcendental` reports the Taylor polynomial. When `f` has no expansion about
`a` (x^2 ln x about 0) it refuses with the Taylor error instead of substituting
the antiderivative into `solution`. The same rule retired
`check.every_equilibrium_is_hyperbolic` in `local_linearization`: a property of
the problem is reported in the detail, never as a failing check.

## D-023 — Printed eigenfunction expansions use a canonical sign
A finite-difference eigensolver returns each eigenvector up to sign, which made
the printed coefficient table of `bvp_nonhomogeneous` reconstruct to the wrong
series. The mode is now normalised so its first nonzero grid value is positive,
so `sum c_n sin(n pi (x-a)/L)` is the printed answer. Eigenvalues from that
solve are approximations of order `(n pi h)^2`; the corpus tolerance grows with
`n`, and the solution itself is compared against the exact BVP solution.

## D-024 — Irrational constants in a printed solution stay exact
`pde_separation` printed `sqrt(A/C)` as a six-digit rational, so the displayed
solution did not satisfy its own PDE. Any irrational factor that the engine can
keep symbolic is kept symbolic (`sqrt(2)/2`, `1 +- sqrt(2)`); a decimal is only
printed where the value is genuinely numeric (a finite-difference result, a
quadrature).

## D-025 — A check may not pass because its probe failed
`check.table_check`, `check.domain` and `check.transform_pair` reported
`ok = true` when the numeric probe could not confirm the transform. The answer
is still returned, but the check now reports `ok = false` and `verified` is
false, which is what the app shows as "unconfirmed".

## D-026 — A resonance is not automatically a logarithm
At a regular singular point whose indicial roots differ by an integer, the
smaller root's recurrence has a zero denominator at the resonant index. A
logarithm is required only when the numerator there does not vanish; when it
does, the coefficient is free, zero is a valid choice, and a second log-free
series exists (the half-order Bessel equation). The engine tests the numerator
first and reports both series with `closedForm = true` when it vanishes.

## D-027 — A Frobenius answer is presented from its lowest power
`series_frobenius` computes the larger root's series first, because that
recurrence can never fail, but presents the smaller root's series as `y1`
whenever it exists. The printed answer therefore starts at the lowest power,
which is what `test_regression.cpp` has always required; the larger-root series
is `y2`, and the reduction-of-order form replaces it when a logarithm is
needed.

## D-028 — The LaTeX parser has a nesting bound
A run of nested groups (`\frac{` repeated twenty thousand times) overflowed the
parser stack and took the process down. `Parser` now counts group depth and
refuses past 300 levels with `bad_latex`; 99 nested `\frac` still convert. The
bound is a property of the converter, not of the recognizer, so a hand-typed
expression is limited the same way.

## D-029 — The dependent variable is the base of a derivative
`dependsOn` treats `y''` as an independent jet variable, so "the first symbol
the expression depends on" picked a parameter as the dependent variable of
`y'' = c`. `derivativeBase` in `parse.cpp` returns the symbol under the
outermost derivative instead, and both branches of `parseWith` use it. Without
this, `solveODE` recursed through `solveMissingDependent` until the stack ran
out.

## D-030 — A reduction that changes nothing is refused
When the missing-`y` or missing-`x` reduction returns the same expression it was
given, the form is not reducible; the solver now refuses with `ode.f16`
("no supported form") instead of calling itself again. This is the second half
of the `y'' = c` fix and covers any future reduction that silently fails.

## D-031 — A numeric parameter outside int64 refuses, it does not wrap
`Rational::fromDouble` cast a `double` to `long long` without a range check;
past 2^63 that is undefined behaviour and could wrap to `INT64_MIN`. Values
above 9e18 now raise `OverflowError`, which the API reports as
`integer_overflow`; values between 2^53 and 9e18 are exact integers and are
kept. `Rational::norm`, unary minus and `abs` use the same check, and the gcd is
computed in unsigned arithmetic so `INT64_MIN` cannot overflow it. The same
guard is applied wherever a `double` becomes an integer parameter
(`clampedInt`, `smartNum`, the rational-snapping helpers).

## D-032 — The C ABI always returns valid UTF-8
Parsing is byte-oriented, so a malformed byte in the request could be echoed
back (an interpreted variable name, for instance) and `jsonDecode` on the client
would fail. Every response now passes through `sanitizeUtf8`, which replaces each
invalid byte with U+FFFD.

## D-033 — Periodic wrapping uses `fmod`, never a loop of ±2L
`while (x <= -L) x += 2*L` never terminates once `|x|` is large enough that
adding 2L is lost to rounding (`x = 1e308`). `wrapPeriodic` reduces with
`std::fmod` and a single correction, and all three sites in `pde_series.cpp`
use it.

## D-034 — A matrix is refused before its entries are parsed
`parseMatrixText` built the whole matrix and checked the size afterwards, so a
ten-thousand-entry request cost a full parse (0.4 s release, 11 s under ASan)
before being refused. The row and column limits are now checked as the matrix is
built, so the cost is proportional to the limit, not the input.

## D-035 — A successful numeric fallback clears the earlier error
`tryNumericSecondOrder` could return `ok = true` while `errorCode` still held
the analytic failure that made the fallback run. A successful result now clears
`errorCode`, `errorParams` and `errorDetail`.

## D-036 — An `EngineError` keeps its code through the ODE solver
`EngineError` derives from `std::runtime_error`, so the generic handler turned
`too_long` and `too_complex` into `ode.f18` ("analysis error"). `solveODE` now
catches `EngineError` first and reports its own code with the detail as `p0`.

## D-037 — The solve library reuses the settings store
Recent and favourite problems are two JSON string keys (`library_recent`,
`library_favorites`) in the existing settings file, not a second store. The
loader keeps every valid row and drops a damaged one, so a hand-edited file
cannot stop the app from starting. Entries are deduplicated by
`page + input`, so opening the same problem again moves it to the top instead
of adding a duplicate; the history is capped at 12 and favourites are not.

## D-038 — The math input previews synchronously
`MathInputField` parses its text through the synchronous `solve` entry point
after a 320 ms debounce. A parse of one expression costs microseconds, while an
isolate round-trip per keystroke costs far more and leaves a 60-second timeout
timer behind in widget tests. The preview is an aid only: a failed parse leaves
the typed text visible and never blocks solving.

## D-039 — The ODE response reports the requested variable
`docs/api.md` promises `variable` on every answer, but `solveODE` never copied
`opt.x` into the result. The API handler fills it after the solve instead of
threading it through every solver branch; an empty field is always wrong there,
so the fallback cannot mask a real value.

## D-040 — `field` keeps its own response envelope
The direction-field request answers with the sampled grid (`rhs`, `slopes`,
`curves`) rather than a solution, so the shared contract validator would reject
every valid field answer. `contract.py` validates `field` against a dedicated
schema, including `rows`/`cols` agreement, `null` slopes and equal-length curve
arrays; the prose contract in `docs/api.md` does the same.

## D-041 — Ten UI languages use catalogue keys, not engine prose
The engine only writes `en`/`fa` sentences. `title_key`/`note_key` and
`name_key`/`detail_key` are the contract for the other ten languages, and the
`lang` request field only selects the raw fallback. Docs now say so, and the
`type_fa`/`type_en` fields are marked deprecated instead of being removed,
because older clients still read them.

## D-042 — The README does not promise a model download
The plan allows a network call for an optional, user-started model download,
but no download exists: `libmathrecog` and its model directory are provisioned
at build time, and the model-manager screen is still a flagged preview. The
README therefore describes that provisioning and avoids advertising a download
button the app does not have. Release packaging of the recogniser is logged as
AN-014. **Superseded by D-049**: 1.0.9 ships the model inside every bundle and
the in-app manager installs further packages on request.

## D-043 — The Flutter badge stays at the CI-pinned version
`README.md` advertises Flutter 3.47 and `3.47.8 or newer`, while the local
toolchain is 3.50.0. `.github/workflows/ci.yml` and `release.yml` both pin
3.47.8, so the badge and build requirement describe the supported floor, not
the developer machine. Changing them to 3.50 would contradict the release
workflow and was rejected.

## D-044 — The in-app text-size menu stops at 125%
> **Superseded by D-081.** The menu now reaches 200% and the labels exist in
> all six catalogues; the text below records why the option was deferred.

`kTextScaleOptions` is `[0.9, 1.0, 1.12, 1.25]`. A 200% in-app option needs
two new labels in twelve catalogues and per-screen layout work; the plan's
200% check is already covered at system level by `app/test/a11y_test.dart`.
`HUMAN_CHECK_UX.md` task 4 was corrected to test the 125% option that exists,
and AN-006 records the menu gap as a follow-up rather than an untested claim.

## D-045 — The app registers its own licence
Flutter's `LicenseRegistry` only carries package licences, so the About →
licences page never showed Apache-2.0 for Infinit Lab itself. `NOTICE` and
`THIRD_PARTY_NOTICES.md` were added, `LICENSE` is bundled as
`app/assets/legal/LICENSE`, and `registerAppLicence()` adds it at startup.
`check_license.sh` fails if any of those links disappear.

## D-046 — Artifact version drift is a warning outside release
The owner's `release/infinit-lab-1.0.6-android-fa.apk` is local, ignored and
older than `pubspec.yaml`. A normal test run must not go red because of a stale
local build, so `check_artifacts.sh` warns by default and release CI calls it
with `--strict`. The artifact was not deleted (owner's file, AN-016).

## D-047 — Fuzz and full route flows are opt-in
`fuzz_api.sh` needs the clang ASan build and 30–60 minutes, and the full route
matrix duplicates `flutter test`; both are too expensive for every commit.
They are wired behind `INFINIT_FUZZ_SECONDS` and `INFINIT_FULL_AUDIT`, and the
measured fuzz session is kept in `reports/fuzz_asan.log`.

## D-048 — Goldens are generated with the CI-pinned Flutter
Flutter 3.47.8 and 3.50.0 shape the same Arabic/Persian home text about 0.1%
differently in eight RTL images. The golden matrix is a CI contract, and CI and
`scripts/common/run_tests.sh` both use 3.47.8, so the images were regenerated with
3.47.8. Running the goldens with a newer local SDK can show those eight diffs;
that is toolchain drift, not a UI regression, and `AN-017` records it.

## D-049 — The model ships inside the app and the template scanner stays the default
Option 1 of the release choice: the int8 `pix2text-mfr` package (31 MB, MIT) is
bundled on Linux, Windows and Android, so scanning works offline with no first
run download. The measured accuracy is 15.3% exact on the handwriting slice
(`mathrecog_research/reports/BELOW_TARGET.md`), so the template scanner remains
the default reader for ink and the neural reader is used when the templates
cannot produce a parsed, confident reading, or when the reader activates a
package explicitly. `ScanRouter` owns that choice; `ModelStore` owns the files.
The Settings → Models screen is no longer a preview: it lists the built-in
scanner, the bundled package, the optional fp32 package and imports from a
folder, and every listed number is a measured one.

## D-050 — Windows takes ONNX Runtime from the official Python wheel
The GitHub release assets for 1.32.0 answer 404 from this network and the NuGet
package is 184 MB, which timed out here. The official `onnxruntime` wheel for
CPython 3.12/windows-amd64 contains the same `onnxruntime.dll` and is 17 MB.
Only `OrtGetApiBase` crosses the DLL boundary, so the build script writes a
one-symbol `.def`, turns it into `onnxruntime.lib` with the Visual Studio
`lib.exe`, and links against that. Headers come from the pinned `v1.32.0` tag
on jsDelivr. This path cannot be executed on the Linux host; the first Windows
CI job is the verification.

## D-051 — Android takes ONNX Runtime from the Maven AAR
`onnxruntime-android:1.32.0` is published on Maven Central and contains the
arm64-v8a, armeabi-v7a and x86_64 libraries; `onnxruntime-mobile` has no 1.32.0
artifact. `scripts/android/fetch_onnxruntime_android.sh` downloads and unpacks the AAR,
and `scripts/android/build_android.sh` builds `libmathrecog.so` per ABI and stages both
libraries in `jniLibs`. The cost is size: the universal APK grows to 230 MB
because three ORT builds travel in it. Split APKs stay available through
`scripts/android/build_android_apks.sh`.

## D-052 — no bottom dock and no first-run dialog
Phones and narrow desktop windows no longer carry a bottom `NavigationBar`.
Search, settings and home are already in the header, and the hamburger drawer
now opens with Home, All modules and Settings followed by the module tree, so
nothing becomes unreachable. The three-card first-run dialog was removed as
well: the home screen explains itself and the app opens without a modal. This
supersedes the phase-1 navigation choice and the phase-7 first-run cards; the
wide desktop side navigation is unchanged.

## D-053 — drawer-only navigation replaces the wide side rail
The permanent `nav-side` rail is gone at every width. Header + hamburger drawer
is the only navigation; the complete module tree now lives in All modules and
the command palette. The drawer carries destinations (Lab, All modules, Study
library, History, Search, Settings, About) plus quick areas. This supersedes the
last sentence of D-052 ("the wide desktop side navigation is unchanged") and the
three-surface model in D-052's motivation. On phones, inner pages hide the
header settings icon so the page name can be shown in full; Settings remains a
labelled drawer row. Workbench example lists are capped at six chips (D-053 is
the navigation change; the cap is UI-012 in `docs/ui/decisions.md`).

## D-054 — Two-pane is the only workbench layout
Every page that renders a result now uses `TwoPaneWorkbench`, including the
generic `TopicWorkbenchPage` that hosts all 32 linear-algebra workbenches and
the other topic workbenches. The mobile layout is the same page in one column;
there is no second layout to maintain. The matrix editor gained keyboard
navigation and block paste in the same pass.

## D-055 — A board reading travels with its pixels
The handwriting board now hands back `BoardCapture` (raster + `ScanResult`)
instead of a bare PNG. `ScanFlowPage.initialReading` opens the review screen
with that reading, so corrections survive Use, and the overlay boxes still line
up with the pixels. If the strokes changed after the last recognition, the
board omits the reading and the flow recognises the raster again.

## D-056 — The owner is asked before every real design choice
For the geometry campaign the owner asked to be consulted before algorithm or
policy choices, interface/API changes, new dependencies, deletions or rewrites,
user-visible behaviour changes, visual/golden changes and build/release work.
Routine work — tests, regressions, typos, comments, naming, small behaviour-
preserving refactors, fast checks and matching documentation — continues
without a question. This supersedes the "run continuously, do not ask" default
in the skill's autonomy section for this campaign.

## D-057 — The licence guard accepts the About route
Settings does not open `LicencesPage`; About opens `showLicensePage`, which
includes the app's own Apache-2.0 entry registered by `registerAppLicence()`.
`check_license.sh` now accepts either Settings -> `LicencesPage` or About ->
`showLicensePage`, so the requirement is still "a licence page is reachable".
`LicencesPage` remains unused; it is recorded as a dead-UI follow-up rather
than silently deleted. This was the owner's chosen route (fix the guard, not
the Settings UI).

## D-058 — Phase 1 starts with the two-line workbench and a separate scene
`geom_line_2d` ships the full reference table (intersection, angle,
point-to-line distance, foot of the perpendicular and reflection) and refuses
parallel, coincident and degenerate lines with stable error codes. The drawing
arrives through a second graph-mode request, `geom_scene_2d`, so the symbolic
`Result` schema stays free of plotting data; the workbench renders it on
`ResultView`'s Graph tab. The workbench gets its own page index 171 and a link
in the Geometry section home. This was the owner's choice from the Phase 1
options (full table vs intersection only; separate scene vs embedded; new index
vs reused slot).

## D-059 — The Phase 1 reference table is the implementation contract
For the ten remaining Group 0/1 workbenches the algorithm/check table in the
owner's reference plan wins over the earlier per-topic sketches: SSS/SAS/ASA/
AAS/SSA (with the ambiguous case refused as `geom_ambiguous_ssa`), five triangle
centres plus the Euler line, power/polar/radical-axis circle theorems, shoelace
plus monotone-chain hull, section/bisector/homothety, the full solid list, the
three vector products, six line/plane cases, five sphere cases and three
coordinate systems with Jacobians. Every branch ends with independent checks,
so `verified` stays true only while the identities hold.

New request selectors use `givens` (triangle solver), `case` (line/plane,
sphere), `solid` (solids) and `system` (coordinates) rather than `mode`, because
`api.cpp` copies the outer `"mode":"topic"` into `TopicRequest::strs`; a field
named `mode` would collide with it. The 2D scene infers its branch from the keys
present, so the existing two-line request is unchanged, and circle/polygon
outlines are approximated with segment primitives until a circle primitive is
approved. The i18n keys for the capital-letter fields `D`, `E`, `F`, `G` and `R`
use lowercase slugs (`field.d`, `field.r_outer`, ...) because the gap guard only
documents lowercase keys; the request fields keep their mathematical names.

## D-060 — Phase 2 curves stay exact and the scenes stay segment-based
The six Phase 2 workbenches follow the reference plan: `geom_curve_2d_diff`
(parametric/explicit/polar), `geom_osculating_evolute`, `geom_frenet_3d`,
`geom_arc_reparam`, `geom_isoclines` and `geom_phase_geometry`. Every reported
quantity is exact where `simplifyStrong` and `integrate` close the form; when
the arc-length integral has no elementary antiderivative the result sets
`closedForm = false` and reports a labelled `quadratureAdaptive` value instead.
The helix, the straight line and the planar curve are pinned by the exit gate.
`geom_scene_2d` keeps the Phase 1 primitive set (`line`, `segment`, `point`):
curves, evolutes, isoclines and eigenlines are sampled as segments with the
roles `curve`, `evolute`, `isocline`, `field`, `tangent`, `normal`,
`nullcline_x`, `nullcline_y`, `stable` and `unstable`, so the JSON schema and
the painter's geometry stay unchanged. The isocline scene accepts both the
scene-prefixed aliases (`field_f`, `field_p`, `field_q`) and the catalogue
fields (`f`, `p`, `q`), because the workbench sends the latter. The curvature
and torsion profiles are sampled through the existing `sample` mode rather than
re-derived in Dart. `core/src/linalg.cpp` is untouched.

## D-061 — A circle is a primitive, and the phase workbench linearises nonlinear fields
`GeomPrim2D` now has a `Circle` kind that stores the centre and radius, and the
JSON scene emits `{"kind":"circle","x":…,"y":…,"r":…}`. This is an additive
schema change: the painter used to approximate every circle with 96 segments,
which made the primitive count and the zoomed outline wrong. The Flutter model
and painter follow; no existing primitive changed shape. `geom_phase_geometry`
keeps the linear `a/b/c/d` request and adds an optional `f`/`g` + `x0`/`y0`
branch. The point must satisfy `f = g = 0` (else `geom_not_equilibrium`), the
Jacobian is differentiated symbolically and evaluated at that point, and two
extra checks (equilibrium and central-difference Jacobian) run only in the
nonlinear branch. The `phase` scene accepts the same keys and draws the
equilibrium marker. `core/src/linalg.cpp` remains untouched.

## D-062 — `run_tests.sh` re-resolves packages before the Flutter suite
`app/.dart_tool` is not tracked. When the same checkout is tested with two
Flutter SDKs, the stale `package_config.json` points at the other SDK's
framework and the pinned engine fails on missing framework symbols. The script
therefore runs `flutter pub get` with the selected `FLUTTER_BIN` before
`flutter analyze`/`flutter test`. The alternative — committing `.dart_tool` —
was rejected because it is generated state and would pin one machine's paths.

## D-063 — The linear-algebra bridge reads a named transform or a raw matrix
`geom_transform_2d`/`geom_transform_3d` accept either a named operation
(`matrix`, `rotate`, `scale`, `shear`, `reflect`, `translate`; 3D also
axis-angle, Euler with an explicit order, and a quaternion) or the matrix
entries directly, and always report the composed matrix, its determinant, its
inverse when it exists and the image of a probe point. The inverse is checked by
multiplying back to the identity, not by trusting the formula, and a singular
transform is reported with `warning.geom_singular_transform` rather than an
inverse. `geom_conic_classify`, `geom_quadric_classify` and
`geom_quadratic_form` classify through the exact eigenvalues of the symmetric
matrix; when `solvePoly` cannot close the characteristic polynomial they fall
back to a numeric symmetric eigensolver, set `closedForm = false` and emit
`warning.geom_*_numeric_eigenvalues`, and the signature/rank checks still have to
pass. `geom_least_squares_fit` solves the normal equations exactly, refuses
`geom_underdetermined` when the degree exceeds the distinct abscissae and
`geom_singular_normal_equations` when the normal matrix is singular, and
verifies both the normal equations and the orthogonality of the residual.
`core/src/linalg.cpp` is not modified; the bridge lives in
`core/src/geometry_lin.cpp`.

## D-064 — Surfaces are one parametric map, and curvature is exact-first
Every Phase 4 workbench reduces `form=parametric` (`x(u,v), y(u,v), z(u,v)`) and
`form=graph` (`z=f(x,y)`) to the same map before differentiating, so the graph
branch is `(u, v, f(u, v))` and no formula is duplicated. All first and second
derivatives are symbolic; the point `(u0, v0)` is substituted only afterwards,
which keeps `pi/2`, `pi/3` and similar angles exact. `geom_surface_tangent`
reports the unnormalised normal (the tangent plane is written as
`N·(X - r) = 0`), the unit normal and the plane; `geom_first_fundamental` reports
`E, F, G, W = EG - F^2`, the line and area elements and the angle between the
parameter curves; `geom_second_fundamental` reports `e, f, g` and the Weingarten
matrix; `geom_surface_curvature` reports `K = (eg - f^2)/W`,
`H = (eG - 2fF + gE)/(2W)` and the principal curvatures, classified as
`elliptic`, `parabolic`, `hyperbolic` or `planar`. The principal curvatures are
`H ± sqrt(H^2 - K)` accepted only when both Vieta identities verify exactly;
otherwise the workbench sets `closedForm = false` and reports the numeric roots
with `warning.geom_surface_numeric_curvature`. `geom_surface_curves` evaluates
the normal curvature of the direction `cos(theta) r_u + sin(theta) r_v` and the
asymptotic directions of `e + 2ft + gt^2 = 0`. `geom_christoffel` builds the six
symbols from the metric derivatives and verifies both symmetry and metric
compatibility; `geom_geodesics` writes the two equations
`u''^k + Gamma^k_ij u'^i u'^j = 0`, then integrates them with classical RK4 from
`(u0, v0)` in the direction `theta` at the given speed. The path is always
numeric and labelled `closedForm = false` with
`warning.geom_geodesic_path_numeric`; the constant-speed check must stay within
1e-4 relative drift. A zero Gram determinant is refused as
`geom_singular_surface`, an unknown form as `geom_unknown_surface_form`, and a
bad integration parameter as `geom_bad_parameter`.

## D-065 — Phase 5 is exact-first projective, algebraic and computational geometry
`geom_projective_2d` treats a homography as an invertible 3×3 matrix over the
exact field: the determinant and inverse are symbolic, points use `P' = H P`
and lines use `l' = H^{-T} l`, and the four-point cross ratio is recomputed
before and after the map. A singular matrix is refused as `geom_bad_matrix`; a
point whose image has a zero third coordinate is reported as `at infinity` with
`warning.geom_point_at_infinity` rather than as a failure. `geom_barycentric`
solves the 2×2 system for `(beta, gamma)` and sets `alpha = 1 - beta - gamma`,
so the coordinates sum to one by construction; the `case=weights` branch
normalises non-unit weights with `warning.geom_weights_normalized`; the area
ratios and the inside/edge/outside class are verified exactly, and a
zero-area triangle is refused as `geom_degenerate_triangle`.
`geom_resultant_elim` builds the Sylvester matrix from low-to-high
`polyCoeffs`, evaluates its determinant with fraction-free Bareiss elimination,
and checks both `Res(q,p) = (-1)^{mn} Res(p,q)` and the product formula when the
roots are available; the gcd and common roots use exact polynomial Euclid. A
zero polynomial returns a zero resultant and its own check.
`geom_bezier_spline` is arbitrary-degree: the point
and its first two derivatives come from the Bernstein form, subdivision from de
Casteljau, and the arc length from adaptive Simpson on the exact derivative, so
the length is numeric and the result is labelled `closedForm = false` with
`warning.geom_bezier_numeric_length`. `geom_voronoi_delaunay` is exact-rational
Bowyer–Watson: orientation and incircle are exact determinants, circumcentres
are exact, and the Euler counts `T = 2n - 2 - h`, `E = 3n - 3 - h` are checked.
Because the incircle determinant grows like the sixth power of the denominator,
the sites are restricted to integer coordinates in `[-100, 100]` (at most 40
sites) so every `Rational` operation stays inside int64; duplicate, collinear
and non-integer sites are refused. No scene is emitted (`scene: false`); the
five topics are text workbenches. `core/src/linalg.cpp` remains untouched.

## D-066 — Phase 5.2/5.3: software 3D viewer and a geometry study shelf
The owner chose a software 3D viewer over a native 3D dependency, a new
Geometry shelf in the explanations library, and fast gates only (no release
builds). `implicit_3d` is a graph mode, not a topic, so it does not enter
`kTopicCatalog`. The core compiles the parsed expression once (`RealProgram`)
and meshes the zero set with marching tetrahedra: six tetrahedra per cube
around the body diagonal, sign-change interpolation on crossed edges, gradient-
oriented triangle normals, outward winding from the inside-centre, and a hard
triangle cap (`maxTriangles`, default 16,000, ceiling 24,000) with a truthful
`capped` flag. The grid resolution is clamped to `[8, 48]`. Empty windows,
unknown symbols and surfaces that miss the box are refused rather than drawn as
empty pictures. The Flutter viewer is a `CustomPainter` with a fixed isometric
camera, back-to-front depth sort and Lambertian shading; no 3D package is added.
The six study articles are registered in `StudySection.geometry` under four
groups and occupy pages 207–212; `_lastPageIndex` moves to 212. `en` and `fa`
are authored, the ten fallback catalogues stay on the documented gap list, and
`core/src/linalg.cpp` remains untouched. `curve_3d` and `param_surface_3d`,
named in the Phase 5 exit gate but never built, are deferred and recorded as
open items instead of being claimed as done.

## D-067 — Phase 5 completion: parametric 3D curves and surfaces
The owner chose to build the two graph modes that the Phase 5 exit gate named
but the earlier slice had deferred. `curve_3d` takes `input` for `x(t)` and
`y_expr`/`z_expr` for the other coordinates, with `var` (default `t`), `t0`,
`t1` and `samples` (points, clamped to `[16, 2000]`). `param_surface_3d` takes
`input` for `x(u, v)`, `y_expr`/`z_expr` for the other coordinates, `u`/`v`
variable names, `u0`/`u1`/`v0`/`v1`, and `nu`/`nv` (clamped to `[4, 96]`).
Both modes reuse the `plot.*` refusal codes and add `plot.empty_curve`.

The curve keeps a NaN at every undefined sample so the painter breaks the
polyline instead of drawing through a pole. The surface triangulates each quad
whose four corners are finite and computes unit normals from central
differences; a collapsed pole column borrows the average normal of the
neighbouring ring, which recovers the true pole normal. `u_closed` and
`v_closed` are measured by comparing the boundary columns/rows. The output
reuses the implicit mesh shape (`vertices`, `normals`, `indices`, bounds and
counts) so one painter serves both, and the shared `view3d.dart` camera keeps
the curve and surface views aligned. Pages 213 and 214 are linked from the
Geometry home and the relevant study articles; `_lastPageIndex` moves to 214.
The ten fallback catalogues stay on the documented gap list.

## D-068 — Phase 5.1 extras: trilinears, conic duality and implicitization
The three remaining Phase 5.1 extras are added as new `case` branches of the
existing workbenches rather than new topics, so the route table, navigation and
page indices stay unchanged. `geom_barycentric` reports the opposite side
lengths `a, b, c` and the trilinears `(\alpha/a : \beta/b : \gamma/c)` for any
barycentric point; `case=trilinear` normalises homogeneous trilinears by
`a x + b y + c z` and reconstructs the barycentrics and the Cartesian point.
The two exact identities `\alpha = a x` and `a x + b y + c z = 1` are checked,
and equal trilinears return the incenter.

`geom_projective_2d` gains `case=duality`: the conic matrix is symmetrised,
the polar is `C P`, the pole is `C^{-1} l`, and the dual conic is `adj(C)`.
Incidence is checked by `(C P) \cdot (C^{-1} l) = P \cdot l`, the adjugate by
`C^{*} C = \det(C) I`, and the pole by `C P_l = l`; a singular conic is refused
as `geom_bad_matrix`.

`geom_resultant_elim` gains `case=implicitize`: the resultant of `x - x(t)` and
`y - y(t)` with respect to the parameter is the implicit polynomial `F(x, y)`.
It is verified by substituting the parametrisation at several parameter values,
a non-polynomial component is refused as `geom_bad_polynomial`, and a curve
whose resultant vanishes identically is flagged with
`warning.geom_implicitize_degenerate`. No new topic, page or dependency is
introduced; `core/src/linalg.cpp` remains untouched.

## D-069 — Six shipped catalogues; Arabic, Hindi, Japanese, Portuguese, Turkish and Chinese removed
At the owner's request the interface ships six catalogues: `en`, `fa`, `de`,
`es`, `fr` and `ru`. The `ar`, `hi`, `ja`, `pt`, `tr` and `zh` JSON files are
deleted, and every place that enumerated twelve languages is reduced to the
six that remain: the Dart parity list, the Python guard's `ALL_LANGUAGES`, the
English-prose baseline, the UX golden matrix and the screenshot harness. The
Arabic goldens and the two Arabic review images are removed; the matrix now
covers English, Persian and German, and the opt-in screenshot harness uses
Russian in place of Arabic.

`I18n.load` already discovers languages from the asset manifest, so the
settings picker drops the six catalogues without a Dart change. `l10n.dart`
keeps the generic `{'fa', 'ar', 'he', 'ur'}` right-to-left fallback because it
answers script direction for any locale code, not because Arabic ships.
`reports/i18n_gaps.md` now documents 1,380 gaps across four fallback
catalogues; the 30 November localisation audit keeps its historical table with
an update note. No new dependency, API or JSON shape is introduced, and
`core/src/linalg.cpp` remains untouched.

## D-070 — Global surface theory is one workbench with three cases
The remaining surface-theory work ships as a single `geom_global_surface`
topic with `case=gauss_bonnet`, `case=parallel_transport` and
`case=minimal_surface`, because all three share the same surface input
(parametric or graph) and the same parameter rectangle. Gauss–Bonnet is
restricted to closed surfaces and takes the Euler characteristic from the
owner rather than guessing it from the parametrisation; the integral is
two-dimensional Simpson quadrature, so the result is numeric and carries
`warning.geom_gauss_bonnet_numeric`. Parallel transport uses classical RK4 on
the covariant derivative, reports the norm drift and checks the holonomy with a
second independent initial vector. Minimal surfaces keep `H` symbolic, classify
exactly when the simplifier reaches zero, and fall back to an interior grid
sample with `warning.geom_minimal_numeric` when an identity such as
`cosh^2 - sinh^2 = 1` is needed. `buildLocal` keeps its point behaviour and a
new `buildLocalAt`/`buildLocalSymbolic` pair exposes the symbolic coefficients.
No new dependency, JSON shape or API change is introduced, the route table grows
to 36 entries, and `core/src/linalg.cpp` remains untouched.

## D-071 — Polygon clipping is a standalone Sutherland–Hodgman workbench
The first Phase 6b computational-geometry slice ships as its own
`geom_polygon_clip` topic rather than a case of an existing workbench, because
it has two independent polygon inputs and its own checks and errors. The
subject may be concave but must be simple; the clip window must be strictly
convex, since Sutherland–Hodgman is correct only for a convex clip region. Both
inputs are normalized to counter-clockwise order and all crossing points are
computed exactly from the line-line determinant, so the result stays rational
for rational input. A disjoint intersection is a verified empty polygon with
`warning.geom_clip_degenerate`, not an error. The route table grows to 37
entries, page 216 hosts the workbench, and `core/src/linalg.cpp` remains
untouched.

## D-072 — Convex hull and QEM mesh simplification close Phase 6b
The last two computational-geometry workbenches ship as separate topics. The
convex hull uses Andrew's monotone chain with exact orientation signs, removes
duplicates and collinear boundary points, and treats a collinear or coincident
input as a verified degenerate hull with a warning rather than an error. Mesh
simplification uses Garland–Heckbert quadric-error edge collapse on a closed,
consistently oriented triangle mesh with a target face count; every collapse
must satisfy the link condition, preserve the orientation of incident faces and
avoid duplicate faces. The mesh result is inherently numeric, so it sets
`closed_form=false`, warns `warning.geom_mesh_numeric`, and reports the volume
before and after and the maximum collapse error instead of claiming an exact
shape. The route table grows to 39 entries, pages 217 and 218 host the two
workbenches, and `core/src/linalg.cpp` remains untouched.

## D-073 — One list tokenizer keeps exact entries intact
The three list parsers used by the geometry workbenches now share
`geom::listTokens` instead of replacing every parenthesis with a space. The
tokenizer separates on `, ; : [ ]` and whitespace but keeps balanced
parentheses inside a token; unmatched enclosing parentheses are trimmed so
point notation such as `(1, 2)` still yields `1` and `2`. This is safe because
the expression parser has unary functions only, so a comma inside parentheses
is always a list separator in the current grammar. `sqrt(2)`, `pi/3`, `(1,2)`
and `[1,2;3,4]` are covered by regression tests.

## D-074 — Exact hull ordering and honest QEM bounds
The convex hull keeps its exact orientation arithmetic end to end: the
lexicographic sort compares coordinate differences with `signOf`, and the
bounding box and area bound are exact expressions. Sorting by `double` could
treat two distinct rationals as equal and drop an extreme point, and a
double-precision box could reject a correct narrow hull. For mesh
simplification, the workbench keeps its public promise that every simplified
vertex lies in the input box: the unconstrained quadric optimum is clamped to
the true box, and `check.geom_mesh_bounds` no longer allows 25 % padding.
QEM remains a numeric method with `closed_form=false` and
`warning.geom_mesh_numeric`.

## D-075 — Numeric fallback for irrational quadratic forms and collinear windows
A symmetric quadratic form with irrational entries now gets a numeric
eigenvalue fallback instead of a fabricated empty signature: the 2×2 roots are
closed-form doubles and the 3×3 case uses the existing trigonometric solver,
with signs counted at a relative tolerance of `1e-9` and the result labelled
`closed_form=false` with
`warning.geom_quadratic_form_numeric_eigenvalues`. The exact rational path is
untouched. Polygon clipping now accepts a convex window with collinear boundary
points; only reflex turns are rejected, because a zero turn is harmless to the
half-plane clipper and a zero-area or self-intersecting window is still refused
before clipping.

## D-076 — Geometry fields are numeric; unbound symbols are refused
A `TopicRequest` has no way to bind a free variable, so a symbol in a
coordinate, matrix entry or data point is always meaningless. The exact sign
helpers and `evalReal` read it as zero, which produced verified but false
answers (`geom_polygon_clip` with `a` returned area 0, `geom_transform_2d`
called a symbolic determinant "opposite"). The four geometry parsers now call
`geom::requireNumericEntry`, which refuses `geom_bad_data` unless every symbol
is `pi` or `e`; those two are constants with a numeric value. Parametric
curves and surfaces keep their own expression path (`parseCurveExpr`), which
still accepts `t`, `u` and `v` where the workbench defines them.

## D-077 — 320 dp at 1.25 is the tightest supported phone
The layout contract for this campaign is 320×568 dp with the largest in-app
text size, `kTextScaleOptions.last = 1.25`, in all six catalogues. A second
matrix at 390×844 dp with 1.0 is also required, because Russian action labels
(“Сканировать”) are wider than the German/Spanish/French ones and previously
overflowed even on a normal phone. Any widget that cannot shrink to 320 dp is
a defect, not an unsupported configuration, as long as the reader can reach it
through navigation. The 200% text size is a separate product question
(AN-029); the shell deliberately replaces the platform scaler with the in-app
value, so 1.25 is what the app actually renders.

## D-078 — Inline maths is scaled once, then fitted
A `WidgetSpan` child is scaled by the paragraph's text scaler on Flutter 3.50.
`MathText` therefore passes `textScaleFactor: 1` to `Math.tex` and lets the
span do the scaling, which keeps formulas at the same size as the prose.
Independently, every `Math.tex` result is wrapped in
`FittedBox(fit: BoxFit.scaleDown)`: a formula that already fits renders at its
natural size, and a formula wider than its column is reduced to the column
instead of overflowing. The alternative — horizontal scrolling for formulas —
was rejected because it hides part of the answer at rest and complicates RTL.
The cost is that the widest formula (the convolution blurb at 320 dp) is drawn
at about 43% of its natural width; this is visible but readable, and the same
formula is shown at full size on wider phones. The reduction is measured and
reported in BUG-030 rather than being hidden.

## D-079 — A constrained action label degrades to its icon
Localized verbs differ enough in width that a single label size cannot fit
every suffix slot. `ScanFieldButton` measures its own label with a
`TextPainter` under the inherited scaler and shows the word only when the
bounded width can hold it; otherwise it renders the icon alone and relies on
the existing tooltip and semantics label. The rule is width-based, not
locale-based, so no catalogue is special-cased and a future translation is
handled automatically. The trailing slot in `MathInputField` is `Flexible` so
that the measurement receives a real bound.

## D-080 — The 200% accessibility claim is corrected, not implemented
The previous a11y test was named “every key screen survives 200% text” but the
app shell replaces the platform text scaler with the saved in-app value, which
is clamped to 1.25; a probe under a 200% system font measured 1.25. Rather
than weaken the test silently, the test now asserts the actual ceiling and a
second test keeps a raw 2.0 `MediaQuery` on `SettingsPage` alone. Raising the
in-app ceiling to 150%/200% is a product decision with new labels and a full
layout pass; it is recorded as open in AN-029. No screen is claimed to work at
200% until that pass is done.

## D-081 — The text-size ceiling is 200%, and every screen must fit it
D-080 deferred the 200% option because it was a product decision with a layout
cost. The reader asked for the remaining issues to be fixed, so the option is
now shipped: `kTextScaleOptions = [0.9, 1.0, 1.12, 1.25, 1.5, 2.0]`. Adding an
option is not a label change — the first six-catalogue sweep at 320 dp found
228 matrix-selector overflows and six `RangeError`s (BUG-036). The rule for the
future is that the permanent `app/test/narrow_layout_test.dart` matrix runs
every key screen in every catalogue at 1.25, 1.5 and 2.0, so a new option
cannot ship without a layout pass. 150% and 200% are additions to the menu, not
replacements: the lower sizes remain because some readers want them.

## D-082 — A fitted formula opens at full size instead of scrolling in place
At 200% text the `FittedBox` that keeps a formula inside its sentence reduces
841 of 1,554 catalogue formulas, with a minimum factor of 0.127 (BUG-039). The
options were horizontal scrolling in the sentence, a larger inline budget, or
an explicit enlargement. Scrolling in place hides part of the answer at rest
and complicates RTL; widening the budget breaks the one-line sentence that
makes steps readable. The chosen rule is that the inline formula stays a
fitted preview and a tap opens the same TeX in a display-style dialog at a
fixed 22 px at 100% (and following the reader's text scale) with vertical and
horizontal scrolling. The preview is honest
because the semantics label reads the whole formula and the dialog is one tap
away. The dialog is available at every text size, not only the largest, so the
affordance does not appear and disappear with a setting.

## D-083 — Glyph matching compares a softened grid at nine one-pixel alignments
The printed template bank was compared to a hand-drawn symbol with a single
mean-centred cosine over the 16×16 raster. A stroke that landed one pixel off,
or that was a little thicker at one end, scored as a different letter even when
the shape was right. The matcher now blurs both rasters with a 3×3 Gaussian
(sigma 0.8) and takes the best cosine over the candidate shifted by −1, 0 or +1
pixels in each direction. The other features (zoning, holes, aspect, profiles,
crossings, Hu moments) keep their small tie-breaking weights. This is a
matching rule, not training: no sample from MathWriting or any non-permissive
corpus is stored or shipped. Measured on 81 MathWriting symbol instances built
from their annotated stroke indices, top-1 rose from 9.9% to 29.6% and top-3
from 29.6% to 44.4%; the printed dataset is unchanged at 97.3% symbol top-1 and
10/12 exact. The cost is nine extra dot products per template, a few
milliseconds on the shipped 396-template bank. The same rule applies to the
personal prototype bank, because the board's samples are handwriting too.

## D-084 — Stroke grouping measures the ink, not the bounding-box corners
Two strokes were allowed to merge when their boxes nearly touched. Bounding
boxes of diagonal strokes overlap at corners long before the polylines do, and
a `/` and an `s` 132 px apart became one glyph. Grouping now also requires the
sampled polylines to come within a pen width (`0.18 * medianHeight`). The stacked
rules for the two bars of `=`, the dot of `i` and a prime keep using box
geometry, because those strokes are intentionally separated. This is the
general rule: a merge that claims two strokes are one symbol must be justified
by the ink that would be continuous, not by a rectangle that happens to enclose
both.

## D-085 — MathWriting is an evaluation corpus, never a source of shipped data
The local MathWriting excerpt is CC-BY-NC-SA. Its 100 symbol inks and 300
expressions are useful because they have stroke-level labels and are the only
honest external check on handwriting, but a template, prototype, augmentation
or weight derived from them would carry the non-commercial licence into the
shipped Apache-2.0 artifacts. The evaluation scripts live outside the repository
and the shipped bank is built only from installed fonts. The local excerpt is
also tiny (100 test expressions), so its numbers are reported as a direction,
not as a product accuracy claim.

## D-086 — Broken fragments rejoin by size disparity, and only short bars are division signs
At phone resolution an italic glyph can break into a long stroke and a few
small dots. The old fragment rule required touching boxes and comparable
heights, which is exactly what a broken glyph does not have. A compact-fragment
rule now requires vertical overlap of at least half the shorter box, a
horizontal gap of at most 10 % of the page scale, a height ratio of at most
0.60, both pieces under 0.75 of the page scale, and a union no wider than 1.30
times the taller piece. The size disparity is the discriminator: the `s` and
`i` of `sin` are two pieces of nearly equal height and must stay separate, while
a 4 px dot beside a 14 px diagonal is a fragment. The page scale is the 90th
percentile of component heights so the fragments cannot lower it. Separately,
the division-sign rule now requires each dot to be at least 12 % of the bar's
width; without that, a 214 px fraction bar with two 4 px pieces around it was
merged as "÷" and the bar disappeared from the denominator.

## D-087 — Context resolves the classifier's near-ties instead of adding templates
An italic `f` and an integral sign are the same raster; `f'(x)` scored
`integral 0.952` over `f 0.916`. A prime is never an integration bound, so the
reader now prefers `f` when the runner-up is `f`, a prime sits at the sign's
upper right, and an opening parenthesis follows it. Likewise a lone `l`
(runner-up `1`) sitting above a short bar with a symbol below is the digit one:
`1/x` is far more common than `l/x`, and the existing left/right rule had no
neighbour to use. Both rules keep the rejected label in `alternatives` so the
correction sheet can still offer it. The lesson is the same as with D-083: the
16×16 raster is genuinely ambiguous for some pairs, and geometry around the
glyph is stronger evidence than another template.

## D-088 — The bank names the radical, but that does not yet recognise handwriting
`sqrt` was added to the template bank (66 labels, four extra templates from the
same permissive fonts) so a handwritten root has a class instead of being
forced into `-`. The structure stage remains label-agnostic: a wide, shallow
glyph that encloses its radicand is a root whether it is named `sqrt` or `√`.
When the radicand sits beside the sign, the `sqrt` class makes the renderer
emit `sqrt(x)` through the function-word rule. Measured on the five isolated
MathWriting radical instances the class is 0/5 correct, so this is coverage and
a fallback, not a claimed accuracy gain. Nothing derived from MathWriting is
stored.

## D-089 — The bank must contain the faces the renderer actually used
The template bank rendered STIX Two Math, but matplotlib's `stix` and `stixsans`
mathtext sets use STIXGeneral. The difference is not cosmetic: on the 72-image
tuning set the STIXGeneral integral is much more slanted, and it scored
`f 0.813` over `j 0.805`; STIXGeneral Italic `x` scored as `t 0.808` over
`x`. Adding `STIXGeneral.ttf` to the upright fonts and
`STIXGeneralItalic.ttf` to the italic fonts (495 templates total, still 66
labels) fixed both with no new code rule: the same set went from 68/72 to 72/72
exact and symbol top-1 from 0.990 to 0.994, while the committed 12-image set
stayed 12/12. This is the same lesson as D-083: the classifier can only match
what the bank contains. It is coverage, not a tuned weight, and the added fonts
are permissively licensed OFL faces.

## D-090 — A numerator one may be the third choice, not only the runner-up
`fixFractionOne` first required `1` to be the runner-up of `l`/`I`/`|`. On a
noisy STIX page `l` beat `]` (0.961 vs 0.928) and the digit sat third at 0.917,
so the rule never saw it even though the geometry was unambiguous: a lone glyph
centred above a short bar with a symbol below. The rule now accepts `1`
anywhere in the classifier's top three, keeping the same bar/geometry gates and
the `margin <= 0.30` cap. On the 72-image set this recovered
`sum(1/(n^2), n=1, inf)`, and the committed 12-image set stayed 12/12. The
lesson is that the rank order is evidence, not a gate, when the local geometry
is stronger.

## D-091 — Back follows the pages the reader actually visited
The shell swaps its body instead of pushing Navigator routes, so a page index
alone is not enough state to go back. A small `_PageLocation` stack now records
the index, seed, scan fields and scroll offset before each forward navigation;
Back pops that stack, while Home clears it because Home is the root. This keeps
the persistent header and the single scroll controller that the redesign
depends on, without turning the header arrow and the system gesture into two
different behaviours. A page opened directly at launch has an empty stack and
falls back to Home, so Back never exits by surprise. The visible back control
and `PopScope` both call the same method (BUG-045).

## D-092 — The neural reader is additive, and its text is the classical compact form
> Superseded by D-099: `scanner_read` is now the neural read, and the compact
> output spelling is unchanged.
The ONNX recognizer ships as new entry points (`scanner_model_load`,
`scanner_read_neural`) beside the template reader; `scanner_read` and its tests
are untouched, so a build without ONNX Runtime behaves exactly as 1.1.1 did.
LaTeX becomes project syntax only through `latexToDocument`, which reuses the
strict converter for every sub-expression. Structured readings use the compact
spelling the classical reader prints (`sum(1/(n^2), n=1, inf)`,
`lim(sin(x)/x, x->0)`, `(dy)/(dx)`), produced from the same AST rather than by
rewriting the strict output, so the existing workbenches receive the same
strings they already take. A candidate that cannot be expressed faithfully is
reported as `partial` with its error; it is never replaced by a look-alike.

## D-093 — The recognizer is opt-in end to end, and an alternative carries its structure
> Amended by D-098/D-099: Android and Linux build the recognizer by default;
> the weights are still fetched, never committed.
`INFINIT_RECOGNIZER=1` is the single switch that fetches ONNX Runtime, stages
the INT8 weights and compiles the neural entries into the app; without it the
binary and the APK are the classical reader of 1.1.1 and no weights ship.  The
weights come from the `scanner-model-v2-int8` release asset with per-file
SHA-256 checks; they are build inputs like OpenCV, not source, so a clean
checkout fetches 31 MB instead of committing it.
`INFINIT_NEURAL_SCANNER=true` then routes a photo through `scanner_read_neural`
and falls back to the template reader on any failure, so the model can never
make the scan button stop working. `INFINIT_NEURAL_REVIEW=true` adds the beam
only for the "other readings" strip; greedy remains the reading because beam 4
matched its accuracy at 3.8x the cost.  The beam is a second request after the
greedy result is visible, not the read itself, and its alternatives are applied
only when the same result is still on screen. Review alternatives are deduplicated by
their converted kind and expression, not their raw LaTeX, and each valid one
carries `kind` and `parts`; picking it updates the document fields as well as
the text. The result that owns the native session stays referenced after such
a pick, so the session finalizer cannot free a session the correction screen
still uses.

## D-094 — The recognizer switch is a build input, and the neural release ships per ABI
`INFINIT_RECOGNIZER` changes the staged native library and the bundled weights
without changing any tracked source, so it is now an explicit input of both the
Gradle native task and the Flutter bundle task, and the bundle depends on the
native task.  Without that, switching the recognizer on after a classical build
silently reused a classical `libodecore.so` and, separately, a bundle with no
model.  `ODE_SCANNER_ONNX` is an explicit CMake option because a build
directory configured once with ONNX Runtime keeps the cached
`ONNXRUNTIME_INCLUDE_DIR`/`ONNXRUNTIME_LIBRARY`, and the scripts now pass it OFF
when the switch is off; `scripts/common/build_core.sh` and the Android script both do
this.  Measured on arm64-v8a from the same tree: classical 18.5 MB, recognizer
54.9 MB, +36.4 MB (weights 22.6 MB gzipped, runtime 13.7 MB gzipped), and the
classical APK carries neither the runtime nor a model.  Because a universal APK
would carry one runtime per ABI, a recognizer release ships the per-ABI splits
as its primary Android artifact; the universal build remains the classical one.

## D-095 — A desktop recognizer bundle copies its runtime explicitly
`libodecore.so` needs `libonnxruntime.so.1`, but the host has no search path for
it (only the build's `$ORIGIN` rpath), so `ldd` reports it as missing and the
dependency walker cannot copy it.  `scripts/linux/build_linux.sh` now copies the real
runtime and recreates the `.so.1`/`.so` symlinks before that walk, and fails
loudly when the staged library is absent.  `scripts/common/fetch_onnxruntime.sh`
reuses an already staged runtime unless `FORCE_FETCH=1`.  Verified with a full
`INFINIT_RECOGNIZER=1 INFINIT_NEURAL_REVIEW=1 ./scripts/linux/build_linux.sh`:
`ldd` resolves the runtime from the bundle and the weights are in
`data/flutter_assets/assets/scanner/model_v2/`.

## D-096 — Windows can build the recognizer, but its release job stays classical
`scripts/windows/build_windows.ps1` now mirrors the other build scripts when
`INFINIT_RECOGNIZER=1`: it stages ONNX Runtime for win-x64 (GitHub release zip,
NuGet fallback), verifies and stages the INT8 weights, configures the core with
`ODE_SCANNER_ONNX=ON`, passes `INFINIT_NEURAL_SCANNER`, bundles
`onnxruntime.dll` and fails when CMake did not find the runtime.  The GitHub
release workflow flips only the Android per-ABI job; the Windows runner has not
executed this path, and a failed runtime or weight download there would take
the installer down with it, so Windows stays classical in CI until the script
has run on a real Windows machine.  This is deliberate, not an accidental
platform gap.

## D-097 — The classical scanner is not deleted without measured parity
> Superseded by D-099. The device sweep and the ink path are measured, and the
> classical reader has been deleted.
The proposal deletes the classical sources, `glyph_templates.bin` and the old
scanner tests, and routes ink through the same model.  The shipped code keeps
them: the ink path still uses `segmentInk`/`readOutcome`, no handwriting corpus
has been measured against the recognizer, and the photo comparison is 34/36
identical expressions on a synthetic corpus, not parity on camera input.
Deleting the old tests to prove the migration would also break the rule that a
passing test is never removed for a change.  `reports/scanner_v2_completion.md`
lists each requirement as done, partial or deferred, so this stays an explicit
deviation rather than an implied completion.

## D-098 — APK size is not gated, and Android builds the recognizer by default
> Amended by D-099: with the classical reader gone, Linux builds the recognizer
> by default too; Windows remains opt-in and therefore has no scanner.
The recognizer was opt-in because of the ~36 MB runtime and the ~22 MB
compressed weights, and a recognizer release was restricted to per-ABI splits so
a universal APK would not carry three runtimes.  Size is no longer a
constraint: `scripts/android/build_android.sh` and `scripts/android/build_android_apks.sh`
default `INFINIT_RECOGNIZER` to 1, the release workflow builds the universal APK
with the recognizer too, and the scripts no longer warn about the per-ABI cost.
`INFINIT_RECOGNIZER=0` still produces the classical build.  The switch is
exported before Gradle re-enters `build_android.sh --core-only`, so the native
engine and the Dart defines cannot disagree when the default is overridden.
Linux and Windows stay opt-in so their offline builds do not start downloading a
runtime unasked.

## D-099 — Delete the classical scanner and route every input through the model
The classical pipeline has been deleted, not kept as a fallback.  The
condition D-097 set is met: the installed app read the 36-case corpus 36/36
exactly on an arm64 phone at about 0.77 s per read, and ink now renders its
strokes onto a clean page and goes through the same ONNX model.  The deleted
surface is the 14 classical sources, `cv_bridge.hpp`, `ndk_compat.cpp`, the
template bank and its generator, `scan_debug`, and the tests that only covered
them.  Those tests were deleted with the feature by explicit request, not to
make a failing change pass; `scanner_neural_read_test.dart` remains the
end-to-end corpus test.

The new ABI is neural-only: `scanner_read`, `scanner_read_neural`,
`scanner_read_ink` and `scanner_model_*`.  Old session, prototype, override and
debug-stage names stay as safe stubs so a stale caller cannot crash.  Dart loses
`ScanGlyph`, `ScanRelation`, `ScanAlternative`, session and override handling,
the glyph sheet, the symbol overlay, Merge/Split, Bar/Script, calibration and
the prototype store; the review screen keeps the image, the expression, the
per-line cards and the beam alternatives.

OpenCV is no longer a scanner dependency.  It is optional and camera-only
(`ODE_SCANNER_VIDEO`), and the Android build neither fetches nor links it.
`scripts/fetch_opencv_mobile.sh` is deleted.  Linux defaults the recognizer on;
`INFINIT_RECOGNIZER=0` now means "no scanner" rather than "classical reader".
Windows stays opt-in as D-096 recorded, so the current Windows release has no
reader; README, the completion report and the Windows script warn about it, and
flipping that job is a separate, runner-verified change.

## D-100 — The handwriting board keeps only controls that work
The board's toolbar was larger than its behaviour: "other readings" was always
disabled because the ink path never asked for top-N alternatives, "fit all"
repeated the fit that already happens on open, and "stylus only" silently
turned finger drawing off, which looked like a broken canvas. They are removed
rather than wired up. The remaining surface is undo, redo, pen/eraser, guide
lines and a confirmed clear in an overflow menu; one finger draws and two
fingers pan. The reading card is always present so empty, busy, error and
reading states do not move the symbol row, and a failed read shows the
human-readable "couldn't read the writing" message instead of the model's raw
LaTeX. The 14 quick symbols wrap instead of scrolling with half-cut edges.
Beam alternatives stay on the review screen, where they already work, so this
does not remove a working feature. The classical plan's 12B.8 toolbar list
(stylus-only, fit-all, settings) is superseded; it described the deleted
classical board.

## D-101 — A restored board announces itself once, and typed symbols join the ink
A board draft now carries a save timestamp. Ink saved before the current app
launch shows a compact "previous session restored" banner with Clear and
Close; a draft saved during the same session reopens without it, so leaving
and re-entering the board does not nag. Quick symbols are placed after the
last stroke (or at the centre of the visible board when there is no ink)
instead of a fixed 40 px corner; a full row wraps under the expression instead
of piling symbols on the right edge, and later symbols follow the wrapped row
sideways. The reading strip scrolls long LaTeX sideways instead of overflowing
its card. The strip keeps a 36 dp content box so empty and simple readings do
not move the palette; tall fractions still grow into the space they need. The
canvas owns the top of the page and the controls sit in a panel under it that
never takes more than 45% of the height and scrolls inside that cap, so a
320 dp phone at 200% text keeps a usable board instead of overflowing the page;
at normal sizes the panel shows its whole content and the canvas fills the
remaining height. The resume notice stacks its action under the message at
large text, the app-bar title is clamped to 1.3x so it does not vanish, and the
scan-source sheet scrolls instead of clipping its last option on a small
phone.

## D-102 — Handwriting training uses the app's own confirmed samples
The shipped recogniser is a printed-formula model (pix2text-mfr, MIT): it reads
printed TeX at 84% exact and handwritten formulas at 18% on the MathWriting
test excerpt.  Fine-tuning it on that excerpt is not an option: MathWriting is
CC BY-NC-SA 4.0, the app is commercial, and any weights trained on it carry
that restriction.  Two CPU experiments measured the practical alternative and
both collapsed: 200 real inks for 8 epochs at lr 5e-5 fell 18% → 4% (full
model), and the cautious decoder-only recipe (`--freeze-encoder`, lr 1e-4,
6 epochs) fell 18% → 6%.  Data volume, not a hyper-parameter, is the blocker.

The app therefore collects its own in-domain corpus.  Settings → Data gains an
opt-in "Handwriting samples" switch.  When it is on, confirming a scan that
started on the handwriting board appends one JSONL row to a local file: the
strokes in board coordinates, the canvas size, typed palette anchors, the
accepted expression and its LaTeX.  The label is what the user confirmed in the
review editor, not what the model guessed; the original reading is kept beside
it.  Nothing leaves the device unless the user taps Export, which copies the
file to the cache and opens the system share sheet.  Delete removes the file.
The corpus is capped at 5,000 samples / 32 MB.  The native channel owns the
file on Android (`filesDir/handwriting/samples.jsonl`); desktop uses
`$XDG_CONFIG_HOME/infinit/handwriting/samples.jsonl`.

`mathrecog_research/src/corpus.py` reads the export and rebuilds the board
image (black 7-px round-capped strokes on white at the stored canvas size), so
`train_mfr.py --corpus train.jsonl --eval-corpus heldout.jsonl` fine-tunes on
the same distribution the device produces.  Samples that mixed ink with typed
palette glyphs are excluded: rebuilding the glyph needs a font the model never
saw.  No accuracy figure is claimed for this path until enough real samples
exist; the 48 synthetic app samples are a pipeline check, not evidence.

The stored LaTeX must be the reading the model should emit for that ink, so an
unedited confirmation reuses the reading's own LaTeX.  An edited confirmation
has no LaTeX yet, and `parse` is not a formatter: it canonicalises, so "2+3"
comes back as "5".  A measured device run exposed exactly that.  The engine
therefore gains `mode: "format"`: `toLatexText` renders the confirmed text as
display LaTeX without solving or simplifying it ("2+3" → "2 + 3",
"x^2+2" → "x^{2} + 2"), and the review screen labels edited samples with that
output; a row is dropped only when the formatter returns nothing.  The export
row itself was verified on a real phone (Android 15): the file was written
under `filesDir/handwriting/samples.jsonl`, shared through the FileProvider, and
arrived intact on the desktop.

The reader accepts both stroke encodings: the app writes flattened
`[x1, y1, x2, y2, ...]` per stroke, while the board's in-memory form is
`[[x, y], ...]`.  Both parse to the same points; `tests/test_corpus.py` pins
this contract because a mismatch silently skips every sample.

## D-103 — A workbench is one column at every width

The wide split gave the problem and the answer two narrow columns with
independent scroll areas.  On a desktop the plot was squeezed under the answer,
and following one solution meant scrolling two places.  Every workbench now
reads top to bottom: problem, answer, graph.  `TwoPaneWorkbench` stays as the
shared wrapper for the workbench shortcuts and the page body, but it stacks its
two children; the divider, the per-workbench split ratio and the
`ui.resize_panes` label are gone.  A wide window benefits from the full plot
width instead of a column, and a phone gets the same order with no breakpoint
to explain.

## D-104 — The header does not scroll away

A phone reader who reached the end of a long solution had to scroll back to the
top to reach Back; the header was the first row of the same `ListView`.  The
header now sits above the scroll area, so Back, search and the menu stay one tap
away while the problem scrolls underneath.  The `user_flow_test.dart` ODE flow
caught the old behaviour: it taps Back after saving at the bottom of the page.

## D-105 — The entry field keeps one English placeholder

The home hint used to spell out every input path in the reader's language
("type a problem, or scan or write it"), which repeated the two labelled
buttons under the field and read awkwardly in Persian. The typing target now
says "Type here…" in every locale; scan and write stay translated on their own
buttons. One untranslated placeholder also keeps the entry card from changing
height between languages.

## D-106 — The brand lockup sits in the header on phones too

The mark was drawn only on wide headers, so a phone reserved its space and
painted nothing beside "infinit". Mark and wordmark now form one LTR lockup at
every width (26/20 on a phone, 34/24 on a wide window) and stay anchored to the
header's start in both directions.


## D-107 — Solved-problem history is gone; favorites stay

The fallback to solve again already exists in each workbench, so a second list
of every attempt mostly filled with work the reader had only looked at.  The
"Continue" strip, the history page, its drawer row, the settings counter and
the `recordSolve` write on every solve were removed.  Bookmarks remain: the
home strip, the full Favorites page and its Undo now share `removeFavorite` /
`restoreFavorite`, and the old history keys left the catalogues.

## D-108 — Persian sits next to Russian in the language list

The language order is now English, Spanish, French, German, Persian, Russian.
The six `__meta.order` values and the fallback `AppLanguage` list were changed
together so a missing catalogue cannot reorder the menu.

## D-109 — A selected setting is marked, not flooded

With the default indigo palette a selected option tile turned into a solid
blue block: blue background, blue icon, blue label and blue subtitle, and the
same happened to the quick theme chips.  Selection is now a faint accent tint
(eight to ten percent), an accent border, an accented icon and the existing
check mark; labels keep their normal text colour.  The choice stays obvious
without the control reading as a disabled blue button.

## D-110 — The drawer says less, and the area names what it holds

The version under the drawer wordmark moved to About/Settings where version
information already lives.  The licence card left About and its list now opens
from the Settings footer, which keeps one deliberate entry point instead of
two.  The "Applications & series" area is now "Integrals & series" (its blurb
already described area, volume, arc length, Taylor series and convergence),
because "applications" did not say applications of what.

## D-111 — Search sits right under Home

Searching is the second most common way into the app after the Lab itself, so
"Search modules" moved from under the Favorites row to directly below Home in
the drawer. The row keeps its `Ctrl K` hint on desktop. Its icon changed from
the leftover history clock to a bookmark, matching the favorites strip.

The narrowest phones also changed shape: below 300 dp of content width the six
area tiles take one column instead of two (two columns cut "Workbenches" in
half), and below 360 dp the Lab header drops the settings gear because the
brand wordmark needs the room. Settings is still one tap away in the drawer.

## D-112 — One field solves any problem, and the answer offers the next step

The home field used to stop at equations and plain expressions. It now sends
document calls through the same `mode: solve` intent dispatcher the scanner
uses: `det`, `inverse`, `rank`, `transpose`, `multiply`, `integral`, `lim`,
`sum`, `diff`, `factor` and `expand` are recognized before the equation path,
so `det([[1,2],[3,4]])` and `integral(x^2, x, 0, 1)` reach the exact engines
instead of being treated as text. The dispatcher lives in the core, not in
Dart, so typed input, a read formula and the regression tests cannot drift.

A solved result now carries follow-up chips — factor, expand, derivative,
integral, solve = 0 — that resubmit a canonical call against the expression
the reader just typed. The drawer gained a "Solve anything" row beside Home,
because the universal field is a destination, not a one-off widget.

Exactness is unchanged: an answer is symbolic and verified, or the result says
no closed form. There is no numeric fallback behind the reader's back.

## D-113 — Constant bases and log ratios stay exact

`2^x = 8` and `2^(3x) = 64` are solved by isolating the exponent with
logarithms and handing the linear equation back to the exact solver, so the
answer is `2`, never a decimal. `log(a, b)` parses as `ln(a)/ln(b)`, and a log
ratio with a numeric factor simplifies as a whole: `ln(64)/(3*ln(2)) = 2`.
The first version of the rule dropped the `3` and answered `6`; the regression
now pins the scaled case.

The document converter also unwraps the font and text commands the recognizer
emits on bold and small-caps pages (`\bf`, `\mathbf`, `\textsc`) and accepts
`\sp` as a superscript. Those wrappers carry no mathematics, so dropping them
recovers the reading instead of failing the page.

## D-114 — The scanner corpus is measured, not asserted

`scanner/corpus/` holds 50 typed solver cases and 50 rendered formulas, each
rendered clean and photo-like. `scripts/common/run_corpus.sh` runs the typed half
through the exact solver and the rendered half through the shipped INT8 ONNX
reader, then the recovered text through the solver. The measured report lands
in `reports/scanner_corpus.md`; on this machine it records 50/50 typed,
49/50 clean readings and 50/50 photo readings, with the one clean miss
(`x/2` read as `X/2`) left visible instead of hidden. The corpus checks
recognition and computation together, which a text-only accuracy number
cannot.

## D-115 — The in-app text scale stops at 125%

`kTextScaleOptions` ends at 1.25. The 150% and 200% steps made formula rows,
drawer labels and the two-column area cards overflow at 320–390 dp, and the
app already accepts a platform text scaler, so a reader who needs larger type
still gets it from Android. The shell renders `settings.textScale`;

`setTextScale` and the stored-value reader both clamp to the last option, so a
preference written by an older build lands on 125% instead of shrinking a row
off the screen. The 2.0 MediaQuery test on Settings stays as the platform-level
check.

## D-116 — Module favorites are page indices, not solved problems

`library_favorites` stores solved problems: input, answer and fields. A module
bookmark has none of those, so it lives in its own `module_favorites` list of
page indices, newest first, with the same toggle/remove/restore verbs. The
bookmark control sits on section-home rows, the linear-algebra shelves and the
module directory; the Favorites page shows a "Favorite modules" section above
"Saved problems" and undo restores a removed page. Resetting settings clears
both lists.


## D-117 — The study library is a bundled site, not app screens

The in-app library duplicated an editorial format inside a calculator shell:
every article needed its own scroll container, formula sizing, theme variant,
text-scale behaviour and screen-reader pass, and the 25 articles still counted
as navigation destinations. The library now lives in `site/`, an English-only
hash-routed React app. Its build renders every formula to MathML with KaTeX and
inlines React, the styles and the article data, producing one HTML file with no
runtime request. That file is copied to `app/assets/study/study_site.html` and
opened in the system browser from the drawer.

The article IDs are unchanged, so links are stable (`#/article/laplace`). The
retired page indices (19, 61–64, 116–125, 157–162 and 207–212) are no longer
routed; a persisted start or resume page that points at one is reset to Home on
load. Android writes the asset to `cache/study/` and serves it through the
existing FileProvider, extending `capture_paths.xml` by one `cache-path`.
Desktop extracts it to a temporary directory and calls the platform opener.
Removing the `study.*` keys also lowered the English-prose baseline, so the
shrink-only budget is updated in the same commit.

## D-118 — The study library runs in an in-app WebView over loopback

D-117 kept article chrome out of the app shell but sent readers to the system
browser, which lost the app theme and any route back into the solver. The staged
HTML is now served to `webview_flutter` from a `127.0.0.1` loopback server. The
page accepts `?theme=`, `?embed=1` and `#/article/<id>`; the navigation delegate
blocks every host other than loopback, and Android's network-security config
permits cleartext only for `127.0.0.1` and `localhost`. The app bar carries
back, forward, reload and an external-browser escape hatch. Desktop keeps the
external opener because no WebView implementation ships there.

The library is English-only and always left-to-right, so the reader has no
language parameter, translation or RTL chrome: section names, references and
article text stay identical in every app language. Article pages read as one
920 px column with a contents strip that jumps to five numbered sections;
worked examples separate Problem, Answer and Solution, and the body measure
stays near 68 characters instead of the full page width. The sidebar collapses
each section behind a disclosure, opens the current route's section and expands
every matching section during a search, so the navigation is no longer one long
list.

Staging is version-stamped (`.study_site.stamp`), so an app update replaces the
asset once and later launches reuse the file. The cache root comes from the
existing `study_cache_dir` channel on Android and from `XDG_CACHE_HOME` /
`LOCALAPPDATA` on desktop, so the new dependency stays limited to the WebView. Worked examples can carry a
`tryExpr`; the site renders an `infinit://solve?expr=...` link only in embedded
mode, and the navigation delegate turns it into a pre-filled universal solver
instead of leaving the app. Reading progress, the last article and per-article
scroll offsets stay in `localStorage`; the server prefers a fixed loopback port
(47615, with a short fallback range) so that storage origin is stable across
launches.

## D-119 — Store and GitHub screenshots are rebuilt from one capture run

The store pack had drifted: a retired in-app library shot survived as
`07-study.png` because the capture test only added files and never removed
them, and the next scene lists reused the same raw folder. The capture test now
writes `docs/store/captures/{fa-light,fa-dark,en-light,en-dark,en-extra}` and
deletes that tree at the start of every full run, so a renamed or dropped scene
cannot leave an orphan behind. The focused-run escape hatch
(`INFINIT_CAPTURE_KEEP=1`) exists only for iterating on one scene and never for
a release.

Ten scenes are captured per theme: home, solved equation, direction field,
scan review, ink board, matrix determinant, 3D curve, parametric surface,
settings and about. `scripts/common/make_store_assets.py` frames the Persian light and
dark sets for Myket (and keeps an English reference set) and clears the old
framed files first. GitHub images have their own entry point,
`scripts/common/regenerate_github_images.sh`: it captures the English screens, keeps
the two README composites (`overview.png`, `mobile.png`) and writes the ten-shot
gallery under `docs/images/github/` - five phone shots and five desktop shots.
Myket stays Persian; GitHub stays English.

## D-120 — The home Examples list is a collapsed disclosure

The nine example problems filled the bottom of the home page and made the
page feel like a catalogue. They now sit behind a single disclosure row that
carries the lightbulb, the title, the count and a chevron; tapping it expands
the same rows in place. The rows are removed from the tree while closed (an
`AnimatedSize`, not a cross-fade) so screen readers and `find.text` do not see
hidden examples. The header uses the section-label type scale, so the card still
lines up with Areas above it. Superseded by D-123: the home examples are always
visible again, and the disclosure moved to the per-module lists.

## D-121 — The study library source moves to a private repository

The site source (articles, build, scenes, tests) now lives in the private
`amirx011/infinit-study` repository. The public repo keeps the placeholder,
`scripts/common/stage_study_site.sh`, `scripts/audit/check_study_site.sh` and
`docs/study/library.md`. Every release downloads the pinned `STUDY_SITE_REF`
asset, verifies its SHA-256 with `STUDY_REPO_TOKEN`, and runs
`RELEASE=1 check_study_site.sh` before Flutter builds, so a placeholder cannot
ship. Public pull requests skip the five real-site tests with a clear message;
`main` and releases run the full suite. The library inside a published APK is
still plain, extractable HTML: this is a maintenance boundary, not content
protection.

## D-122 — Twelve study demos share one geometry layer and one poster

Each demo is a pure module returning lines, meshes, points and arrows. The build
projects that data to a static SVG poster and the runtime feeds the same data to
three.js, so a scene is described once and a device without WebGL2 still sees
the figure. Each scene carries its own yaw, pitch and field of view, and the
camera distance is solved from the geometry's bounds instead of tuned by hand.
Demos mount lazily, render on demand, and dispose every renderer resource,
observer and listener. Rotation is opt-in and disabled under
`prefers-reduced-motion`; drag, wheel and a real Reset button remain.

## D-123 — Module examples are rows behind one disclosure

The chip wrap under every workbench's Examples label turned six examples into
three ragged lines and pushed the primary button down the phone screen. It is
now one collapsed row (`ExampleList`, keyed `examples-toggle`) that carries the
count and a chevron; opening it shows one example per line, and picking a row
fills the form and runs it exactly as the chip did. Rows leave the tree while
closed. Twenty module pages share the widget, so the layout cannot drift page by
page. The home Examples list went back to its always-visible rows: the
disclosure belongs to the long, per-module lists, not the nine home examples
that act as the page's catalogue.

## D-124 — Ambiguous SSA answers with both triangles

`geom_triangle_solver` in `ssa` mode no longer refuses the ambiguous case with
`geom_ambiguous_ssa`. When both supplementary angles for `B` give a positive
`C`, the primary fields describe the first triangle and an extra
`solution 2` row reports the second triangle's `B`, `C`, `c`, area and
perimeter. A sixth step lists the two candidates and a seventh certificate,
`check.geom_ssa_two_solutions`, checks the second triangle against the sine
rule, the angle sum and the triangle inequality. The impossible case keeps
`geom_no_solution_ssa`, and the old error key remains in the catalogues for
older clients.

## D-125 — One interval workbench reports its own method

`prob_ci` now has a `parameter` selector. A mean interval uses the normal
critical value when `sigma` is supplied and Student's t otherwise; the result
prints the method, the estimate, the degrees of freedom and the critical value
so the choice is visible rather than implied. Proportion intervals offer Wald,
Wilson and Clopper–Pearson, taking `successes`/`n` or a 0/1 sample. Variance
intervals use the chi-square pivot, and the difference of means uses the Welch
standard error and Welch–Satterthwaite degrees of freedom. The old
`data`/`level` request still selects the t mean interval and keeps its answer.

## D-126 — Discrete families share one `kind` vocabulary

`prob_binomial`, `prob_geometric`, `prob_negbinom`, `prob_hypergeometric` and
`prob_poisson` accept `kind=pmf|cdf|survival|mean|variance` from the same app
choice list. Survival is the strict upper tail `P(X > k)`, evaluated exactly
from the complement CDF while the rational fits and through the incomplete
beta/gamma otherwise. Mean and variance use each family's closed form, so they
stay exact for any admissible parameter instead of summing the support.

## D-127 — Hypothesis tests name the tail and the variance model

`prob_ztest`, `prob_ttest` and `prob_ttest2` accept
`alternative=two_sided|less|greater`. The library still returns the two-sided
p-value; the handler recomputes the requested tail from the statistic and the
degrees of freedom using the normal or Student's t CDF, so a monotone
transformation never changes the decision. The answer prints the alternative,
the critical value at `alpha` (default 0.05) and the rejection region.

`prob_ttest2` now selects `method=welch|pooled|paired`. Pooled uses the
equal-variance standard error and `n1+n2-2` degrees of freedom; paired tests the
differences and needs equal lengths. All three tests report Cohen's d and the
small-sample Hedges' g, with a check that the effect size has the statistic's
sign. Power and sample-size planning remain a later slice.

## D-128 — Chi-square workbenches show their tables

`prob_chisq_gof` prints the expected counts and each cell's contribution
`(O-E)^2/E`; `prob_chisq_indep` derives the expected table
`E_ij = row_i col_j / total` and prints the contribution table as well. Both
add `check.chisq_contributions_sum` (the contributions reproduce the reported
statistic) and emit `warning.prob_low_expected_count` when an expected count is
below 5, where the chi-square approximation is unreliable. The p-value is
unchanged.

## D-129 — ANOVA prints its table and its assumptions

`prob_anova` keeps the F statistic and p-value from `oneWayAnova`, then prints
the complete table: between, within and total sums of squares, their degrees of
freedom, mean squares, the F ratio and the group means. Two checks guard the
arithmetic (`SS_between + SS_within = SS_total` and `F = MS_between /
MS_within`) and the answer states the independence, normality and equal-variance
assumptions. Tukey HSD post-hoc comparisons are a later slice.

## D-130 — Regression reports the model, not just the line

`prob_regression` now prints the normal equations, adjusted R^2, the standard
error, t statistic, p-value and 95% interval for both coefficients, and the
residual table `(x, y, fitted, residual)`. An optional `x0` adds the fitted
value with its mean-response and prediction intervals, using the residual
standard error and the leverage term. Checks confirm that the residuals sum to
zero, the slope satisfies `Sxy = b1 Sxx`, and adjusted R^2 does not exceed R^2.
The coefficients remain doubles; exact rational regression output is a later
slice.

## D-131 — Markov chains expose powers, periods and absorption

`prob_markov` keeps its default stationary answer. Two optional inputs extend
it: `steps` returns the exact transition matrix `P^k`, and `initial` (a rational
distribution over the states) returns the exact distribution after `k` steps
(defaulting `k` to 1 when only `initial` is given). Every answer also reports
the closed classes with their period, computed as the gcd of
`level(u) + 1 - level(v)` over edges inside each strongly connected class.
When every closed class is a single absorbing state, the handler builds `Q`
and `R` on the transient/absorbing partition and reports exact
`N = (I-Q)^-1` (expected visits), `B = N R` (absorption probabilities) and the
expected steps to absorption. Negative or oversized step counts, wrong-length
initial vectors and non-distributions are refused with `bad_arguments`.

## D-132 — Tests report power and plan the sample size

Every hypothesis-test answer now states the achieved power under the normal
approximation to the noncentral test and the sample size needed for 80% power.
The z-test standardises the effect by the known `sigma` (not the sample
standard deviation); one-sample and paired tests use `d sqrt(n)`, and a
two-sample test uses the effective `2 n1 n2 / (n1 + n2)` so unequal groups are
handled. The answer labels the estimate "normal approximation" and the step
note repeats that it is the planning formula, not an exact noncentral-t power.
A check keeps the estimate inside `[0, 1]`.

## D-133 — Every continuous law exposes the full measure set

The six continuous workbenches (`prob_normal`, `prob_gamma`, `prob_beta`,
`prob_chi2`, `prob_t`, `prob_f`) now share one `kind` selector with `pdf`,
`cdf`, `quantile`, `survival`, `mean`, `variance`, `mgf` and `interval`.
`survival` is `1 - F(x)`, `interval` is `F(upper) - F(lower)` with the explicit
`lower`/`upper` keys (beta already uses `a`/`b` for its shape parameters), and
`mgf` evaluates at `t`. Normal, gamma and chi-square use closed-form MGFs; beta
integrates `e^{t x} f(x)` with adaptive Gauss–Kronrod, so its answer is numeric.
Student t and F have no MGF, undefined t moments (`df <= 1`, `df <= 2`) and
undefined F moments (`df2 <= 2`, `df2 <= 4`) return coded failures
(`prob.mgf_does_not_exist`, `prob.moment_undefined`), and a gamma/chi-square MGF
outside its convergence half-line returns `prob.mgf_diverges`. The default
`kind=cdf` and every existing answer are unchanged.

## D-134 — Normal approximations expose the continuity correction

`prob_binomial` and `prob_poisson` accept `kind=normal_approx`. The lower tail
`P(X <= k)` evaluates `Phi((k + 1/2 - mu)/sigma)` and the upper tail
`P(X >= k)` evaluates `1 - Phi((k - 1/2 - mu)/sigma)` when
`correction=true` (the default); with `correction=false` the boundary is `k`.
`mu` and `sigma` are `n p` and `sqrt(n p (1-p))` for the binomial and
`lambda` and `sqrt(lambda)` for the Poisson. The answer states the z value and
whether the correction was applied. A degenerate binomial (`p = 0` or `1`),
an unknown `tail` or an unrecognised boolean is `bad_arguments`.

## D-135 — Bayesian conditioning accepts a sequence of evidence rounds

`prob_bayes` and `prob_total` accept an optional `evidence` string. Rounds are
separated by `;` and each round lists one likelihood per hypothesis separated by
`,`, for example `1/5,1/4,1/2;1/2,1/3,1/6`. `prob_bayes` updates the posterior
one round at a time and prints, for every round, the likelihood row, the
conditional evidence probability `P(E_r | E_1..E_{r-1})` and the posterior
`P(H_i | E_1..E_r)`. After the last round it certifies the sequential posterior
against `prior_i * prod_r P(E_r|H_i) / sum_j ...` and reports
`check.sequential_update_matches_joint`. `prob_total` reports the conditional
evidence probability after every round, the branch products
`prior_i * prod_r P(E_r|H_i)`, and their sum, which is the probability of the
whole evidence sequence under conditional independence given the hypothesis.
A ragged or empty round, a likelihood outside `[0, 1]` and a round with zero
probability are `bad_arguments`. Omitting `evidence` keeps `likelihoods` and
every previous answer unchanged.

## D-136 — Graph traversals report a deterministic frontier trace

`discrete_graph_paths` accepts `task=bfs` and `task=dfs`. Edges are directed,
as in the Dijkstra workbench, and every parallel edge is collapsed. Neighbours
are visited in ascending vertex order, so the trace does not depend on the
order the edges were typed. The answer prints the discovery order and, after
every visited vertex, the frontier: the queue for BFS (vertices discovered but
not yet expanded) and the active recursion path for DFS. A check certifies that
every vertex reachable from `source` appears exactly once. An out-of-range edge
or source is `bad_arguments`; the existing Dijkstra, Kruskal and Edmonds–Karp
tasks are unchanged.

## D-137 — Bellman–Ford and Floyd–Warshall expose their relaxation traces

`discrete_graph_paths` accepts `task=bellman_ford` and `task=floyd`.
Bellman–Ford runs at most `n - 1` relaxation passes, stops when a pass changes
nothing, and prints the distance vector after every executed pass with `inf`
for unreachable vertices; a reachable negative cycle is reported and fails
`check.no_negative_cycle`. Floyd–Warshall prints the full all-pairs matrix
(parallel edges keep the minimum weight) and reports a negative cycle when a
diagonal entry becomes negative. Both answers keep `check.algorithm_completed`.
The existing `bellmanFord` entry point now delegates to the round-trace
implementation with a null trace, so its results and signature are unchanged.

## D-138 — Tukey HSD follows the F test on request

`prob_anova` accepts `posthoc=none|tukey` (default `none`) and `level`
(default `0.95`). With `tukey`, every pair of group means is compared with
`q = |mean_i - mean_j| / sqrt(MSE/2 (1/n_i + 1/n_j))`; the p-value is the upper
tail of the studentized range with `k` groups and `df_within` error degrees of
freedom, and the printed interval is `diff ± q_critical * SE` at the
family-wise `level`. The critical value inverts the same CDF, so the reported
coverage is self-consistent. An unknown family or a level outside `(0, 1)` is
`bad_arguments`; fewer than two groups or no error degrees of freedom is
`not_evaluable`. `studentizedRangeCdf`/`studentizedRangeQuantile` live in the
probability module: 48-node Gauss–Legendre quadrature over both the normal
range and the chi distribution, with `k = 2` reducing to `2 F_t(q/√2) - 1`.
Invalid families or degrees of freedom return NaN, matching the quantile.

## D-139 — The z/t tests draw the rejection region the engine reported

The `prob_ztest`, `prob_ttest` and `prob_ttest2` pages gain a rejection-region
chart. It is not an independent recomputation: the page reads the statistic from
the answer and the critical value from the `critical value = …` line, then
shades the null normal (z) or Student t (t) density beyond the critical point.
`less` shades only the lower tail, `greater` only the upper tail and
`two_sided` both; the observed statistic is a marker and the critical points are
guides. The degrees of freedom come from the sample sizes: `n - 1` one-sample
and paired, `n1 + n2 - 2` pooled, Welch–Satterthwaite for Welch. The chart is
silent when the engine refuses the request, and the window expands to keep a
large statistic visible.

## D-140 — Stirling numbers show their recurrence row and factorial identity

`discrete_stirling` accepts `kind=second|first|first_unsigned`. The unsigned
convention is the absolute value of the signed first-kind number (the number of
permutations with exactly `k` cycles). Besides the exact answer, the topic
prints the requested row of the defining recurrence (all rows when `n <= 12`,
the last three for larger `n`, and an explicit omission when a cell does not
fit in 64 bits) and two checks: the value rebuilt from its two adjacent library
values, and the factorial identity expanded coefficient by coefficient for
`n <= 12` — `(x)_n = sum s(n,k) x^k`, the rising factorial for the unsigned
convention, and `x^n = sum S(n,k) (x)_k` for the second kind. An unknown `kind`
is `bad_arguments`; no previously accepted input changes meaning.

## D-141 — Each CRT merge prints its extended-Euclid chain

Every pairwise merge is preceded by `step.title.discrete_crt_euclid`, whose
math is the division chain of the reduced pair `(M/g, m/g)` — `a = q b + r` per
row, ending with the gcd and the inverse used by the merge. A new
`check.discrete_crt_inverse` recomputes each inverse from the final modulus and
verifies that it multiplies back to one (a modulus reduced to one is accepted
trivially). Contradictory systems keep returning `inconsistent_congruences`
with both congruences, their difference and the gcd. The answer and modulus are
unchanged; only the visible steps and the extra check are new, so the step-count
tests were updated to five (default) and three (the 4, 6 example).

## D-142 — Partitions expose their restrictions and their Ferrers diagram

`discrete_partitions` accepts `restriction=none|distinct|odd|atmost` and, for
`atmost`, `k` (default 3). The counts come from overflow-checked tables:
0/1 knapsack for distinct parts, unbounded coin change over odd parts, and by
conjugation unbounded coin change over the parts `1..k` for at most `k` parts.
`check.discrete_partition_count` compares the table with an independent
recursion for `n <= 40`; `check.discrete_partition_restriction` verifies Euler's
`q(n) = p_odd(n)` or the monotonicity `p(n, <= k) <= p(n)`. The topic prints
the Ferrers diagram of a canonical partition that satisfies the restriction
plus the conjugate column heights, and `check.discrete_partition_ferrers`
re-sums the rows and columns. Diagrams are omitted above `n = 40` to keep the
report readable. An unknown restriction, a negative `k`, and `k > 400` are
`bad_arguments`; the default output for `n = 20` is unchanged.

## D-143 — The surface curvature page prints the classical theorem cards

`geom_surface_curvature` now emits four theorem steps at the queried point:
the curvature-line ODE `(E f - F e) du^2 + (E g - G e) du dv + (F g - G f) dv^2
= 0`, the Dupin indicatrix `k1 x^2 + k2 y^2 = ±1` with its type (ellipse,
hyperbola, parallel lines or none), the Meusnier relation `k_n = κ cos φ`, and
Euler's formula `k_n(φ) = k1 cos²φ + k2 sin²φ`. Two checks make them testable:
`check.geom_surface_lines_of_curvature` substitutes both principal directions
into the ODE, and `check.geom_surface_euler` recomputes `II(v_i,v_i)/I(v_i,v_i)`
and compares it with `k_i`. The function table prints the Dupin classification
with the numeric or exact principal curvatures. The answer, the existing checks
and every previously accepted input are unchanged.

## D-144 — Geodesics report their RK4 error and their closed form

The RK4 loop is factored into one `integrate(stepCount, ...)` lambda so the page
can integrate once at `steps` and once at `2*steps`. The endpoint difference,
relative to the endpoint size, is printed as `rk4_endpoint_error` and checked by
`check.geom_geodesic_step_error` against `1e-4`; `endpoint` is printed for the
same run. Where the metric admits a closed form, the path is compared with it:
a constant metric (the cylinder chart) gives `u = u0 + du0 t`, `v = v0 + dv0 t`
with the maximum coordinate error; a sphere metric `E = R^2`, `G = E sin^2 u`
gives the Clairaut invariant `G(u) v' = h`, whose maximum drift is reported.
Both set `check.geom_geodesic_closed_form`. The Euler–Lagrange comparison now
lowers the geodesic equations with the metric, `2(E gu + F gv) = EL_u` and
`2(F gu + G gv) = EL_v`, instead of comparing the raw coordinate equation; the
old comparison was only valid on an orthonormal chart, so graph surfaces with
`F != 0` failed `check.geom_geodesic_equations` before. Surfaces with no closed
form keep the previous output and simply omit the closed-form line and check;
the answer, the warning, the path samples and the other checks are unchanged.

## D-145 — Primality and factorization state their 64-bit limit and witness

`discrete_isprime` prints `method = deterministic Miller-Rabin` and
`range = 0 <= n <= 9223372036854775807`, and for a composite it names the first
base of the seven-base set that proves compositeness (`witness_base`) together
with the step card that explains why that needs no factorization.
`check.discrete_isprime_witness` compares the witness verdict with `isPrime`;
for `n <= 10^12` it also factors `n` and requires a nontrivial factorization, so
the check cannot be satisfied by a wrong verdict. `discrete_factorize` prints
the same range, the number of distinct primes, whether the input is prime, and
`carmichael = yes` plus the note that every `p - 1` divides `n - 1` (the Fermat
test fails) for squarefree `n <= 10^12`. `check.discrete_factorize_product` and
`check.discrete_factorize_prime_factors` re-multiply and re-test the printed
factors. The library gains `millerRabinWitness`; `isPrime` is unchanged, and
neither page changes its answer for any previously accepted input.

## D-146 — Prim and the residual minimum cut are printed with certificates

`discrete_graph_paths` keeps `task=mst` with `method=kruskal` as the default and
adds `method=prim`, which runs `prim` (start at vertex 0, ties broken by
weight/from/to) and answers `MST weight = w (Prim order: ...)`. Both methods
print `method` and `order`, and `check.discrete_mst_tree` re-checks that the
answer has `n - 1` acyclic edges, spans every vertex and sums to the total.
`check.discrete_mst_cut` certifies optimality: for every tree edge, the lightest
graph edge crossing the cut obtained by deleting it weighs at least as much.
Prim also sets `check.discrete_mst_matches_kruskal` (equal total weight); the
trees themselves may differ on ties.

`task=maxflow` now prints every edge as `flow u-v = f/c`, then `min_cut_S`,
`min_cut_edges` and `min_cut_capacity` from the residual network (forward
`capacity - flow`, backward `flow`), with a step card. `check.
discrete_maxflow_conservation` re-checks capacity bounds, conservation at every
inner vertex and the source/sink net flow; `check.discrete_maxflow_mincut`
requires cut capacity = max flow and every cut edge saturated. The library gains
`prim` and `minCutFromFlow` (`MinCut`), and the answer line is unchanged.

## D-147 — Regression keeps exact rational coefficients when the data is rational

When both `x` and `y` parse as rational lists, `prob_regression` additionally
prints `exact slope`, `exact intercept` and `exact R^2` from
`exactLinearRegression` (sample covariance form, no division by a zero pivot:
constant `x` and constant `y` are refused). The exact coefficients are checked
by substituting them into both normal equations
`n b0 + b1 sum x = sum y` and `b0 sum x + b1 sum x^2 = sum x y`
(`check.prob_regression_exact`). For the default data the lines read `3/5`,
`11/5` and `3/5`. The numeric answer, standard errors, intervals, residual table
and prediction output are unchanged, and non-rational data simply omits the
exact lines.

## D-148 — Forced recurrences use the uplifted undetermined-coefficients ansatz

`discrete_recurrence` accepts `forcing` (the polynomial f(n), ascending
coefficients) and `base` (r, default 1), adding f(n) r^n to
`a_n = c_1 a_{n-1} + ... + c_k a_{n-k}`. `solveForcedLinearRecurrence` computes
s, the multiplicity of r in the characteristic polynomial, then solves the
determined system for g in the ansatz r^n n^s g(n) with deg g = deg f, adds it
to the homogeneous closed form solved from the corrected initials, and prints
the ansatz and its coefficients. `check.recurrence_forcing` evaluates the closed
form at the first terms and compares them with
`linearRecurrenceTermsForced`; the requested term itself uses
`linearRecurrenceNthForced` (ring buffer, capped at index 100000). An explicit
empty `forcing` is invalid, a zero polynomial is refused, and a characteristic
polynomial outside the homogeneous solver sets `warning.recurrence_no_closed_form`
while still returning the exact term. The no-forcing path is byte-for-byte the
previous behavior.

## D-149 — `geom_bezier_spline` gains exact B-spline and NURBS parameters

Providing `degree`, `knots` or `weights` switches the topic to a general
B-spline / NURBS branch; omitting all three keeps the Bézier output unchanged
(the clamped degree-`n` Bézier is the same curve, and the legacy branch now
also prints `basis_grid`/`basis_i` samples of its Bernstein basis). Knots,
weights and parameters are rationals parsed exactly; knots must have
`n + p + 2` non-decreasing entries with no multiplicity above `p + 1`, weights
must be positive and `t` must lie in `[U_p, U_{n+1}]` (the default is the
domain midpoint). Evaluation uses de Boor in homogeneous coordinates
`(w x, w y, w)`, so derivatives use the quotient rule exactly.
`insert` applies one Böhm knot insertion and prints `inserted_knots` and
`inserted_control`; the span at `t` is extracted as a Bézier segment by
raising both ends to multiplicity `p`, and `elevated_control` is its
degree-`p+1` elevation. Checks `check.geom_bspline_partition`,
`check.geom_bspline_basis`, `check.geom_bspline_insertion` and
`check.geom_bspline_elevation` verify the identities exactly. The basis
samples are drawn by `SplineBasisChart` through the existing `MathPlot`.
Exact rational arithmetic still has the engine's 64-bit limit: a NURBS
parameter with a large denominator can exceed it, in which case the topic
returns the coded `integer_overflow` failure instead of a rounded value.

## D-150 — Higher-order recurrences split the characteristic polynomial into exact quadratic factors

`discrete_recurrence` no longer stops at complex characteristic roots of order
two. `factorCharacteristic` removes the rational roots with the exact divisor
search, then splits the remaining monic integer polynomial into monic integer
quadratic factors: the roots from Durand–Kerner only propose a factor and every
proposal is accepted only after the exact synthetic division in
`deflateQuadratic` leaves a zero remainder. A repeated quadratic factor falls
back to a bounded exact search over `x^2 + b x + c` because Durand–Kerner
splits a double root into a cloud, and duplicate factors are merged so the
confluent basis stays independent.

Each negative discriminant contributes the pair `r e^{±iθ}` with
`r = sqrt(c)` and `cos θ = -b/(2 sqrt(c))`; its terms are `n^t r^n cos nθ` and
`n^t r^n sin nθ`, with the `n^t` multiplier from the factor multiplicity. A
positive discriminant contributes two real surds. The roots, the radius and the
trigonometric argument stay exact; only the `k` constants are recovered from
the initial values numerically (the same trade-off as the legacy order-two
complex branch). `complexFactorClosedForm` writes the expression, marks the note
`quadratic_factors`, and the topic probes the constants on the first terms when
the requested index is larger than six so round-off cannot fail the check; the
requested term itself remains the exact rational from the ring buffer. Forced
recurrences with a complex homogeneous part propagate the note as
`forced_quadratic_factors` through the same probe. A characteristic polynomial
with no rational or quadratic factor (for example an irreducible cubic) still
returns no closed form and only the exact term.

## D-151 — `discrete_recurrence` adds Master theorem and Akra–Bazzi growth classes

`discrete_recurrence` takes an optional `task` selector: `linear` (the default,
byte-for-byte the previous workbench), `master` and `akra`. The new handlers
live in `core/src/topics_discrete/divide_conquer.inc`, included by the
`topics_discrete.cpp` facade, so linkage and the C ABI are unchanged.

`task=master` solves `T(n) = a T(n/b) + n^p log^k n` with integer `a >= 1`,
integer `b >= 2`, rational `p` and integer `0 <= k <= 6`. `log_b(a)` is computed
exactly when `a` is a power of `b` and otherwise as a decimal. `task=akra`
solves `T(n) = sum_i a_i T(b_i n) + n^p log^k n` with equal-length rational
lists `a` and `b`, integer coefficients `1 <= a_i <= 10^6` and `0 < b_i <
999/1000`; the exponent `p*` solves `sum a_i b_i^{p*} = 1` by bisection, and a
missing root is `number_too_large`.

Both answers are a Theta class, not a term. The comparison of `p` with the
watershed (`log_b a` or `p*`) selects one of three cases: a smaller `p` gives
`Theta(n^watershed)`, equality gives `Theta(n^p log^{k+1} n)`, and a larger `p`
gives `Theta(n^p log^k n)`. The comparison uses an explicit relative tolerance,
so a rational `p` exactly equal to an integer watershed is case 2.
`check.recurrence_master_exponent` (or `check.recurrence_akra_exponent`) tests
the defining identity, `check.recurrence_master_regularity` tests `a / b^p < 1`
in case 3, and `check.recurrence_*_growth` samples `T(b^m)` or `T(n)` at three
large sizes, divides by the predicted order, and requires the ratio to settle.
A shrink factor too close to one needs more levels than the sampler allows; the
class is still returned and `warning.recurrence_akra_numeric_skipped` says the
sample was skipped rather than pretending a failed measurement passed.

Invalid input is coded: non-integer or non-positive `a`, `b < 2` in the Master
path, mismatched or empty lists, a non-shrinking `b_i`, a `p` outside
`[-100, 100]`, a negative or oversized `log_power`, and an unknown `task` all
return `bad_arguments`, while oversized counts return `number_too_large`.

## D-152 — Home subject map and the Colab-style notebook

The home entry page is a subject map with six cards: differential equations,
linear algebra, applications, geometry, discrete mathematics, and probability
and statistics. Calculus keeps its section home and drawer quick links but no
longer takes a card, and the standalone "Workbenches" card (the module
directory) is gone; the directory remains in the drawer.

The notebook is now Jupyter-shaped: a new notebook opens with one empty cell,
each cell carries `In [n]` / `Out [n]`, and it runs on its button, `Ctrl+Enter`
or **Run all**. `f(x) := ...` and `a := 2` definitions still feed the cells
below, but the notebook no longer seeds example expressions or recomputes on
every keystroke. The human parser accepts the textbook
`integral(EXPR)dx` (and `∫(EXPR)dx`, with an optional `from a to b`) and
rewrites it to `integral(EXPR, x)`, so the notation in the README works
verbatim.

## D-153 — Choice pickers wrap instead of squeezing

A `SegmentedButton` divides its width between its segments. The curriculum
workbenches put five to nine localized task labels in a 300 px box, so each
segment ended up narrower than a word and Persian labels stood one letter per
line; the seven graph tasks were unreadable on a phone. `ChoicePicker` replaces
that control on the topic pages and on the three 3D resolution selectors and the
curvature selector: a `Wrap` of intrinsic-width `ChoiceChip`s, full row width,
selection repeated by weight and border so colour is not the only cue. Labels
go through `MathText`, which also stops the curvature labels from printing
their `$K$` / `$H$` markers literally. `app/test/choice_picker_test.dart` pumps
every topic with a choice field at 320 dp and 1280 dp in Persian and English and
fails when a chip label wraps. The two probability workbenches were also
missing their `topic.field.correction` and `topic.field.tail` labels, now
present in all six catalogues.

## D-154 — The gcd workbench answers Euclid, Bézout, the lcm and a Diophantine equation in one place

`discrete_gcd` reads two strict 64-bit integers and an optional right-hand side.
The Euclidean chain is printed division by division, the Bézout coefficients are
verified in 128 bits (`check.discrete_gcd_bezout`), and the lcm is printed only
when it fits 64 bits; otherwise `warning.discrete_gcd_lcm_overflow` replaces a
silent wrap. With `c` present the page states that `a x + b y = c` is solvable
exactly when `g | c`, prints one particular solution and the family
`x = x0 + (b/g)t`, `y = y0 - (a/g)t`, and checks the particular solution. Inputs
are parsed strictly rather than through `intParam`, so a mistyped number is
`bad_arguments` instead of the topic default. The topic follows Shoup,
*Computational Number Theory*, §4.1–4.2; the chapter is recorded in the
out-of-repository source map.

## D-155 — Generating functions answer coefficients, partial fractions and convolution exactly

`discrete_genfunc` has three tasks. `recurrence` turns a constant-coefficient
recurrence into `P(x)/Q(x)` and extracts `[x^n]`; `rational` starts from `P/Q`
directly and rebuilds the initial terms by power-series division; `convolution`
multiplies two sequences as ordinary (OGF) or binomial-weighted (EGF) generating
functions. Partial fractions are computed by an exact `k x k` linear system
(`partialFractionDecomposition`, added to the discrete library and tested on
distinct poles, a repeated pole, an irreducible quadratic and a scaled
denominator) and are shown only when the denominator splits over the rationals;
the closed form still comes from `solveLinearRecurrence`, so a quadratic factor
keeps its surd or trigonometric form. Every task carries a self-check: the series
against the seeds and the recurrence, the returned term against the recurrence,
the closed form against the term (at `n <= 60`, where a double probe is safe),
and each convolution coefficient against a direct sum over all splits. Invalid
input — `Q(0) = 0`, an improper fraction, a negative or oversized index, a
non-rational list — is refused with a code instead of a default. References:
Wilf, *generatingfunctionology*, §1.2 and §2.2–2.3, and Flajolet–Sedgewick,
*Analytic Combinatorics*, ch. II for the exponential product; recorded in the
out-of-repository source map.

## D-156 — DFS order completes the traversal workbench instead of adding a second page

The audit called `discrete_graph_traversal` partial, but BFS and DFS traces
already lived in `discrete_graph_paths`. Rather than duplicate them on a new
page, `task=order` adds the missing half: `depthFirstOrder` records discovery
and finish timestamps for the whole forest (the requested source first, then
ascending roots), classifies every edge as tree, back, forward or cross, emits
the reverse postorder as the topological order, and exposes Tarjan's strongly
connected components. A back edge also yields the concrete cycle from the
parent chain, and the answer names it instead of pretending a topological order
exists. Every claim is re-derived in the topic: the 2n timestamps must be
distinct with child intervals nested inside their parent, each class must satisfy
its interval rule, every edge must point forward in the reported order, and the
components must partition the vertices and absorb every back edge. The Python
oracle repeats the whole DFS independently and compares against
`networkx.strongly_connected_components` and a topological-order validity check.
Reference: CLRS ch. 20.

## D-157 — MST and shortest paths print their decision traces

The audit listed `discrete_mst` and `discrete_shortest_paths` as partial because
only the final numbers were shown. Both now carry the per-step state the plan
asks for. `kruskalRounds` (a refactor of `kruskal`, which delegates to it)
returns every sorted edge with an accept/reject flag and the running total; the
topic re-derives the same decisions with a fresh union-find over the trace, so a
wrong add or a stale total fails `check.discrete_kruskal_rounds`. `dijkstraRounds`
records the complete distance row after each settlement; the topic checks that
each vertex settles once, that its distance is final and that the rows never
increase, while the Python oracle repeats Dijkstra from scratch and compares the
final row with `networkx.dijkstra_path_length` (and MST weight with
`networkx.minimum_spanning_tree`). Prim keeps its growth order and must agree
with Kruskal's weight. Reference: CLRS ch. 22–24.

## D-158 — One group workbench covers Cayley tables, permutations, subgroups and table checking

`discrete_group` is a single page with four tasks. `cayley` builds the table of
`Z_n`, `Z_n^*`, `S_n` or `D_n` inside documented caps (`n <= 12`, units
`<= 16`, `S_n` up to degree 4, `D_n` up to `n = 6`); the table is stored as
index rows, so products are exact lookups and never floating point.
`permutation` parses cycle notation (products compose right to left, as the
textbook convention), and re-parses its own printed cycles, verifies the order
is minimal against every prime divisor, and checks the sign against the parity
of `degree - cycles`. `subgroup` closes a generator set under the table
operation, lists the left cosets with a representative, reports normality and
verifies Lagrange. `verify` takes a user table of `m <= 8` labels and names the
first failing axiom with a concrete witness (a triple with two different
bracketings, the missing inverse element, or the out-of-range product); the
topic re-derives that witness independently. `Permutation`, `GroupTable`,
`parsePermutationCycles`, `buildGroupTable`, `generatedSubgroup` and
`verifyGroupTable` are exported and unit-tested, and the Python oracle compares
cycle notation, orders, cosets and group recognition with SymPy
`Permutation`/`PermutationGroup`. Reference: Dummit–Foote, *Abstract Algebra*,
§1.1–1.4 and §3.1–3.2; Jacobson, *Basic Algebra I*, §1.3–1.4.

## D-159 — The joint-distribution workbench reads one exact table and refuses everything else

`prob_joint` takes a joint pmf as a grid of rationals (rows `X`, columns `Y`,
at most 12 × 12), with optional value labels. The library entry point is
`analyzeJointPmf` (marginals, exact means, variances, covariance, independence
flag with the first failing cell and both values) plus `jointCorrelation`, which
returns a double because the correlation has a square root; a zero variance
suppresses the correlation and raises `warning.prob_joint_zero_variance`.
Conditioning on a row of mass zero is `not_evaluable`, not a division by zero.
The `lotus` task evaluates `g` exactly when it is a polynomial in `x` and `y`
(capped exponent, no functions) and otherwise falls back to the labelled
numeric path with `closedForm = false`; symbols outside `{x, y}` are refused
because `parseExpr` would otherwise accept a bare word and evaluate it as zero.
The tower property recomputes `E[g]` grouped by `Y` and every check re-derives
a value from a different direction (means from the marginals, covariance from
`E[XY]`, the witness cell from the product table, `g` pointwise with
`evalReal`). The Python oracle repeats the whole table with `fractions`/SymPy
and compares marginals, moments, conditionals and LOTUS cell sums. Reference:
Ross, *A First Course in Probability*, ch. 6; Bertsekas–Tsitsiklis,
*Introduction to Probability*, §4.2–4.3.

## D-160 — The expectation workbench separates the exact law from its numerical certificates

`prob_expectation` accepts one law at a time: a finite pmf (≤ 64 atoms, distinct
rational values, non-negative rational masses totalling one) or a density on a
finite interval whose integral is one. The pmf path is pure rational arithmetic
through `analyzeDiscreteLaw`, which reports an int64 overflow separately from an
invalid law, so the topic can answer `integer_overflow` instead of blaming the
input. The density path integrates through the calculus engine; a density that
does not normalise is `bad_arguments`, while an integrand whose antiderivative
keeps an `Integral` node is `not_integrable`. `M(t)` and `K(t)` are built
symbolically (`discreteMomentGeneratingFunction` / `...Cumulant...`) and every
answer is checked against a different evaluation: Gauss–Legendre quadrature
(96 nodes) for the exact integrals, a floating-point replay of the pmf sums, a
fresh product table for LOTUS, and Richardson-extrapolated central differences
for `K'(0)`/`K''(0)` with `K(0)=0` taken from normalisation so a removable 0/0
(the uniform cgf) never reaches `limitAt`. A density whose mgf has no closed
form is reported numerically with `closedForm = false` and a warning; nothing
is called exact because a quadrature agreed. Oracle tests integrate the same
densities and differentiate the same cgf with SymPy. Reference: Ross, *A First
Course in Probability*, ch. 4 and 7; Casella–Berger, *Statistical Inference*,
§2.2–2.3.

## D-161 — One workbench for the remaining families, with the label exact only when the arithmetic is

`prob_more_distributions` groups the distributions that do not deserve a
workbench of their own behind two enumerations, `family` and `task`. The
families share the parsing layer but not the maths: the uniform, the discrete
uniform, the exponential, the Laplace, the Pareto and the bivariate normal have
rational parameters and therefore rational moments, so their moments are printed
as fractions and checked against `E[X^2] - E[X]^2` and against the tail integral
`E[X] = ∫ S` ; the Weibull moments need `Γ(1 + 1/k)` and the lognormal moments
need `exp`, so those answers carry the closed formula in the step and are
labelled numeric (`closedForm = false`), never "exact because quadrature
agreed". A distribution whose moments do not exist is refused rather than
truncated: the Cauchy is always `prob.moment_undefined`, and the Pareto is
refused when `α ≤ 2` because the variance is infinite there, not large.

The probability answers keep the same discipline as the expectation workbench:
every density is re-derived by quadrature and compared with the closed-form CDF
difference, every pmf is summed over its whole support and compared with the
total CDF jump, and every quantile is pushed back through its own CDF. The
multinomial is the one place where an exact answer can overflow: the
multinomial coefficient is accumulated as a product of binomials (each an exact
rational) so the common cases stay exact, and an `OverflowError` switches the
whole value to a log-space `lgamma` evaluation with
`warning.prob_more_pmf_rounded` — the answer is still a probability, but it is
no longer labelled exact. Its covariance matrix is singular by construction
(the counts sum to `n`), so the certificate checks that a row sums to zero
rather than pretending the matrix is positive definite. Plackett's identity
gives the bivariate normal CDF as `Φ(z₁)Φ(z₂) + ∫₀^ρ φ₂ dt`, which is smooth in
`ρ` but degrades as `|ρ| → 1`; the topic refuses `|ρ| > 0.95` with
`bad_arguments` and instead checks the result against the Fréchet–Hoeffding
bounds. The `relations` task is family-independent on purpose: five identities
(Exp = Γ(1, λ), χ²(ν) = Γ(ν/2, 1/2), Beta(1,1) = U(0,1), the affine image of
U(0,1), and Z² ~ χ²(1)) compare two independent kernel formulas at the same
point, so a regression in any one kernel shows up as a failed check. Reference:
Ross, *A First Course in Probability*, ch. 4–5; Casella–Berger, *Statistical
Inference*, §2.2 and §4.2; Johnson–Kotz–Balakrishnan, *Continuous Univariate
Distributions*, vol. 1.

## D-162 — Estimation reports exact rationals, and the irregular family says so

`prob_estimation` builds one `EstModel` per family and parameter and runs six
generic task handlers over it, so the bias, the Fisher information and the
bound cannot drift apart between families. Every quantity that stays rational
in the parameter is printed as a fraction: the estimate, `E[theta-hat]`, the
bias, the variance, the MSE, `I(theta)` and `1/(n I(theta))`. The exponential
is the interesting case, because its MLE is biased at finite `n`
(`lambda/(n-1)`) and its unbiased version `(n-1)/T` has variance
`lambda^2/(n-2)`, so the efficiency is `(n-2)/n`, not one; the normal variance
reports `2 sigma^4/(n-1)` for `S^2` and hence efficiency `(n-1)/n`. The engine
never claims an estimator is efficient because it is the MLE.

Each certificate takes a second route. `fisher` obtains `Var(score)` from the
density by adaptive quadrature (or by summing over the support for the discrete
families) and compares it with the closed-form information; `sufficiency`
sums the per-observation log-likelihood ratio and compares it with the same
ratio computed from `g(T, theta)`; `mle` sums the score over the sample and
must see zero. A constant normal sample has zero scale, so the score does not
exist: the mean is still reported, the step says why, and `fisher` and `crlb`
answer `not_evaluable` instead of dividing by zero. The uniform on `[0, theta]`
is deliberately marked irregular — its support depends on the parameter, its
MLE is superefficient, and the nominal bound `theta^2/n` is printed only for
reference, with `warning.prob_estimation_irregular`. The engine reports the
failure of the regularity conditions rather than hiding the contradiction.

The family/parameter pair is validated before the data, so
`family=exponential&parameter=mean` is a `bad_arguments` refusal and not a
silently ignored field. `data` is an exact rational list, `2 <= n <= 500`;
Bernoulli demands `{0, 1}`, Poisson non-negative integers, the exponential and
the uniform non-negative values, and the exponential wants `n >= 3` because the
variance of its unbiased estimator needs `n-2` in the denominator. The
evaluated paths are `moments`, `mle`, `bias`, `fisher`, `crlb` and
`sufficiency`; every path writes at least three steps and at least one check,
and the oracle tests compare the fractions with SymPy and the estimates with
SciPy (`stats.expon.fit`, numerical MLEs and `quad` over the density).
Reference: Casella–Berger, *Statistical Inference*, ch. 6–7;
Hogg–McKean–Craig, §6.1–6.2 and §7.1–7.3; Lehmann–Casella, *Theory of Point
Estimation*, ch. 1, 2 and 5.

## D-163 — Proportion tests keep the exact p-value and square the z statistic

`prob_tests_proportion` treats the five classical proportion tests as one
family behind `test`, `alternative` and `alpha`. The z-tests never print an
approximate statistic and call it exact: the square of the statistic is built
from the counts as a rational (`(x - n p0)^2 / (n p0 (1 - p0))` for one
sample, the pooled-variance form for two), the step shows that fraction, and
only the square root and the normal tail are numeric, so the result carries
`closedForm = false`. The exact tests go the other way: the binomial test sums
`binomialPmf`, Fisher enumerates the hypergeometric tables with the observed
margins and sums the ones at most as likely as the observed table, and McNemar
runs the sign test on the discordant pairs with `p = 1/2`; all three answer
with a reduced fraction and `closedForm = true`.

The certificates share no algebra with the answer. The upper binomial tail is
computed twice — once by summing `pmf(k)` for `k >= x` and once as
`1 - binomialCdf(n, x - 1)` — and must agree exactly. Fisher's law must sum to
one over the full range of the table, the margins of the observed table must be
recovered, and the two-sided p-value must be invariant when the rows are
swapped. McNemar's two one-sided tails must add to `1 + P(B = b)`, the
uncorrected chi-square is printed as a fraction for the asymptotic comparison,
and the swapped discordant counts must leave a two-sided p unchanged. The
decision uses exact arithmetic: `p <= alpha` with both sides rational, so
`alpha = 0.05` is `1/20`, not a binary approximation.

The int64 limit is enforced before any sum: the exact binomial test and the
McNemar sign test take at most 60 trials, and Fisher's table at most 60
observations, because `C(60, 30)` is the largest central binomial coefficient
that still fits. Larger input is a `bad_arguments` refusal rather than a
silently rounded p-value. The normal-approximation warning
(`warning.prob_prop_approximation`) fires when the expected count under the
null is below five, which is the standard rule of thumb. The workbench also
reports the critical value and the rejection region so a reader can check the
decision against a table, and the oracle compares the exact fractions with
SciPy (`stats.binomtest`, `stats.fisher_exact`) and the z-tails with
`stats.norm.sf`. Reference: Casella–Berger, *Statistical Inference*, ch. 8 and
10; Agresti, *Categorical Data Analysis*, ch. 1 and 3; Conover, *Practical
Nonparametric Statistics*, ch. 3.

## D-164 — Multiple regression certifies the fit independently of the factorisation

`prob_regression_multiple` exposes the existing `multipleLinearRegression`
kernel behind five tasks: `fit`, `tests`, `vif`, `poly` and `logistic`. The
design matrix arrives in `x` with rows separated by `;` and the response in
`y`; the intercept column is added by the workbench and never typed. The
coefficients are numeric by nature, so every answer is `closedForm = false`,
but the certificates share no algebra with the Householder factorisation.
Every column of the design must be orthogonal to the residual vector (the
normal equations, recomputed from the residuals and the raw design), the
residuals must sum to zero, R² must agree with `1 - SSE/Syy`, the polynomial
residual must be orthogonal to every power of x up to the requested degree
rather than only to the columns that were factorised, and the logistic score
equations `Xᵀ(y - μ)` must vanish at the IRLS fixed point. The VIF task instead
regresses each predictor on the others and refuses an exact linear dependence
with `not_evaluable`, because the auxiliary R² is then one and the VIF is
infinite.

The F test and the coefficient tests reuse `fCdf` and `studentTQuantile` only
for the tails; the statistics themselves are recomputed from the coefficients
and the residual variance, and a check verifies `t = b/se` from the printed
table. The logistic path solves the weighted normal equations with a dense
Gaussian elimination instead of calling the Householder kernel, so the IRLS
loop stays inside the fragment and the design limit stays small (200
observations, 6 predictors). A binary response that is all zeros or all ones,
a rank-deficient design and a non-convergent IRLS are `not_evaluable`; a
malformed matrix, a mismatched response and a polynomial degree outside
`1..5` are `bad_arguments`. Alpha is parsed as an exact rational, so
`p <= alpha` in the proportion workbench and the t quantile here both see
`1/20` rather than a binary approximation. The logistic answer carries
`warning.reg_logistic_numeric` because the last digits depend on the
convergence tolerance. The oracle compares the fit with `statsmodels.OLS`
(coefficients, standard errors, t, p, F, R², VIF), the polynomial with
`numpy.polyfit`, and the logistic fit with `statsmodels.Logit` (coefficients,
deviance, odds ratios). Reference: Seber–Lee, *Linear Regression Analysis*,
ch. 3–4; Hosmer–Lemeshow–Sturdivant, *Applied Logistic Regression*, ch. 1 and
4; Montgomery–Peck–Vining, *Introduction to Linear Regression Analysis*, ch. 7
and 9.

## D-165 — Conic properties reuse the exact classification and keep the polar exact

`geom_conic_properties` extends `geom_conic_classify` instead of repeating it:
the type, the discriminant and the translation to the centre come from the
same exact helpers, and the metric layer only adds what the classification
never printed. The frame is computed once in `conicFrameOf`: for a central
conic the centre solves the linear system `2A x + B y = -D`, `B x + 2C y = -E`,
the quadratic part is diagonalised through the two eigenvalues
`(tr ± hypot(A-C, B))/2`, and the semi-axes are `sqrt(-constant/lambda)`; a
parabola uses the non-zero eigenvalue, the vertex shift and the focal
parameter `p = -e/(4 lambda)`. All of this is floating point because a focus
coordinate is irrational in general, so `elements` is `closedForm = false`
and carries `warning.geom_conic_props_numeric` while the labels keep the `~`
tilde the rest of the geometry phase uses for approximations.

The projective layer stays exact. The polar of `P = (x0, y0)` is the symmetric
bilinear form, with coefficients `A x0 + B y0/2 + D/2`, `B x0/2 + C y0 + E/2`
and `D x0/2 + E y0/2 + F`; at a point of the conic it coincides with the
tangent, and the certificate compares its normal with half the gradient of
`F`, then checks `T(P, P) = F(P)` and the reciprocity `T(P, Q) = T(Q, P)` on two
probe points. For `tangents` the chord of contact is that same polar, a point
and a direction are read off it, and the restriction of the conic to the chord
is solved by `solveQuadraticExact`, so rational contact points stay rational
and irrational ones keep their radicals; each tangent is then the polar of its
contact point. The certificate does not reuse the roots: it evaluates the
conic at every contact point, substitutes `P` in every tangent, and requires
zero discriminant for the restricted quadratic.

`reflection` states the optical property at a rational point of the conic. The
incoming direction comes from the first focus and is reflected about the
gradient normal with `d' = d - 2 (d·n̂) n̂`; the certificate compares the angle
with the normal on both sides and the direction of the outgoing ray against
the focal target (the other focus for an ellipse, the far focus for a
hyperbola, the axis direction for a parabola, the outward radius for a
circle). A point that does not satisfy the conic equation within tolerance is
`geom_point_off_conic`, a point with no real tangents is
`geom_no_real_tangents`, an imaginary or degenerate conic is
`geom_degenerate_conic`, and an unknown task is `geom_bad_data`. Reference:
Brannan–Esplen–Gray, *Geometry*, ch. 3; Coxeter, *Introduction to Geometry*,
ch. 6 and 8.

## D-166 — Riemannian metrics are intrinsic and certified by Brioschi and Euler-Lagrange

`geom_riemann_metric` takes the three metric components `guu`, `guv` and `gvv`
as expressions in `u` and `v` and never assumes an ambient surface; this is
the difference from `geom_christoffel`, which differentiates an embedding.
Any other free symbol in a component is refused as `geom_bad_expression`, and
a vanishing determinant at the evaluation point is `geom_singular_metric`.
The six Christoffel symbols use the same combination of the first derivatives
as the surface workbench, but from the metric alone; the inverse is the
cofactor matrix divided by `W = EG - F^2`, so the printed symbols are
`1/(2W)` times the usual numerators.

The Riemann tensor is built with the full index loop
`R^k_{ijl} = d_j Gamma^k_il - d_l Gamma^k_ij + Gamma^k_jm Gamma^m_il -
Gamma^k_lm Gamma^m_ij`, then contracted with the metric to `R_uvuv` and
traced twice for the Ricci tensor and the scalar curvature. In two dimensions
there is one independent Riemann component, so the workbench prints
`R_uvuv` and `K = R_uvuv / W`. Exactness is structural: no square root ever
enters the formulas, so the response is `closedForm = true`, with the value of
`K` and `R` at `(u0, v0)` printed for the numeric readers.

Two certificates share no algebra with the main derivation. Brioschi's
formula computes `K` from `E`, `F`, `G` and their first and second derivatives
as a ratio of two 3x3 determinants, and the workbench checks it against the
Riemann contraction at the evaluation point. The geodesic equations are
compared with the Euler-Lagrange equations of `L = E u'^2 + 2F u'v' +
G v'^2`, after lowering the coordinate equations with the metric:
`EL_i = 2(E gu + F gv, F gu + G gv)_i`. The remaining checks are the symmetry
of the lower index pair and metric compatibility `nabla_k g_ij = 0`, both
evaluated symbolically at the point. The `task` field restricts the output to
`christoffel`, `curvature` or `geodesic`, while `all` shows the six steps.
Reference: do Carmo, *Riemannian Geometry*, ch. 2-3; Lee, *Introduction to
Riemannian Manifolds*, ch. 4 and 7; Struik, *Lectures on Classical
Differential Geometry*, ch. 4 for Brioschi's formula.

## D-167 — Core `.inc` fragments are real domain translation units and OBJECT libraries

The behavior-preserving C++ refactor was performed in two stages:

- **4a (`12a8fd0`):** every `.inc` implementation fragment in `core/src` and
  `core/calc_kernel/src` became a real `.cpp` translation unit with a
  per-domain `internal.hpp` for declarations shared inside that domain.
  Public entry files (`api.cpp`, `topics.cpp`, `topics_discrete.cpp`,
  `geometry_{lin,proj,surf}.cpp`, `linalg.cpp`, `ode/api.cpp` and the
  calc-kernel entry files) remain real translation units; pure-include
  facades (`calculus.cpp`, `discrete.cpp`, `geometry_3d.cpp`, `graph.cpp`,
  `ode.cpp`) were deleted. Private helpers, types and constants live in
  hidden `*_detail` namespaces; public namespaces, signatures, diagnostics
  and the C ABI are unchanged. `scripts/audit/check_sources.sh` forbids new
  `.inc` files except `core/test/sweep_cases.inc` and runs from
  `scripts/common/run_tests.sh`.
- **4b:** core and calc-kernel sources are grouped into domain OBJECT
  libraries (`odecore_*_objs`, `calc_kernel_objs`) compiled once and linked
  into both `odecore` (static) and `odecore_shared` (`libodecore.so`).
  Scanner/ONNX/OpenCV compile definitions and include directories apply only
  to the scanner objects; calculator-kernel include directories apply only
  to the JSON API objects. Exported target properties, RPATH, SONAME/version,
  link libraries and the `add_subdirectory(calc_kernel)` ordering are kept.

Verification at the default build (`ODE_SCANNER_ONNX=OFF`, scanner/OpenCV ON):
native `ctest` 276/276 passed; the audit guards (`check_versions`,
`check_license`, `check_i18n`, `check_todos`, `check_sources`, `check_docs`,
`check_contract`, `check_artifacts`, `check_packaging`, `check_routes`,
`check_study_site`) passed; the i18n guard pytest passed; exported strong
symbols compared with the pre-refactor baseline show no public API loss
(only build-configuration ONNX/tokenizer symbols and internal weak/detail
symbols differ). Release artifact builds were not run.

## D-168 — Core and calculator-kernel sources are organized by mathematical domain

Stage 4c sorts `core/src` and `core/calc_kernel/src` under the mathematical
branch each file serves instead of sibling folders plus a flat source root:

- **`core/src`:** `foundation/` (`expression/`, `model/`, `numeric/`,
  `presentation/`), `algebra/linear_algebra/`, `analysis/` (`calculus/`,
  `special_functions/`, `transforms/`), `differential_equations/` (`ode/`,
  `pde/`, `boundary_value/`, `dynamical_systems/`, `workbenches/`),
  `geometry/` (`plane/`, `solid/`, `analytic/`, `projective/`,
  `differential/`), `discrete_mathematics/` (`engine/`, `workbenches/`),
  `probability/` (`engine/`, `workbenches/`), `statistics/workbenches/`,
  `visualization/plotting/`, `workbenches/` (dispatcher plus the
  discrete/probability shared dispatcher), and `api/`.
- **`core/calc_kernel/src`:** `kernel/` runtime and C ABI, plus
  `algebra/equations/`, `algebra/poly_algebra.cpp`, `calculus/`,
  `trigonometry/`, `discrete_mathematics/`,
  `probability_statistics/discrete_probability/` and `workbenches/`.

Internal headers are included from the source root by their full domain path
(`#include "foundation/expression/expr.hpp"`). The public ABI headers in
`core/include/` keep their names and signatures; the only edit there is the
include path in `infinit/discrete.hpp` and `infinit/probability.hpp`.
CMake source lists and `scripts/audit/check_versions.sh` point at the new
paths; domain OBJECT libraries, compile definitions, include roots and CTest
names are unchanged. Every `.cpp`/`.hpp` move is recorded as a rename with
only `#include` lines changed (the two new `README.md` source maps are the
only added files). `README.md`, `docs/architecture.md`,
`docs/refactoring-plan.md`, `scanner/README.md`, `reports/DECISIONS.md` and
the skill structure notes are updated together.

Verification at the default build (`ODE_SCANNER_ONNX=OFF`, scanner/OpenCV ON):
`cmake --build` succeeded; native `ctest` 276/276 passed; all audit guards
(`check_versions`, `check_license`, `check_i18n`, `check_todos`,
`check_sources`, `check_docs`, `check_contract`, `check_artifacts`,
`check_packaging`, `check_routes`, `check_study_site`) passed; i18n guard
pytest 6/6 passed. `nm -D --defined-only` exported symbols are byte-identical
to the stage 4b `libodecore.so`, and `nm -g --defined-only libodecore.a`
strong symbols are byte-identical to stage 4b as well. The full
`scripts/common/run_tests.sh` suite then passed end to end (native build,
276 CTest cases, all audit guards, Python/SymPy and cross-check suites, and
739 passing / 20 skipped Flutter tests).

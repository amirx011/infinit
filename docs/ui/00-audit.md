# UI/UX audit — baseline before the rebuild

Date: 2026-12-01
Branch: `main` at `b5d4308` (release 1.0.9), UI work in the working tree
Scope: the Flutter app in `app/`; `core/`, the JSON ABI and the recognizer are
out of scope and were not changed.

This audit records what the shipped interface was like and why the plan in
`INFINIT_UI_UX_PLAN.md` was needed. It is a structural audit, not a usability
study: no real-device timing or task-completion measurements were taken in this
pass, so none are claimed here.

## 1. Screen inventory (before)

Navigation was split across three surfaces at once:

| Surface | Contents |
| --- | --- |
| Header | logo, search button, settings button |
| Permanent side rail (`nav-side`) | the whole module tree, shown at ≥1320 dp |
| Bottom `NavigationBar` (phones) | a short list of destinations |
| Drawer | the same module tree again, plus search and breadcrumbs |

Screens reachable from that tree:

- Lab home (hero card, feature cards, ODE form card, examples)
- Solve — differential equations (`OdePage`)
- Wronskian, envelope / orthogonal trajectories, oblique trajectories
- Derivative, integral, limit, continuity, domain & range
- Function behaviour, tangent & normal, optimisation, related rates
- L'Hôpital, mean value theorem, Rolle, Cauchy, theorem catalogue
- Educational article (`derivative`), study library and study articles
- Taylor & Maclaurin, series convergence, partial derivatives
- Integral applications
- Linear algebra and the matrix / vector-space workbenches
- Settings, coming-soon curriculum slots, topic workbenches (PDE, transforms,
  numerical methods, physical models)

The audit found the same destination named differently in different places
(for example "Solve an equation" in the tree, "Differential equations" as a
group and "ODE" in older copy), and three independent navigation surfaces made
"where am I?" depend on which one the reader used last.

## 2. Structural problems

1. **Three navigations, no single model.** The rail, the drawer and the bottom
   bar each rendered their own version of the catalogue, so a new module had to
   be added in more than one place and the order could disagree.
2. **The drawer was a file tree, not a menu.** Opening it showed a long,
   collapsible hierarchy with breadcrumbs; the reader had to know the
   classification before they could navigate.
3. **The first-run tour was a modal.** It taught the old navigation, added one
   more thing to dismiss, and went stale as soon as the tree changed.
4. **Home was a form, not a starting point.** The hero preview and the ODE form
   card made the home screen look like one particular solver, while every other
   module was hidden in the tree.
5. **Duplicated components.** Several page-local cards, pills and section
   headers re-implemented what `widgets.dart` already had, with slightly
   different padding, radius and type scale.
6. **Brand mark was decorative.** The launcher icon carried a gradient/glow
   treatment that did not survive 16 px and could not be tinted with the active
   palette.
7. **Accessibility.** The header and ask-bar icon buttons had 36–40 px targets
   (below the 48 px guideline), and a long formula in the home examples row
   overflowed at 200 % text scale.
8. **New keys and stale catalogues.** English and Persian were complete; the
   other ten catalogues were complete only for older keys. New UI strings must
   be listed in `reports/i18n_gaps.md` until they are translated.

## 3. What the rebuild changed in this pass

- One navigation model: header + drawer on every width. No bottom bar and no
  permanent rail. Drawer destinations are Lab, All modules, Study library,
  History, Search, Settings, About, plus quick areas; the full tree lives in
  All modules and the command palette.
- No first-run tour.
- New Lab home: one ask bar (type / scan / write), recent and favourite
  problems, six areas, worked examples, and a "how to read a solution" card.
- History and About screens; History supports search, area filters, delete with
  Undo and re-opening a stored problem.
- New flat brand mark, launcher icons and in-app mark generated from one script.
- Header page title, always-visible hamburger, back arrow on inner screens, and
  the command-palette field at ≥880 dp.
- Tap targets raised to 48 px; the example formula scales down instead of
  overflowing at 200 % text.

## 4. Baseline evidence

- Baseline screenshots: the golden matrix in `app/test/goldens/matrix/`
  (home, workbench, settings × phone/tablet/desktop × light/dark ×
  en/fa/de/ar). The pre-rebuild versions are in git history at `b5d4308`.
- The previous test suite: 475 Flutter tests, all green before and after.
- Version shown in About is read from `kAppVersion` (`1.0.9`); the licence text
  is read from the repository `LICENSE` and the model licence from its own file.
- The ten non-en/fa catalogues currently miss exactly the keys listed under
  `## Complete list` in `reports/i18n_gaps.md`; no other gap was introduced.

## 5. Deliberately not measured

- Cold-start time and APK size: building release artifacts is the owner's call
  and no artifact was built in this pass.
- Real-device handwriting and camera UX: requires the Android device.
- Windows installer visuals and Myket panel sizes: require the owner / CI.

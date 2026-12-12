# Study library site

The English study library that ships with Infinit Lab. The build produces one
self-contained HTML file and copies it into the Flutter assets:

```sh
cd site
npm ci
node build.mjs
```

`build.mjs` inlines React, ReactDOM, htm and the article data, renders every
LaTeX formula to MathML with KaTeX, and writes:

- `site/index.html` — the reviewable deliverable.
- `app/assets/study/study_site.html` — the copy bundled with the app.

The output has no external requests: no CDN, web font, script or stylesheet is
fetched at runtime. Open `index.html` directly (`file://`) to work on it.

## Structure

- `articles.json` — exported from the live Dart model when the in-app library
  was retired. It is the content source of truth for the site.
- `src/app.js` — hash-routed React app: home, sections, articles, search,
  theme switch and the mobile drawer.
- `src/styles.css` — editorial theme; light, dark, print and mobile layouts.
- `src/brand-mark.png`, `src/favicon.png` — inlined as data URLs.
- `build.mjs` — single-file build.

## Routes

- `#/` — home.
- `#/section/<id>` — one shelf.
- `#/article/<id>` — one article.
- `?article=<id>` — fallback used by the Android chooser, which may drop a
  `content://` URI fragment.

Article IDs are the stable IDs the app used before the migration; do not rename
them without updating links.

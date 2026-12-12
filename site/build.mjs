// Builds the standalone study library: one offline HTML file with React,
// the article data and pre-rendered MathML inlined. No runtime request leaves
// the page. The result is also copied into the Flutter assets.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import katex from 'katex';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..');

const read = (relative) => fs.readFileSync(path.join(here, relative), 'utf8');
const moduleFile = (relative) => fs.readFileSync(path.join(here, 'node_modules', relative), 'utf8');

const data = JSON.parse(read('articles.json'));
const brandMark = fs.readFileSync(path.join(here, 'src', 'brand-mark.png')).toString('base64');
const favicon = fs.readFileSync(path.join(here, 'src', 'favicon.png')).toString('base64');

const failures = [];
function renderMath(latex, displayMode) {
  try {
    const html = katex.renderToString(latex, {
      output: 'mathml',
      displayMode,
      throwOnError: true,
      strict: 'ignore',
      trust: false,
    });
    return html.replace(/^<span class="katex">/, '').replace(/<\/span>$/, '');
  } catch (error) {
    failures.push(`${latex}\n  ${error.message}`);
    return '';
  }
}

function math(view, displayMode) {
  if (!view) return null;
  return {
    plain: view.plain,
    pretty: view.pretty,
    html: view.latex ? renderMath(view.latex, displayMode) : null,
  };
}

function rich(text) {
  const parts = [];
  const pattern = /\$([^$]+)\$/g;
  let last = 0;
  let match;
  while ((match = pattern.exec(text)) !== null) {
    if (match.index > last) {
      parts.push({ type: 'text', text: text.slice(last, match.index) });
    }
    parts.push({ type: 'math', html: renderMath(match[1], false) });
    last = pattern.lastIndex;
  }
  if (last < text.length) parts.push({ type: 'text', text: text.slice(last) });
  return parts;
}

function plainText(value) {
  return value
    .replace(/\$[^$]*\$/g, ' ')
    .replace(/\s+/g, ' ')
    .trim();
}

const sectionById = new Map(data.sections.map((section) => [section.id, section]));
const groupTitle = (sectionId, groupId) => {
  const section = sectionById.get(sectionId);
  const group = section && section.groups.find((entry) => entry.id === groupId);
  return group ? group.title : '';
};

const articles = data.articles.map((article) => {
  const searchParts = [
    article.title,
    article.subtitle,
    sectionById.get(article.section)?.title || '',
    groupTitle(article.section, article.group),
    article.shortAnswer,
    ...article.keyIdeas,
    ...article.theory,
    article.pitfalls,
    ...article.examples.flatMap((example) => [
      example.problem,
      example.answer,
      ...example.steps.flatMap((step) => [step.title, step.detail]),
    ]),
    ...article.links.map((link) => link.label),
  ];
  return {
    id: article.id,
    section: article.section,
    group: article.group,
    title: article.title,
    subtitle: article.subtitle,
    shortAnswer: rich(article.shortAnswer),
    shortMath: math(article.shortMath, true),
    keyIdeas: article.keyIdeas.map(rich),
    theory: article.theory.map(rich),
    pitfalls: rich(article.pitfalls),
    examples: article.examples.map((example) => ({
      problem: rich(example.problem),
      answer: rich(example.answer),
      answerMath: math(example.answerMath, true),
      steps: example.steps.map((step) => ({
        title: rich(step.title),
        detail: rich(step.detail),
        math: step.math ? math(step.math, false) : null,
      })),
    })),
    links: article.links,
    search: plainText(searchParts.join(' ')).toLowerCase(),
  };
});

if (failures.length) {
  console.error(`KaTeX failed on ${failures.length} formula(s):\n` + failures.join('\n\n'));
  process.exit(1);
}
if (articles.length !== 25) {
  console.error(`Expected 25 articles, found ${articles.length}`);
  process.exit(1);
}

const siteData = {
  sections: data.sections.map((section) => ({
    id: section.id,
    title: section.title,
    subtitle: section.subtitle,
    groups: section.groups,
  })),
  articles,
};

const escapedData = JSON.stringify(siteData).replace(/</g, '\\u003c');
const styles = read('src/styles.css').replaceAll('__BRAND_MARK__', `data:image/png;base64,${brandMark}`);
const app = read('src/app.js');
const react = moduleFile('react/umd/react.production.min.js');
const reactDom = moduleFile('react-dom/umd/react-dom.production.min.js');
const htm = moduleFile('htm/dist/htm.umd.js');

const document = `<!doctype html>
<html lang="en" data-theme="light">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark">
<title>Study library · Infinit Lab</title>
<meta name="description" content="Twenty-five self-contained mathematics articles from Infinit Lab: calculus, differential equations, linear algebra and geometry, with worked examples.">
<link rel="icon" type="image/png" href="data:image/png;base64,${favicon}">
<script>
(function () {
  try {
    var stored = localStorage.getItem('infinit-study-theme');
    if (stored !== 'light' && stored !== 'dark') {
      stored = window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
    }
    document.documentElement.dataset.theme = stored;
  } catch (error) {
    document.documentElement.dataset.theme = 'light';
  }
})();
</script>
<style>
${styles}
</style>
</head>
<body>
<div id="root"></div>
<noscript>This study library needs JavaScript enabled in the browser.</noscript>
<script>${react}</script>
<script>${reactDom}</script>
<script>${htm}</script>
<script>window.STUDY_DATA=${escapedData};</script>
<script>${app}</script>
</body>
</html>
`;

const outFile = path.join(here, 'index.html');
fs.writeFileSync(outFile, document);
const assetDir = path.join(root, 'app', 'assets', 'study');
fs.mkdirSync(assetDir, { recursive: true });
fs.writeFileSync(path.join(assetDir, 'study_site.html'), document);

const bytes = Buffer.byteLength(document);
console.log(`study site: ${(bytes / 1024).toFixed(1)} KiB, ${articles.length} articles`);
console.log(`wrote ${path.relative(root, outFile)}`);
console.log(`wrote ${path.relative(root, path.join(assetDir, 'study_site.html'))}`);

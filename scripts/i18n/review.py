#!/usr/bin/env python3
"""Build an offline review sheet for non-translator owners.

The tool compares every selected translation against the English source and
writes a review kit under `reports/i18n/review/` (git-ignored):

    review.html   self-contained page with filters, flags and decision fields
    review.tsv    spreadsheet-friendly table (source, translation, reference)
    review.json   exact rows used by the HTML/TSV output

Rows show the English source, the target translation, the Persian (`fa`)
reference when available, optional back-translations supplied via
`--backtranslations`, and the automated checks (placeholder, template,
formula, untranslated-English).  Decisions made in the HTML page stay in the
browser and can be exported as JSON without any network access.

Examples:
    python3 scripts/i18n/review.py --keys-file reports/i18n/review_keys.txt \\
        --locales de,es,fr,ru
    python3 scripts/i18n/review.py --keys ui.solve,ui.cancel
    python3 scripts/i18n/review.py --all
"""

from __future__ import annotations

import argparse
import json
import pathlib
from typing import Iterable

from common import (
    ROOT,
    english_prose,
    formula_tokens,
    load_catalogue,
    load_manifest,
    manifest_entries,
    message_problems,
    placeholders,
    validate_translation,
)

DEFAULT_OUT_DIR = "reports/i18n/review"


def _read_keys_file(path: pathlib.Path) -> list[str]:
    text = path.read_text(encoding="utf-8").strip()
    if not text:
        return []
    if text.startswith("["):
        values = json.loads(text)
        if not isinstance(values, list):
            raise SystemExit(f"expected a JSON list of keys in {path}")
        return [str(value) for value in values]
    keys: list[str] = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        keys.append(line.split("\t", 1)[0].strip())
    return keys


def _load_backtranslations(path: pathlib.Path | None) -> dict[tuple[str, str], str]:
    if path is None:
        return {}
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise SystemExit(f"expected a JSON object in {path}")
    result: dict[tuple[str, str], str] = {}
    for first, value in data.items():
        if isinstance(value, dict):
            for second, text in value.items():
                if not isinstance(text, str):
                    continue
                # Accept {locale: {key: text}} and {key: {locale: text}}.
                if first in {"en", "fa", "de", "es", "fr", "ru"} and second not in {
                    "en",
                    "fa",
                    "de",
                    "es",
                    "fr",
                    "ru",
                }:
                    result[(first, second)] = text
                else:
                    result[(second, first)] = text
    return result


def _check_labels(
    code: str,
    source: str,
    translation: str | None,
) -> list[str]:
    if translation is None:
        return ["missing"]
    if not str(translation).strip():
        return ["empty"]
    checks: list[str] = []
    if placeholders(source) != placeholders(translation):
        checks.append("placeholder mismatch")
    if message_problems(source, translation, code):
        checks.append("template mismatch")
    if formula_tokens(source) != formula_tokens(translation):
        checks.append("formula mismatch")
    if code != "en" and translation == source and english_prose(translation):
        checks.append("untranslated English")
    if not checks and validate_translation(source, translation, code):
        checks.append("needs review")
    return checks


def _selected_locales(root: pathlib.Path, raw: str | None) -> list[str]:
    entries = manifest_entries(root)
    codes = [entry.code for entry in entries]
    if raw is None:
        shipping = [entry.code for entry in entries if entry.status == "shipping"]
        return [code for code in shipping if code != "en"]
    selected = [code.strip() for code in raw.split(",") if code.strip()]
    unknown = [code for code in selected if code not in codes]
    if unknown:
        raise SystemExit(f"unknown locale(s): {', '.join(unknown)}")
    return selected


def _flagged_keys(
    root: pathlib.Path,
    locales: Iterable[str],
    english: dict[str, str],
) -> list[str]:
    flagged: set[str] = set()
    for code in locales:
        catalogue = load_catalogue(root, code) or {}
        for key, source in english.items():
            if key.startswith("__meta."):
                continue
            translation = catalogue.get(key)
            if _check_labels(code, source, translation):
                flagged.add(key)
    return sorted(flagged)


def select_keys(
    root: pathlib.Path,
    locales: list[str],
    *,
    all_keys: bool = False,
    keys: list[str] | None = None,
    keys_file: pathlib.Path | None = None,
) -> list[str]:
    english = load_catalogue(root, "en")
    if english is None:
        raise SystemExit(f"missing source catalogue: {root / 'app/assets/i18n/en.json'}")
    available = {key for key in english if not key.startswith("__meta.")}
    if keys_file is not None:
        requested = _read_keys_file(keys_file)
    elif keys:
        requested = keys
    elif all_keys:
        requested = sorted(available)
    else:
        requested = _flagged_keys(root, locales, english)
    unknown = [key for key in requested if key not in available]
    if unknown:
        raise SystemExit(
            "unknown key(s): " + ", ".join(unknown[:10])
            + (f" (+{len(unknown) - 10} more)" if len(unknown) > 10 else "")
        )
    seen: set[str] = set()
    ordered: list[str] = []
    for key in requested:
        if key not in seen:
            seen.add(key)
            ordered.append(key)
    return ordered


def build_review(
    root: pathlib.Path,
    locales: list[str],
    keys: list[str],
    backtranslations: dict[tuple[str, str], str] | None = None,
    title: str | None = None,
) -> dict:
    english = load_catalogue(root, "en")
    if english is None:
        raise SystemExit(f"missing source catalogue: {root / 'app/assets/i18n/en.json'}")
    backtranslations = backtranslations or {}
    catalogues = {code: load_catalogue(root, code) or {} for code in locales}
    persian = load_catalogue(root, "fa") or {}

    rows: list[dict] = []
    for key in keys:
        source = english[key]
        for code in locales:
            translation = catalogues[code].get(key)
            checks = _check_labels(code, source, translation)
            rows.append(
                {
                    "key": key,
                    "locale": code,
                    "source": source,
                    "translation": translation if translation is not None else "",
                    "status": "ok" if not checks else "flagged",
                    "checks": checks,
                    "persian_reference": persian.get(key, "") if code != "fa" else "",
                    "back_translation": backtranslations.get((code, key), ""),
                }
            )

    return {
        "schema": 1,
        "title": title or "i18n review",
        "keys": keys,
        "locales": locales,
        "rows": rows,
        "summary": {
            "rows": len(rows),
            "flagged": sum(1 for row in rows if row["status"] == "flagged"),
            "ok": sum(1 for row in rows if row["status"] == "ok"),
        },
    }


def _tsv_cell(value: object) -> str:
    return str(value).replace("\t", " ").replace("\r", "").replace("\n", "\\n")


def render_tsv(review: dict) -> str:
    header = [
        "key",
        "locale",
        "status",
        "checks",
        "source",
        "translation",
        "persian_reference",
        "back_translation",
        "decision",
        "note",
    ]
    lines = ["\t".join(header)]
    for row in review["rows"]:
        lines.append(
            "\t".join(
                _tsv_cell(value)
                for value in (
                    row["key"],
                    row["locale"],
                    row["status"],
                    ", ".join(row["checks"]),
                    row["source"],
                    row["translation"],
                    row["persian_reference"],
                    row["back_translation"],
                    "",
                    "",
                )
            )
        )
    return "\n".join(lines) + "\n"


HTML_TEMPLATE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>__TITLE__</title>
<style>
  :root { color-scheme: light dark; --line: #8884; --muted: #888; --flag: #c0392b; --ok: #1e8449; }
  body { font: 14px/1.5 system-ui, sans-serif; margin: 0; padding: 16px; }
  h1 { font-size: 18px; margin: 0 0 4px; }
  .summary { color: var(--muted); margin-bottom: 12px; }
  .toolbar { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-bottom: 12px; position: sticky; top: 0; padding: 8px 0; background: Canvas; }
  input, select, button { font: inherit; padding: 4px 6px; }
  table { border-collapse: collapse; width: 100%; }
  th, td { border: 1px solid var(--line); padding: 6px 8px; vertical-align: top; text-align: left; }
  th { position: sticky; top: 54px; background: Canvas; }
  td.text { white-space: pre-wrap; max-width: 34ch; }
  .badge { display: inline-block; border-radius: 999px; padding: 0 6px; font-size: 12px; border: 1px solid currentColor; margin: 1px; }
  .badge.flag { color: var(--flag); }
  .badge.ok { color: var(--ok); }
  tr[data-status="flagged"] td:first-child { border-left: 3px solid var(--flag); }
  .muted { color: var(--muted); font-size: 12px; }
  [dir="rtl"] { text-align: right; }
  .key { font-family: ui-monospace, monospace; font-size: 12px; word-break: break-all; }
</style>
</head>
<body>
<h1>__TITLE__</h1>
<div class="summary" id="summary"></div>
<div class="toolbar">
  <label>Locale <select id="locale"><option value="">all</option></select></label>
  <label>Status <select id="status"><option value="">all</option><option value="flagged">flagged</option><option value="ok">ok</option></select></label>
  <label>Decision <select id="decision"><option value="">all</option><option value="pending">pending</option><option value="approved">approved</option><option value="needs-change">needs change</option></select></label>
  <input id="search" placeholder="search key or text" size="24">
  <button id="export-json">Export decisions JSON</button>
  <button id="export-tsv">Export decisions TSV</button>
  <button id="reset">Reset decisions</button>
</div>
<table>
  <thead><tr>
    <th>Key</th><th>Locale</th><th>Checks</th><th>English source</th><th>Translation</th><th>Persian reference (fa)</th><th>Back-translation</th><th>Decision</th><th>Note</th>
  </tr></thead>
  <tbody id="rows"></tbody>
</table>
<script id="review-data" type="application/json">__DATA__</script>
<script>
(() => {
  const data = JSON.parse(document.getElementById('review-data').textContent);
  const storageKey = 'infinit-i18n-review:' + data.title;
  let decisions = {};
  try { decisions = JSON.parse(localStorage.getItem(storageKey) || '{}') || {}; } catch (_) {}
  const rowId = (row) => row.locale + '|' + row.key;
  const save = () => { try { localStorage.setItem(storageKey, JSON.stringify(decisions)); } catch (_) {} };
  const esc = (value) => String(value).replace(/[&<>"]/g, (ch) => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[ch]));
  const localeSelect = document.getElementById('locale');
  for (const locale of data.locales) {
    const opt = document.createElement('option');
    opt.value = locale; opt.textContent = locale; localeSelect.appendChild(opt);
  }
  const tbody = document.getElementById('rows');
  const summary = document.getElementById('summary');
  function decisionOf(row) {
    const entry = decisions[rowId(row)];
    return (entry && entry.decision) || 'pending';
  }
  function render() {
    const locale = localeSelect.value;
    const status = document.getElementById('status').value;
    const decision = document.getElementById('decision').value;
    const query = document.getElementById('search').value.trim().toLowerCase();
    const fragment = document.createDocumentFragment();
    let shown = 0, approved = 0, needs = 0;
    for (const row of data.rows) {
      const currentDecision = decisionOf(row);
      if (currentDecision === 'approved') approved++;
      if (currentDecision === 'needs-change') needs++;
      if (locale && row.locale !== locale) continue;
      if (status && row.status !== status) continue;
      if (decision && currentDecision !== decision) continue;
      if (query) {
        const hay = [row.key, row.locale, row.source, row.translation, row.persian_reference, row.back_translation].join(' ').toLowerCase();
        if (!hay.includes(query)) continue;
      }
      shown++;
      const tr = document.createElement('tr');
      tr.dataset.status = row.status;
      const badges = row.checks.length
        ? row.checks.map((c) => `<span class="badge flag">${esc(c)}</span>`).join('')
        : '<span class="badge ok">ok</span>';
      const refDir = row.locale === 'fa' ? '' : ' dir="rtl"';
      const note = (decisions[rowId(row)] && decisions[rowId(row)].note) || '';
      tr.innerHTML = `
        <td class="key">${esc(row.key)}</td>
        <td>${esc(row.locale)}</td>
        <td>${badges}</td>
        <td class="text">${esc(row.source)}</td>
        <td class="text">${esc(row.translation)}</td>
        <td class="text"${refDir}>${esc(row.persian_reference)}</td>
        <td class="text">${esc(row.back_translation)}</td>
        <td><select class="decision"><option value="pending">pending</option><option value="approved">approved</option><option value="needs-change">needs change</option></select></td>
        <td><input class="note" size="18"></td>`;
      tr.querySelector('.decision').value = currentDecision;
      tr.querySelector('.note').value = note;
      tr.querySelector('.decision').addEventListener('change', (event) => {
        const entry = decisions[rowId(row)] || {};
        entry.decision = event.target.value;
        decisions[rowId(row)] = entry; save(); render();
      });
      tr.querySelector('.note').addEventListener('input', (event) => {
        const entry = decisions[rowId(row)] || {};
        entry.note = event.target.value;
        decisions[rowId(row)] = entry; save();
      });
      fragment.appendChild(tr);
    }
    tbody.replaceChildren(fragment);
    summary.textContent = `${data.summary.rows} rows, ${data.summary.flagged} flagged, ${data.summary.ok} ok · shown ${shown} · approved ${approved} · needs change ${needs}`;
  }
  function download(name, text, type) {
    const blob = new Blob([text], {type});
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url; link.download = name; link.click();
    URL.revokeObjectURL(url);
  }
  function exportDecisions() {
    const payload = {title: data.title, decisions: {}};
    for (const row of data.rows) {
      const entry = decisions[rowId(row)] || {decision: 'pending', note: ''};
      payload.decisions[row.key] = payload.decisions[row.key] || {};
      payload.decisions[row.key][row.locale] = {decision: entry.decision || 'pending', note: entry.note || ''};
    }
    download('review-decisions.json', JSON.stringify(payload, null, 2) + '\\n', 'application/json');
  }
  function exportTsv() {
    const header = ['key','locale','status','checks','source','translation','persian_reference','back_translation','decision','note'];
    const cell = (value) => String(value ?? '').replace(/\\t/g, ' ').replace(/\\r/g, '').replace(/\\n/g, '\\\\n');
    const lines = [header.join('\\t')];
    for (const row of data.rows) {
      const entry = decisions[rowId(row)] || {};
      lines.push([row.key,row.locale,row.status,row.checks.join(', '),row.source,row.translation,row.persian_reference,row.back_translation,entry.decision || 'pending',entry.note || ''].map(cell).join('\\t'));
    }
    download('review-decisions.tsv', lines.join('\\n') + '\\n', 'text/tab-separated-values');
  }
  for (const id of ['locale', 'status', 'decision']) {
    document.getElementById(id).addEventListener('change', render);
  }
  document.getElementById('search').addEventListener('input', render);
  document.getElementById('export-json').addEventListener('click', exportDecisions);
  document.getElementById('export-tsv').addEventListener('click', exportTsv);
  document.getElementById('reset').addEventListener('click', () => {
    if (!confirm('Reset all local decisions?')) return;
    decisions = {}; save(); render();
  });
  render();
})();
</script>
</body>
</html>
"""


def render_html(review: dict) -> str:
    title = str(review.get("title", "i18n review"))
    data = json.dumps(review, ensure_ascii=False).replace("</", "<\\/")
    return (
        HTML_TEMPLATE.replace("__TITLE__", title)
        .replace("__DATA__", data)
    )


def main(
    argv: list[str] | None = None,
    *,
    root: pathlib.Path = ROOT,
) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--locales", help="comma-separated locale codes")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--all", action="store_true", help="review every key")
    selection.add_argument("--keys", help="comma-separated key names")
    selection.add_argument("--keys-file", help="file with one key per line or JSON list")
    parser.add_argument(
        "--backtranslations",
        help="optional JSON mapping locale->key->text or key->locale->text",
    )
    parser.add_argument(
        "--out-dir",
        default=DEFAULT_OUT_DIR,
        help=f"output directory relative to repository root (default: {DEFAULT_OUT_DIR})",
    )
    parser.add_argument("--title", default="i18n review", help="HTML title")
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args(argv)

    root = pathlib.Path(root)
    locales = _selected_locales(root, args.locales)
    keys_file = pathlib.Path(args.keys_file) if args.keys_file else None
    keys = select_keys(
        root,
        locales,
        all_keys=args.all,
        keys=[key.strip() for key in args.keys.split(",") if key.strip()]
        if args.keys
        else None,
        keys_file=keys_file,
    )
    backtranslations = _load_backtranslations(
        pathlib.Path(args.backtranslations) if args.backtranslations else None
    )
    review = build_review(root, locales, keys, backtranslations, args.title)

    out_dir = pathlib.Path(args.out_dir)
    if not out_dir.is_absolute():
        out_dir = root / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)
    json_path = out_dir / "review.json"
    tsv_path = out_dir / "review.tsv"
    html_path = out_dir / "review.html"
    json_path.write_text(
        json.dumps(review, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    tsv_path.write_text(render_tsv(review), encoding="utf-8")
    html_path.write_text(render_html(review), encoding="utf-8")

    if not args.quiet:
        base = out_dir.relative_to(root) if out_dir.is_relative_to(root) else out_dir
        print(f"wrote {base}/review.html, review.tsv and review.json")
        print(
            f"  keys {len(review['keys'])}, locales {', '.join(locales)}, "
            f"rows {review['summary']['rows']}, flagged {review['summary']['flagged']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

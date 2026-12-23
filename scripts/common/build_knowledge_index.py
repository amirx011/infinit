#!/usr/bin/env python3
"""Build the bundled offline knowledge index for the assistant.

The index is a deterministic SQLite database with an external-content FTS5
table (BM25 ranking).  Sources are the 65 articles embedded in
`app/assets/study/study_site.html` plus a short built-in user guide
(`INFINIT_USAGE`).  Internal engineering documents are intentionally excluded.

Run from any directory:

    python3 scripts/common/build_knowledge_index.py
"""

from __future__ import annotations

import hashlib
import html
import json
import pathlib
import re
import sqlite3
from typing import Iterable

ROOT = pathlib.Path(__file__).resolve().parents[2]
STUDY_SITE = ROOT / "app" / "assets" / "study" / "study_site.html"
OUT_DIR = ROOT / "app" / "assets" / "assistant" / "knowledge"
DB_PATH = OUT_DIR / "assistant_docs.sqlite"
MANIFEST_PATH = OUT_DIR / "knowledge_manifest.json"
SCHEMA_VERSION = 1
STUDY_ARTICLE_COUNT = 65
GUIDE_VERSION = 1
MAX_CHUNK_CHARS = 1500
ANNOTATION_RE = re.compile(
    r'<annotation[^>]*encoding="application/x-tex"[^>]*>(.*?)</annotation>',
    re.DOTALL,
)
TAG_RE = re.compile(r"<[^>]+>")

USAGE_GUIDE = [
    (
        "input-syntax",
        "Input syntax",
        """
infinit accepts plain-text mathematics, not LaTeX. Type expressions the way you would write them on paper. Spaces are ignored. Common Unicode symbols are normalised, including the minus sign, multiplication sign, division sign, pi, infinity, and Persian or Arabic digits.

Operators: use +, -, *, /, and ^ (or **) for power. Powers are right-associative, so 2^3^2 is 512. Juxtaposition multiplies: 2x, 3(x+1), (x+1)(x-1), and 2xy work. The name x2 is a variable, not x*2; write 2*x or 2x. Parentheses (), square brackets [], braces {}, and absolute value |x| are accepted.

Numbers stay exact. Decimals such as 0.25 become fractions, and results stay rational/symbolic unless you ask for evalf(...) or the quantity is numeric by nature. Use a dot for decimals (2.5, not 2,5). Exact integers are signed 64-bit and overflowing powers are refused rather than rounded.

Functions: sin, cos, tan, cot, sec, csc, asin, acos, atan, sinh, cosh, tanh, asinh, acosh, atanh, exp, ln, log, sqrt, abs. log is the natural logarithm, the same as ln. Function names are case-insensitive. e and pi are symbolic constants. An unknown name is an error rather than a new function.

Equations and systems: x^2 - 4 = 0 is solved, while x^2 - 4 alone is only simplified. A single = never defines anything; definitions in the notebook use := such as a := 3 or f(x) := x^2. Use solve(equation, variable) when the variable is ambiguous. solve_system([x+y = 3, x-y = 1], [x, y]) solves a linear system. Inequalities such as x^2 - 1 > 0 return real intervals.

Calculus calls: diff(expr, x), diff(expr, x, 2), d/dx(expr), integral(expr, x), integral(expr, x, a, b), lim(expr, x->0), sum(expr, n=1, inf), product(...), taylor(...), series(...), and subs(expr, x=3). Limits use ->, including x->inf, x->-inf, x->0+, and x->0-.

Differential equations: y' = y, y'' + y = 0, dy/dx = y, and differential forms such as (x+y)dx + (x+2y)dy = 0 are recognised. Initial conditions follow the equation after a comma: y' = y^2, y(0) = 1. A second-order equation needs y(0) and y'(0). Use ode(...) or dsolve(...) to force the differential-equation path. Integration constants are C, C2, C3, and so on. Partial derivatives may be written u_t = u_xx or with the partial sign. Matrices use bracketed rows such as [[1, 2], [3, 4]]; a lone matrix returns its determinant, while det, inverse, rank, rref, transpose, trace, eigenvalues and multiply are named calls.

Notebook cells are classified before evaluation: := defines and reuses values in later cells, y' or y'' selects an ODE, u_t or u_xx selects a PDE, [[...]] or bracket-free rows select a matrix, and everything else goes to the exact kernel. Use Out[] to refer to a previous output. The editor templates insert integral, lim, diff, sum, det, solve, definitions, Out[], and y' = patterns. Exact kernels refuse unsupported problems with a diagnostic instead of guessing; for example an ODE outside the exact families returns ode.f16.""".strip(),
    ),
    (
        "2d-editor",
        "2D math editor",
        """
Each notebook code cell has two input modes. Text input is the plain-text editor. The 2D math editor is a native visual tree for fractions, roots, powers and big operators; it is not a WebView and works with touch or a keyboard. Toggle with the function/keyboard icon at the right edge of the cell, or start from the cell templates.

In the 2D editor, typing / turns the factor before the caret into a fraction with an empty denominator. Typing ^ creates a power with an exponent slot. The radical key or typing sqrt creates a square root. Completing the words sin, cos, tan, ln, log, exp, sqrt, pi, inf, int, sum, or lim converts them into structured nodes; typing h after sin, cos, or tan upgrades it to the hyperbolic function. The on-screen palette supplies digits, variables x y t n, arithmetic operators, parentheses, =, comma, arrow, infinity, pi, square root, fraction, power, integral, sum, and limit. Arrow keys move between slots and nodes, Backspace deletes or unwraps an empty fraction, and Delete removes forward.

While 2D mode is active the visual tree is the source of truth: every edit writes canonical plain-text syntax back into the cell, so the live preview, history, and exact kernel always see one expression. Switching back to text mode reloads the canonical expression into text. The preview is a debounced format-only parse and never solves; it shows MathJax-style typesetting and ambiguity chips such as alternate readings when the parser reports them. Running a cell uses its play button, Ctrl+Enter, or Cmd+Enter. Shift+Enter runs and moves to the next cell or adds a new cell. Alt+Arrow Up and Alt+Arrow Down move the current cell. Enter in the 2D editor evaluates the cell; Shift+Enter evaluates and advances.

A cell can be switched between code and markdown from its menu. Markdown cells render text and support $...$ inline math and $$...$$ display math. Use named definitions in earlier cells rather than copying expressions between cells so later cells reuse the environment. If a result becomes stale after a definition changes, re-run the stale cell. The cell menu can move, duplicate, delete, or export an individual cell as Markdown, JSON, or plain text.""".strip(),
    ),
    (
        "local-models",
        "Local model settings",
        """
The assistant runs language models locally on the device; models are GGUF files stored by the app and are never sent to a remote server by the default setup. Open the assistant's model manager to choose a model. The manager has three tabs: Catalog lists vetted models ordered from best to worst quality with their size, RAM requirement, and quantization; Hugging Face accepts a repository ID or a direct .gguf link, with an optional mirror host and access token for gated repositories; Installed lists models already on this device and lets you select the active one, inspect a missing-file warning, re-locate a moved file, or delete a model.

Downloads go to a temporary .part file, resume when possible, verify the SHA-256 checksum, inspect the GGUF header, check free disk space, and only then install the file. Invalid, incomplete, or checksum-mismatched files are rejected and removed. On desktop, importing a local .gguf defaults to linking the file in place; copy mode duplicates it into app storage. On Android, importing copies the content stream into app storage. A low-memory warning can appear if the model is larger than available memory; choose a smaller quantization/model or close other apps if it appears.

Per-model settings are saved in Model settings: Chat template (Auto from GGUF, ChatML, Llama 3, or Gemma), Tool calling (lets the model call Infinit's exact calculation tools), Thinking mode for hybrid reasoning models, and Context window (n_ctx). The app-level assistant settings choose worker threads (automatic or fixed) and the context window. Changes apply the next time a model loads, not in the middle of a generation. All exact mathematics still runs in Infinit's native C++ core; the language model only explains or routes to those tools, so a model without tool calling can still chat but cannot request new exact computations. If no model is loaded, the assistant can still report the exact-core result and explain that a model is unavailable.""".strip(),
    ),
    (
        "assistant",
        "Assistant usage",
        """
The assistant is available from the floating assistant button on app pages and from the Assistant page. Ask in English, Persian, or another supported language. It has separate lanes: greetings and small talk stay fast with no tools; questions about the currently visible result explain the page context; conceptual mathematics questions retrieve grounded excerpts from the bundled offline study library; exact calculations such as solve, diff, integral, limit, matrix operations, and ODEs call the native exact core through whitelisted tools; and general questions outside mathematics and the app use general knowledge with an honest source note.

The assistant can see a filtered snapshot of the visible ResultView (problem, answer, steps, checks, warnings), the active curriculum article, and the last notebook cells. Use it to ask "why was this step used?" or "explain this result" on a page. For calculations it shows a tool trace and verification badges; exact-core results are authoritative and the model's prose must not contradict them. The harness limits tool calls (at most three per turn), breaks repeated calls, checks arguments before FFI, and keeps structured tool schemas out of greetings to save memory and KV-cache work.

Study-library explanations are grounded in the article excerpt attached under [reference] and should name the article. Citations point to preserved chunks with exact document_id, title, section, source_uri, and chunk_id; do not invent titles, section names, URIs, or chunk ids. If the library has no matching article, the assistant says so and labels the answer as its own knowledge rather than claiming the app provided it. It never invents exact symbolic or numeric computations; those come from the exact core. For differential equations it reports the method family and verification checks from the core, and when a family is unsupported it reports the named refusal instead of a guessed answer.

Model reasoning is streamed separately from the final answer. Reasoning/tool traces can be collapsed; a stopped response should be treated as incomplete. If the local engine is unavailable, out of memory, or the model file is missing, the assistant reports a model error; check the model manager and active model. The assistant is offline-first: documentation retrieval uses a local read-only SQLite FTS5 index copied from the app bundle, and optional semantic reranking is disabled by default to keep mobile memory low.""".strip(),
    ),
]


def sha256_file(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def _load_study_data(path: pathlib.Path) -> dict:
    html_text = path.read_text(encoding="utf-8")
    marker = "window.STUDY_DATA="
    start = html_text.find(marker)
    if start < 0:
        raise SystemExit("build_knowledge_index: window.STUDY_DATA not found")
    begin = html_text.find("{", start + len(marker))
    if begin < 0:
        raise SystemExit("build_knowledge_index: malformed STUDY_DATA")
    data, _ = json.JSONDecoder().raw_decode(html_text[begin:])
    if not isinstance(data, dict):
        raise SystemExit("build_knowledge_index: STUDY_DATA is not an object")
    return data


def _clean(text: str) -> str:
    text = html.unescape(text)
    text = text.replace("\u00a0", " ")
    text = "".join(ch for ch in text if ch == "\n" or ord(ch) >= 32)
    return re.sub(r"\s+", " ", text).strip()


def _math_tex(html_text: str) -> str:
    match = ANNOTATION_RE.search(html_text)
    if match:
        return _clean(match.group(1))
    return _clean(TAG_RE.sub("", html_text))


def _blocks_text(value: object) -> str:
    parts: list[str] = []

    def visit(node: object) -> None:
        if isinstance(node, list):
            for item in node:
                visit(item)
        elif isinstance(node, dict):
            kind = str(node.get("type", ""))
            if kind == "text":
                text = _clean(str(node.get("text", "")))
                if text:
                    parts.append(text)
            elif kind == "math":
                tex = _math_tex(str(node.get("html", "")))
                if tex:
                    parts.append(f"${tex}$")
            elif "text" in node:
                visit(node["text"])
        elif isinstance(node, str):
            text = _clean(node)
            if text:
                parts.append(text)

    visit(value)
    return " ".join(parts).strip()


def _short_math(value: object) -> str:
    if not isinstance(value, dict):
        return ""
    for key in ("plain", "pretty"):
        text = _clean(str(value.get(key, "")))
        if text:
            return text
    return ""


def _split_long(text: str, max_chars: int) -> list[str]:
    if len(text) <= max_chars:
        return [text]
    words = text.split()
    chunks: list[str] = []
    current = ""
    for word in words:
        candidate = f"{current} {word}".strip()
        if current and len(candidate) > max_chars:
            chunks.append(current)
            current = word
        else:
            current = candidate
    if current:
        chunks.append(current)
    return chunks


def _pack(paragraphs: Iterable[str], max_chars: int = MAX_CHUNK_CHARS) -> list[str]:
    pieces: list[str] = []
    for paragraph in paragraphs:
        text = _clean(paragraph)
        if not text:
            continue
        pieces.extend(_split_long(text, max_chars))
    chunks: list[str] = []
    current = ""
    for piece in pieces:
        candidate = f"{current}\n\n{piece}" if current else piece
        if current and len(candidate) > max_chars:
            chunks.append(current)
            current = piece
        else:
            current = candidate
    if current:
        chunks.append(current)
    return chunks


def build_chunks() -> tuple[list[dict], list[dict], str]:
    data = _load_study_data(STUDY_SITE)
    article_list = data.get("articles")
    if not isinstance(article_list, list) or len(article_list) != STUDY_ARTICLE_COUNT:
        count = len(article_list) if isinstance(article_list, list) else 0
        raise SystemExit(
            f"build_knowledge_index: expected {STUDY_ARTICLE_COUNT} articles, got {count}"
        )
    section_titles = {
        str(item.get("id", "")): _clean(str(item.get("title", "")))
        for item in data.get("sections", [])
        if isinstance(item, dict)
    }
    documents: list[dict] = []
    chunks: list[dict] = []
    seen_ids: set[str] = set()

    def add_document(document_id: str, title: str, section: str,
                     source_uri: str, kind: str, order: int) -> None:
        documents.append({
            "document_id": document_id,
            "title": title,
            "section": section,
            "source_uri": source_uri,
            "kind": kind,
            "article_order": order,
        })

    def add_chunks(document_id: str, title: str, section_prefix: str,
                   source_uri: str, heading: str, texts: list[str]) -> None:
        ordinal = sum(1 for item in chunks if item["document_id"] == document_id)
        for text in texts:
            if not text.strip():
                continue
            chunks.append({
                "chunk_id": f"{document_id}#{ordinal}",
                "document_id": document_id,
                "title": title,
                "section": f"{section_prefix} - {heading}" if section_prefix else heading,
                "source_uri": source_uri,
                "ordinal": ordinal,
                "text": _clean(text),
            })
            ordinal += 1

    for order, article in enumerate(article_list):
        if not isinstance(article, dict):
            raise SystemExit("build_knowledge_index: article is not an object")
        article_id = _clean(str(article.get("id", "")))
        title = _clean(str(article.get("title", "")))
        if not article_id or not title or article_id in seen_ids:
            raise SystemExit(f"build_knowledge_index: bad article id {article_id!r}")
        seen_ids.add(article_id)
        category_id = _clean(str(article.get("section", "")))
        category = section_titles.get(category_id, category_id or "Study library")
        document_id = f"study:{article_id}"
        source_uri = f"assets/study/study_site.html#{article_id}"
        add_document(document_id, title, category, source_uri, "study", order)

        overview_parts = [
            _clean(str(article.get("subtitle", ""))),
            _blocks_text(article.get("shortAnswer")),
        ]
        formula = _short_math(article.get("shortMath"))
        if formula:
            overview_parts.append(f"Key formula: {formula}")
        overview = "\n".join(part for part in overview_parts if part)
        add_chunks(document_id, title, category, source_uri, "Overview", [overview])

        ideas = [
            _blocks_text(item) for item in (article.get("keyIdeas") or [])
            if _blocks_text(item)
        ]
        add_chunks(document_id, title, category, source_uri, "Key ideas", _pack(ideas))

        theory = [
            _blocks_text(item) for item in (article.get("theory") or [])
            if _blocks_text(item)
        ]
        add_chunks(document_id, title, category, source_uri, "Theory", _pack(theory))

        pitfalls = [
            _blocks_text(item) for item in (article.get("pitfalls") or [])
            if _blocks_text(item)
        ]
        add_chunks(document_id, title, category, source_uri, "Pitfalls", _pack(pitfalls))

        example_texts: list[str] = []
        for example in article.get("examples") or []:
            if not isinstance(example, dict):
                continue
            parts = []
            problem = _blocks_text(example.get("problem"))
            if problem:
                parts.append(f"Problem: {problem}")
            answer = _blocks_text(example.get("answer"))
            if answer:
                parts.append(f"Answer: {answer}")
            answer_math = _short_math(example.get("answerMath"))
            if answer_math:
                parts.append(f"Answer formula: {answer_math}")
            try_expr = _clean(str(example.get("tryExpr", "")))
            if try_expr:
                parts.append(f"Try: {try_expr}")
            steps = []
            for step in example.get("steps") or []:
                if not isinstance(step, dict):
                    continue
                step_title = _blocks_text(step.get("title"))
                step_detail = _blocks_text(step.get("detail"))
                if step_title or step_detail:
                    steps.append(
                        f"{step_title}: {step_detail}" if step_title and step_detail
                        else (step_title or step_detail)
                    )
            if steps:
                parts.append("Steps: " + " ".join(steps))
            if parts:
                example_texts.append("\n".join(parts))
        add_chunks(document_id, title, category, source_uri, "Examples", _pack(example_texts))

    guide_title = "INFINIT user guide"
    guide_uri = "app://docs/INFINIT_USAGE"
    add_document("INFINIT_USAGE", guide_title, "Infinit usage", guide_uri, "usage", len(documents))
    for slug, heading, body in USAGE_GUIDE:
        add_chunks(
            "INFINIT_USAGE",
            guide_title,
            "Infinit usage",
            f"{guide_uri}#{slug}",
            heading,
            _pack([body]),
        )

    content_rows = [
        [d["document_id"], d["title"], d["section"], d["source_uri"], d["kind"],
         str(d["article_order"])]
        for d in documents
    ] + [
        [c["chunk_id"], c["document_id"], c["title"], c["section"],
         c["source_uri"], str(c["ordinal"]), c["text"]]
        for c in chunks
    ]
    content_digest = hashlib.sha256(
        json.dumps(content_rows, ensure_ascii=False, separators=(",", ":")).encode()
    ).hexdigest()
    return documents, chunks, content_digest


def write_database(path: pathlib.Path, documents: list[dict], chunks: list[dict],
                   study_hash: str, content_digest: str) -> None:
    if path.exists():
        path.unlink()
    conn = sqlite3.connect(path)
    try:
        conn.executescript(
            """
            PRAGMA journal_mode = DELETE;
            PRAGMA synchronous = OFF;
            CREATE TABLE metadata (
                key TEXT PRIMARY KEY,
                value TEXT NOT NULL
            );
            CREATE TABLE documents (
                document_id TEXT PRIMARY KEY,
                title TEXT NOT NULL,
                section TEXT NOT NULL,
                source_uri TEXT NOT NULL,
                kind TEXT NOT NULL,
                article_order INTEGER NOT NULL
            );
            CREATE TABLE chunks (
                id INTEGER PRIMARY KEY,
                chunk_id TEXT NOT NULL UNIQUE,
                document_id TEXT NOT NULL REFERENCES documents(document_id),
                title TEXT NOT NULL,
                section TEXT NOT NULL,
                source_uri TEXT NOT NULL,
                ordinal INTEGER NOT NULL,
                text TEXT NOT NULL
            );
            CREATE VIRTUAL TABLE chunks_fts USING fts5(
                title,
                section,
                text,
                content='chunks',
                content_rowid='id',
                tokenize='unicode61 remove_diacritics 2'
            );
            """
        )
        conn.executemany(
            "INSERT INTO documents VALUES (?, ?, ?, ?, ?, ?)",
            [
                (d["document_id"], d["title"], d["section"], d["source_uri"],
                 d["kind"], d["article_order"])
                for d in documents
            ],
        )
        conn.executemany(
            "INSERT INTO chunks (chunk_id, document_id, title, section, source_uri, ordinal, text) "
            "VALUES (?, ?, ?, ?, ?, ?, ?)",
            [
                (c["chunk_id"], c["document_id"], c["title"], c["section"],
                 c["source_uri"], c["ordinal"], c["text"])
                for c in chunks
            ],
        )
        conn.execute(
            "INSERT INTO chunks_fts(rowid, title, section, text) "
            "SELECT id, title, section, text FROM chunks ORDER BY id"
        )
        metadata = {
            "schema_version": str(SCHEMA_VERSION),
            "document_count": str(len(documents)),
            "chunk_count": str(len(chunks)),
            "study_article_count": str(STUDY_ARTICLE_COUNT),
            "study_source_sha256": study_hash,
            "guide_version": str(GUIDE_VERSION),
            "content_sha256": content_digest,
        }
        conn.executemany("INSERT INTO metadata VALUES (?, ?)", metadata.items())
        conn.commit()
    finally:
        conn.close()


def build(out_dir: pathlib.Path = OUT_DIR) -> dict:
    documents, chunks, content_digest = build_chunks()
    study_hash = sha256_file(STUDY_SITE)
    out_dir.mkdir(parents=True, exist_ok=True)
    db_path = out_dir / "assistant_docs.sqlite"
    manifest_path = out_dir / "knowledge_manifest.json"
    temp_db = db_path.with_name(db_path.name + ".tmp")
    try:
        write_database(temp_db, documents, chunks, study_hash, content_digest)
        temp_db.replace(db_path)
    finally:
        if temp_db.exists():
            temp_db.unlink()
    manifest = {
        "schema_version": SCHEMA_VERSION,
        "document_count": len(documents),
        "chunk_count": len(chunks),
        "sha256": sha256_file(db_path),
        "sqlite_bytes": db_path.stat().st_size,
        "asset": "assets/assistant/knowledge/assistant_docs.sqlite",
        "source_sha256": study_hash,
        "content_sha256": content_digest,
        "guide_version": GUIDE_VERSION,
    }
    manifest_path.write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    return manifest


def main() -> None:
    manifest = build()
    print(
        "knowledge index built: "
        f"{manifest['document_count']} documents, {manifest['chunk_count']} chunks, "
        f"sha256 {manifest['sha256']}"
    )


if __name__ == "__main__":
    main()

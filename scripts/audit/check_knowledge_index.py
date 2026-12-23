#!/usr/bin/env python3
"""Audit the bundled offline assistant knowledge index and its manifest."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import pathlib
import sqlite3
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
BUILDER_PATH = ROOT / "scripts" / "common" / "build_knowledge_index.py"
KNOWLEDGE_DIR = ROOT / "app" / "assets" / "assistant" / "knowledge"
DB_PATH = KNOWLEDGE_DIR / "assistant_docs.sqlite"
MANIFEST_PATH = KNOWLEDGE_DIR / "knowledge_manifest.json"

REQUIRED_MANIFEST = {
    "schema_version",
    "document_count",
    "chunk_count",
    "sha256",
    "asset",
    "source_sha256",
    "content_sha256",
    "guide_version",
}
REQUIRED_METADATA = {
    "schema_version",
    "document_count",
    "chunk_count",
    "study_article_count",
    "study_source_sha256",
    "guide_version",
    "content_sha256",
}


def fail(message: str) -> None:
    print(f"check_knowledge_index: {message}", file=sys.stderr)
    raise SystemExit(1)


def sha256_file(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def load_builder():
    spec = importlib.util.spec_from_file_location(
        "build_knowledge_index", BUILDER_PATH
    )
    if spec is None or spec.loader is None:
        fail("cannot load build_knowledge_index.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_manifest(manifest: dict) -> None:
    missing = REQUIRED_MANIFEST - manifest.keys()
    if missing:
        fail(f"manifest is missing keys: {sorted(missing)}")
    if manifest["schema_version"] != 1:
        fail(f"unsupported schema_version: {manifest['schema_version']!r}")
    if manifest["asset"] != "assets/assistant/knowledge/assistant_docs.sqlite":
        fail(f"unexpected asset path: {manifest['asset']!r}")
    if manifest["document_count"] != 66:
        fail(f"expected 66 documents, got {manifest['document_count']!r}")
    if not isinstance(manifest["chunk_count"], int) or manifest["chunk_count"] < 66:
        fail("manifest chunk_count is invalid")
    for key in ("sha256", "source_sha256", "content_sha256"):
        value = manifest[key]
        if not isinstance(value, str) or len(value) != 64:
            fail(f"manifest {key} is not a sha256 hex digest")


def check_database(manifest: dict, builder) -> None:
    if not DB_PATH.is_file():
        fail("assistant_docs.sqlite is missing")
    actual_hash = sha256_file(DB_PATH)
    if actual_hash != manifest["sha256"]:
        fail(
            "assistant_docs.sqlite sha256 does not match manifest: "
            f"{actual_hash} != {manifest['sha256']}"
        )
    if DB_PATH.stat().st_size != manifest.get("sqlite_bytes", DB_PATH.stat().st_size):
        fail("sqlite_bytes does not match assistant_docs.sqlite")

    uri = f"file:{DB_PATH}?mode=ro"
    conn = sqlite3.connect(uri, uri=True)
    try:
        integrity = conn.execute("PRAGMA integrity_check").fetchone()
        if integrity is None or integrity[0] != "ok":
            fail(f"SQLite integrity_check failed: {integrity!r}")
        tables = {
            row[0]
            for row in conn.execute(
                "SELECT name FROM sqlite_master WHERE type IN ('table', 'view')"
            )
        }
        for table in ("metadata", "documents", "chunks", "chunks_fts"):
            if table not in tables:
                fail(f"missing table: {table}")
        fts_sql = conn.execute(
            "SELECT sql FROM sqlite_master WHERE name='chunks_fts'"
        ).fetchone()
        if not fts_sql or "fts5" not in fts_sql[0].lower():
            fail("chunks_fts is not an FTS5 virtual table")
        if "content='chunks'" not in fts_sql[0].replace('"', "'"):
            fail("chunks_fts must use chunks as external content")

        metadata = dict(conn.execute("SELECT key, value FROM metadata"))
        if set(metadata) != REQUIRED_METADATA:
            fail(f"unexpected metadata keys: {sorted(metadata)}")
        for key in ("schema_version", "document_count", "chunk_count", "content_sha256"):
            if str(manifest[key]) != metadata.get(key):
                fail(f"metadata {key} disagrees with manifest")
        if metadata.get("study_source_sha256") != manifest["source_sha256"]:
            fail("metadata study_source_sha256 disagrees with manifest")
        if metadata.get("study_article_count") != str(builder.STUDY_ARTICLE_COUNT):
            fail("metadata study_article_count is not 65")
        if metadata.get("guide_version") != str(manifest["guide_version"]):
            fail("metadata guide_version disagrees with manifest")

        doc_count = conn.execute("SELECT count(*) FROM documents").fetchone()[0]
        chunk_count = conn.execute("SELECT count(*) FROM chunks").fetchone()[0]
        fts_count = conn.execute("SELECT count(*) FROM chunks_fts").fetchone()[0]
        if doc_count != manifest["document_count"]:
            fail(f"document count mismatch: {doc_count}")
        if chunk_count != manifest["chunk_count"]:
            fail(f"chunk count mismatch: {chunk_count}")
        if fts_count != chunk_count:
            fail(f"FTS row count mismatch: {fts_count} != {chunk_count}")
        try:
            conn.execute(
                "SELECT chunk_id FROM chunks_fts JOIN chunks "
                "ON chunks.id = chunks_fts.rowid "
                "WHERE chunks_fts MATCH '\"title\"' LIMIT 1"
            ).fetchall()
        except sqlite3.DatabaseError as error:
            fail(f"FTS5 MATCH smoke check failed: {error}")

        study_docs = conn.execute(
            "SELECT document_id, source_uri FROM documents "
            "WHERE document_id LIKE 'study:%'"
        ).fetchall()
        if len(study_docs) != 65:
            fail(f"expected 65 study articles, got {len(study_docs)}")
        guide = conn.execute(
            "SELECT document_id, source_uri FROM documents "
            "WHERE document_id = 'INFINIT_USAGE'"
        ).fetchall()
        if len(guide) != 1:
            fail("INFINIT_USAGE document is missing")
        for document_id, source_uri in study_docs:
            if not source_uri.startswith("assets/study/study_site.html#"):
                fail(f"unexpected study source_uri: {source_uri!r}")
            if not document_id.startswith("study:"):
                fail(f"unexpected study document_id: {document_id!r}")
        if not guide[0][1].startswith("app://docs/INFINIT_USAGE"):
            fail(f"unexpected usage source_uri: {guide[0][1]!r}")

        bad = conn.execute(
            "SELECT chunk_id FROM chunks WHERE "
            "trim(chunk_id) = '' OR trim(document_id) = '' OR trim(title) = '' "
            "OR trim(section) = '' OR trim(source_uri) = '' OR trim(text) = ''"
        ).fetchall()
        if bad:
            fail(f"chunks with empty required fields: {bad[:3]}")
        duplicate_ids = conn.execute(
            "SELECT chunk_id, count(*) FROM chunks GROUP BY chunk_id HAVING count(*) > 1"
        ).fetchall()
        if duplicate_ids:
            fail(f"duplicate chunk_id values: {duplicate_ids[:3]}")
        orphans = conn.execute(
            "SELECT count(*) FROM chunks c LEFT JOIN documents d "
            "ON c.document_id = d.document_id WHERE d.document_id IS NULL"
        ).fetchone()[0]
        if orphans:
            fail(f"{orphans} chunks reference a missing document")
        empty_docs = conn.execute(
            "SELECT d.document_id FROM documents d LEFT JOIN chunks c "
            "ON c.document_id = d.document_id WHERE c.chunk_id IS NULL"
        ).fetchall()
        if empty_docs:
            fail(f"documents without chunks: {empty_docs[:3]}")
        mismatched = conn.execute(
            "SELECT count(*) FROM chunks c JOIN documents d "
            "ON c.document_id = d.document_id "
            "WHERE c.title != d.title"
        ).fetchone()[0]
        if mismatched:
            fail(f"{mismatched} chunks disagree with their document title")
        for document_id, title, section, source_uri in conn.execute(
            "SELECT document_id, title, section, source_uri FROM chunks"
        ):
            if document_id == "INFINIT_USAGE":
                if not source_uri.startswith("app://docs/INFINIT_USAGE#"):
                    fail(f"usage chunk has bad source_uri: {source_uri!r}")
            elif not source_uri.startswith("assets/study/study_site.html#"):
                fail(f"study chunk has bad source_uri: {source_uri!r}")

        rows = [
            [
                row[0], row[1], row[2], row[3], row[4], str(row[5])
            ]
            for row in conn.execute(
                "SELECT document_id, title, section, source_uri, kind, article_order "
                "FROM documents ORDER BY rowid"
            )
        ] + [
            [
                row[0], row[1], row[2], row[3], row[4], str(row[5]), row[6]
            ]
            for row in conn.execute(
                "SELECT chunk_id, document_id, title, section, source_uri, ordinal, text "
                "FROM chunks ORDER BY id"
            )
        ]
    finally:
        conn.close()

    digest = hashlib.sha256(
        json.dumps(rows, ensure_ascii=False, separators=(",", ":")).encode()
    ).hexdigest()
    if digest != manifest["content_sha256"]:
        fail(f"content digest mismatch: {digest} != {manifest['content_sha256']}")

    study_site = ROOT / "app" / "assets" / "study" / "study_site.html"
    if study_site.is_file():
        source_hash = sha256_file(study_site)
        if source_hash != manifest["source_sha256"]:
            fail("study_site.html changed; rebuild the knowledge index")
        if source_hash != metadata["study_source_sha256"]:
            fail("study source hash disagrees with metadata")
        rebuilt_docs, rebuilt_chunks, rebuilt_digest = builder.build_chunks()
        if rebuilt_digest != manifest["content_sha256"]:
            fail("knowledge extraction is not deterministic with the current source")
        if (len(rebuilt_docs), len(rebuilt_chunks)) != (
            manifest["document_count"], manifest["chunk_count"]
        ):
            fail("rebuilt document/chunk counts disagree with manifest")
        with tempfile.TemporaryDirectory() as tmp:
            temp_db = pathlib.Path(tmp) / "assistant_docs.sqlite"
            builder.write_database(temp_db, rebuilt_docs, rebuilt_chunks,
                                   source_hash, rebuilt_digest)
            if sha256_file(temp_db) != manifest["sha256"]:
                print(
                    "check_knowledge_index: note: rebuilt SQLite bytes differ "
                    "(SQLite version); logical content digest matches"
                )


def main() -> None:
    if not MANIFEST_PATH.is_file():
        fail("knowledge_manifest.json is missing")
    try:
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        fail(f"invalid knowledge_manifest.json: {error}")
    if not isinstance(manifest, dict):
        fail("knowledge_manifest.json must be an object")
    builder = load_builder()
    if manifest.get("schema_version") != builder.SCHEMA_VERSION:
        fail(
            f"manifest schema_version {manifest.get('schema_version')!r} "
            f"!= builder {builder.SCHEMA_VERSION}"
        )
    check_manifest(manifest)
    check_database(manifest, builder)
    print(
        "knowledge index ok: "
        f"{manifest['document_count']} documents, "
        f"{manifest['chunk_count']} chunks, sha256 {manifest['sha256']}"
    )


if __name__ == "__main__":
    main()

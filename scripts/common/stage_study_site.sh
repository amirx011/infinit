#!/usr/bin/env bash
# Stages the generated study library into the app assets.
#
# The source lives in the private infinit-study repository; the public app repo
# only keeps this script, the placeholder and the build contract. Three ways to
# provide the file, in order of precedence:
#
#   1. INFINIT_STUDY_SITE=/path/to/study_site.html   (already built)
#   2. INFINIT_STUDY_REPO=/path/to/infinit-study     (local clone, built here)
#   3. STUDY_REPO_TOKEN + STUDY_SITE_REF             (release asset, verified)
#
# With none of them the script fails: a release must never ship the placeholder
# by accident.
set -euo pipefail

REPO_SLUG="${STUDY_REPO_SLUG:-amirx011/infinit-study}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET_DIR="$ROOT/app/assets/study"
TARGET="$TARGET_DIR/study_site.html"
MIN_BYTES=$((900 * 1024))

sha256() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print $1}'
  else
    shasum -a 256 "$1" | awk '{print $1}'
  fi
}

# Everything is staged through a temporary file so an interrupted run never
# leaves a half-written library behind.
stage() {
  local source="$1"
  local origin="$2"

  if [ ! -f "$source" ]; then
    echo "stage_study_site: no file at $source" >&2
    exit 1
  fi
  local bytes
  bytes="$(wc -c <"$source" | tr -d ' ')"
  if [ "$bytes" -lt "$MIN_BYTES" ]; then
    echo "stage_study_site: $source is only $bytes bytes (< $MIN_BYTES)" >&2
    exit 1
  fi
  if ! grep -q 'id="root"' "$source"; then
    echo "stage_study_site: $source does not look like the study library" >&2
    exit 1
  fi

  mkdir -p "$TARGET_DIR"
  local tmp="$TARGET.tmp"
  cp "$source" "$tmp"
  mv "$tmp" "$TARGET"

  printf 'stage_study_site: %s\n' "$origin"
  printf '  file:   app/assets/study/study_site.html\n'
  printf '  bytes:  %s\n' "$(wc -c <"$TARGET" | tr -d ' ')"
  printf '  sha256: %s\n' "$(sha256 "$TARGET")"
}

if [ -n "${INFINIT_STUDY_SITE:-}" ]; then
  stage "$INFINIT_STUDY_SITE" "local file ($INFINIT_STUDY_SITE)"
  exit 0
fi

if [ -n "${INFINIT_STUDY_REPO:-}" ]; then
  if [ ! -f "$INFINIT_STUDY_REPO/build.mjs" ]; then
    echo "stage_study_site: $INFINIT_STUDY_REPO is not an infinit-study clone" >&2
    exit 1
  fi
  echo "stage_study_site: building $INFINIT_STUDY_REPO"
  (cd "$INFINIT_STUDY_REPO" && npm ci --silent && node build.mjs)
  stage "$INFINIT_STUDY_REPO/index.html" "local build ($INFINIT_STUDY_REPO)"
  exit 0
fi

if [ -n "${STUDY_REPO_TOKEN:-}" ] && [ -n "${STUDY_SITE_REF:-}" ]; then
  tmp="$(mktemp -d)"
  trap 'rm -rf "$tmp"' EXIT
  echo "stage_study_site: downloading $STUDY_SITE_REF from $REPO_SLUG"
  if ! GH_TOKEN="$STUDY_REPO_TOKEN" gh release download "$STUDY_SITE_REF" \
    -R "$REPO_SLUG" \
    -p study_site.html -p study_site.html.sha256 \
    --clobber -D "$tmp"; then
    echo "stage_study_site: cannot read $STUDY_SITE_REF from $REPO_SLUG." >&2
    echo "  The token needs this repository selected and Contents: Read." >&2
    if account="$(GH_TOKEN="$STUDY_REPO_TOKEN" gh api user --jq .login 2>/dev/null)"; then
      echo "  token account: $account" >&2
    else
      echo "  token account: unavailable" >&2
    fi
    if repo="$(GH_TOKEN="$STUDY_REPO_TOKEN" gh api "repos/$REPO_SLUG" \
      --jq '.full_name + " (" + .visibility + ")"' 2>/dev/null)"; then
      echo "  repository: $repo" >&2
    else
      echo "  repository: not readable by this token" >&2
    fi
    exit 1
  fi
  (cd "$tmp" && sha256sum -c study_site.html.sha256)
  stage "$tmp/study_site.html" "release $STUDY_SITE_REF ($REPO_SLUG)"
  exit 0
fi

cat >&2 <<'EOF'
stage_study_site: no study library source.

Set one of:
  INFINIT_STUDY_SITE=/path/to/study_site.html   (prebuilt file)
  INFINIT_STUDY_REPO=/path/to/infinit-study     (local clone)
  STUDY_REPO_TOKEN + STUDY_SITE_REF             (private release asset)

A release build must not continue without the real library.
EOF
exit 1

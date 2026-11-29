#!/usr/bin/env bash
# Build the expLRB report to PDF.
#
# Engine selection (automatic):
#   * pdflatex  — if babel-russian (russianb.ldf) and T2A (t2aenc.def) are installed;
#   * lualatex  — otherwise (fontspec + polyglossia + DejaVu), using a local
#                 user texmf cache that provides luaotfload.
#
# The local cache lives outside the repository (default ~/.cache/expLRB/texmf),
# so nothing heavy is committed. Override with EXP_LRB_TEXMF=<dir>.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$HERE"

CACHE="${EXP_LRB_TEXMF:-$HOME/.cache/expLRB/texmf}"
VAR="${EXP_LRB_TEXMVAR:-$HOME/.cache/expLRB/texvar}"

if kpsewhich russianb.ldf >/dev/null 2>&1 && kpsewhich t2aenc.def >/dev/null 2>&1; then
  ENGINE=pdflatex
else
  ENGINE=lualatex
  if [[ ! -e "$CACHE/tex/luatex/luaotfload/luaotfload-main.lua" ]]; then
    echo "[report] bootstrapping local texmf cache (luaotfload) in $CACHE" >&2
    "$HERE/bootstrap_texmf.sh"
  fi
  mkdir -p "$VAR"
  export TEXMFHOME="$CACHE"
  export TEXMFVAR="$VAR"
fi

echo "[report] engine=$ENGINE  TEXMFHOME=${TEXMFHOME:-<default>}"

run() { "$ENGINE" -interaction=nonstopmode -halt-on-error report.tex; }

run >/dev/null
if [[ -f report.aux ]] && grep -q '\\citation' report.aux; then
  bibtex report >/dev/null || true
fi
run >/dev/null
run >/dev/null

if [[ -f report.pdf ]]; then
  echo "[report] OK -> $HERE/report.pdf ($(stat -c%s report.pdf) bytes)"
else
  echo "[report] FAILED to produce report.pdf" >&2
  exit 1
fi

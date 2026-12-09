#!/usr/bin/env bash
# Build the INTEREST Wave 15 report (English, pdfLaTeX).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$HERE"
pdflatex -interaction=nonstopmode -halt-on-error main.tex >/dev/null
pdflatex -interaction=nonstopmode -halt-on-error main.tex >/dev/null
echo "[interpret] -> $HERE/main.pdf"

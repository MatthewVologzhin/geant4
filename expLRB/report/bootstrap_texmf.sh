#!/usr/bin/env bash
# One-time bootstrap of a local user texmf tree that provides luaotfload.
#
# The system LuaLaTeX lacks luaotfload (part of Debian/Ubuntu package
# texlive-luatex), which is needed by fontspec/polyglossia. Without root we
# fetch the matching .deb and unpack only the TeX input files into a user tree
# outside the repository; TEXMFHOME is then pointed at it by build.sh.
set -euo pipefail

CACHE="${EXP_LRB_TEXMF:-$HOME/.cache/expLRB/texmf}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

echo "[bootstrap_texmf] fetching texlive-luatex into $CACHE"
cd "$WORK"
if ! command -v apt-get >/dev/null 2>&1; then
  echo "[bootstrap_texmf] apt-get not available; cannot bootstrap automatically." >&2
  echo "[bootstrap_texmf] install texlive-luatex (and texlive-lang-cyrillic) manually," >&2
  echo "[bootstrap_texmf] or set EXP_LRB_TEXMF to an existing tree." >&2
  exit 1
fi

apt-get download texlive-luatex >/dev/null 2>&1
deb="$(ls texlive-luatex_*.deb | head -n1)"
mkdir -p extract
dpkg-deb -x "$deb" extract
src="extract/usr/share/texlive/texmf-dist"

mkdir -p "$CACHE"
for d in tex scripts; do
  if [[ -d "$src/$d" ]]; then
    rm -rf "$CACHE/$d"
    cp -a "$src/$d" "$CACHE/$d"
  fi
done
echo "[bootstrap_texmf] done: $(du -sh "$CACHE" | cut -f1) in $CACHE"

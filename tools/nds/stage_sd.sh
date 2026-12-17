#!/bin/bash
# Lay out an SD-card folder for the DS port: the user's Sonic R data plus the converter's packs, where the game opens them.
#
#   tools/nds/stage_sd.sh PACKDIR GAMEDATA DEST [--no-data]
#
#   PACKDIR   the srconv output (CRS1.PAK, TEX1N.PAK, SKY1*.PAK, SHR.PAK, ...)
#   GAMEDATA  your Sonic R folder (read only; copied into DEST/sonicr/)
#   DEST      the card's root (a folder melonDS uses as its SD card, or a mounted card)
#
# Layout (what source/ps1/game/sr_course.c and the other loaders open, relative to fat:/sonicr):
#   CRSn.PAK TEXnX.PAK            at the root
#   SKY/SKYnTW.PAK                the skies
#   UI/  UI.PAK UI_<LANG>.PAK FRONT.PAK FRTEX.PAK TITLE.PAK RES?.PAK RTX??.PAK   the menus (srconv.py ui)
#   CHR/ CHM?.PAK CHR?.PAK SHR.PAK ICN?.PAK   the racers and the shared pages
# Nothing here is committed to the repository: game data and converted packs stay on your machine.
set -e
[ $# -ge 3 ] || { sed -n '2,15p' "$0"; exit 64; }
PACKS=$1; DATA=$2; DEST=$3/sonicr; NODATA=$4
[ -d "$PACKS" ] || { echo "no pack folder: $PACKS" >&2; exit 1; }
mkdir -p "$DEST/SKY" "$DEST/CHR" "$DEST/UI" "$DEST/MUSIC" "$DEST/SFX"
n=0
cp_all() { # dir pattern...
    local dir=$1; shift
    for pat in "$@"; do
        for f in "$PACKS"/$pat; do
            [ -f "$f" ] || continue
            cp "$f" "$DEST/$dir${dir:+/}$(basename "$f")"; n=$((n+1))
        done
    done
}
# the packs first: they are what the game needs even if the copy of the original data below stops
cp_all "" 'CRS?.PAK' 'TEX??.PAK'
cp_all SKY 'SKY???.PAK'
cp_all MUSIC 'MUSIC/TRK??.PCM'
cp_all SFX 'SFX/SFX.BNK'
cp_all UI 'UI.PAK' 'UI_???.PAK' FRONT.PAK FRTEX.PAK TITLE.PAK 'RES?.PAK' 'RTX??.PAK'
cp_all CHR 'CHM?.PAK' 'CHR?.PAK' 'SHR.PAK' 'ICN?.PAK'
echo "staged $n packs into $DEST"
[ -f "$DEST/CRS1.PAK" ] || echo "warning: no CRS1.PAK staged" >&2
[ -f "$DEST/UI/UI.PAK" ] || echo "warning: no UI/UI.PAK (run: srconv.py ui)" >&2
[ -f "$DEST/CHR/SHR.PAK" ] || echo "warning: no CHR/SHR.PAK (run: srconv.py chars)" >&2

if [ "$NODATA" != "--no-data" ]; then
    [ -d "$DATA" ] || { echo "no game data folder: $DATA" >&2; exit 1; }
    echo "copying the game data (read only on the source; the installer, DirectX, docs and music are left out) ..."
    # same exclusions as tools/ps1/manifest.py (top level, any case); the music (MUSIC/, SOUND/MUSIC) is not used here
    for e in "$DATA"/* "$DATA"/.[!.]*; do
        [ -e "$e" ] || continue
        name=$(basename "$e"); up=${name^^}
        case "$up" in
            SETUP|DIRECTX|DOCS|INSTALL.EXE|SETUP.EXE|VBRUN300.DLL|MUSIC|THUMBS.DB|.DS_STORE) continue ;;
        esac
        if [ -d "$e" ]; then
            mkdir -p "$DEST/$name"
            cp -r "$e"/. "$DEST/$name"/ || echo "warning: copy of $name stopped" >&2
        else
            cp "$e" "$DEST/$name" || echo "warning: copy of $name failed" >&2
        fi
    done
    rm -rf "$DEST/SOUND/MUSIC" 2>/dev/null || true
fi
echo "done: $DEST"

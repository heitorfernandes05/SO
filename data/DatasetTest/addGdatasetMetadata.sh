#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "Usage: $0 <Gcatalog.tsv> <document_folder>"
    exit 1
fi

# Resolve the directory containing *this* script:
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# Project root is two levels up (adjust if your tree differs):
PROJECT_ROOT="$SCRIPT_DIR/../.."
CLIENT_BIN="$PROJECT_ROOT/dclient"   

GCTL="$1"
DOCF="$2"

if [ ! -f "$GCTL" ]; then
    echo "Error: catalog '$GCTL' not found."
    exit 1
fi
if [ ! -d "$DOCF" ]; then
    echo "Error: document_folder '$DOCF' not found."
    exit 1
fi
if [ ! -x "$CLIENT_BIN" ]; then
    echo "Error: client binary '$CLIENT_BIN' not found or not executable."
    exit 1
fi

COUNT=0
while IFS=$'\t' read -r filename title year authors; do
    COUNT=$((COUNT+1))
    echo "------------------------"
    echo "Filename: $filename"
    echo "Title:    $title"
    echo "Year:     $year"
    echo "Authors:  $authors"

    fullpath="$DOCF/$filename"
    if [ ! -f "$fullpath" ]; then
        echo "  → Skipping: '$fullpath' not found."
        continue
    fi

    "$CLIENT_BIN" -a "$title" "$authors" "$year" "$fullpath"
done < <(tail -n +2 "$GCTL")

echo
echo "Processed $COUNT entries."

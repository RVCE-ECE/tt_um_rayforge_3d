#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
capture=${RAYFORGE_CAPTURE_DIR:-}
if [[ $# -eq 0 ]]; then
    sources=("$root"/src/*.v)
else
    # A functional routed netlist followed by the Verilog cell models.
    sources=("$@")
fi

# Keep compiler input and generated make paths free of checkout spaces.
cp -- "$root/test/vga_matrix.cpp" "$root/test/vga_reference.h" "$work/"
if ! verilator --cc --exe --build -j 4 --top-module tt_um_rayforge_3d \
        -Wno-fatal --Mdir "$work/build" "${sources[@]}" "$work/vga_matrix.cpp" \
        > "$work/build.log" 2>&1; then
    cat "$work/build.log" >&2
    exit 1
fi

if [[ -n $capture ]]; then
    "$work/build/Vtt_um_rayforge_3d" "$capture"
else
    "$work/build/Vtt_um_rayforge_3d"
fi

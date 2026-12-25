#!/bin/sh
# Host tests for the K10 code that has no hardware dependency
set -eu
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
cc -std=c2x -Wall -Wextra -Werror -IApp tools/k10tests/test_k10_bw.c App/app/k10_bw.c -o "$out/k10_bw"
"$out/k10_bw"
cc -std=c2x -Wall -Wextra -Werror -IApp tools/k10tests/test_k10_txpower.c App/app/k10_txpower.c -o "$out/k10_txpower"
"$out/k10_txpower"
cc -std=c2x -Wall -Wextra -Werror -IApp tools/k10tests/test_k10_sw_rx.c App/app/k10_sw_rx.c -o "$out/k10_sw_rx"
"$out/k10_sw_rx"

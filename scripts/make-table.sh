#!/bin/bash
# Turn the raw CSV files of one day into a table of medians.
# Usage: scripts/make-table.sh results 2026-12-25
set -euo pipefail
OUT=$1 DAY=$2

# Median of one CSV column, ignoring empty values.
median() {
	tail -n +2 "$1" | cut -d, -f"$2" | grep . | sort -n |
		awk '{v[NR]=$1} END {if (NR) print (NR % 2 ? v[(NR+1)/2] : (v[NR/2]+v[NR/2+1])/2); else print "n/a"}' || true
}

# Each different value with how often it occurred, e.g. "CPU LIMIT (5/5)".
counts() {
	tail -n +2 "$1" | cut -d, -f"$2" | sort | uniq -c | sort -rn |
		awk -v n="$(($(wc -l < "$1") - 1))" '{c=$1; $1=""; printf "%s%s (%d/%d)", s, substr($0,2), c, n; s="; "}'
}

{
	echo "# Comparison with and without protection, $DAY"
	echo
	echo "Medians measured in a VM. Setup: [$DAY-setup.txt]($DAY-setup.txt). Raw runs: the CSV files."
	echo "For runs that did not stop by themselves, the numbers show usage when we ended them."
	echo
	echo "| Test | Mode | Outcome | Wall time (s) | CPU time (s) | Peak memory (KB) | Context switches (vol/invol) | Output (bytes) | Processes in VM | VM can still start programs |"
	echo "|---|---|---|---|---|---|---|---|---|---|"
	for csv in "$OUT/$DAY"-*-{limited,unlimited}.csv; do
		name=$(basename "$csv" .csv); name=${name#"$DAY-"}
		echo "| ${name%-*} | ${name##*-} | $(counts "$csv" 2) | $(median "$csv" 3) | $(median "$csv" 4) | $(median "$csv" 5) | $(median "$csv" 6) / $(median "$csv" 7) | $(median "$csv" 8) | $(median "$csv" 9) | $(counts "$csv" 10) |"
	done | sort -t'|' -k2,2 -k3,3
} > "$OUT/$DAY-comparison.md"
echo "Table: $OUT/$DAY-comparison.md"

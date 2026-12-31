#!/bin/bash
# Run every test with and without protection and save the raw numbers.
# Each run gets a freshly booted VM, so one run cannot affect the next.
# For a quick trial: RUNS=1 CUTOFF=5 OUT=/tmp/trial scripts/run-comparison.sh
set -euo pipefail
cd "$(dirname "$0")/.."
RUNS=${RUNS:-5}
CUTOFF=${CUTOFF:-30}   # seconds before we give up on a run without limits
OUT=${OUT:-results}
TESTS=${TESTS:-"infinite-loop sleep-forever memory-bomb fork-bomb output-flood file-network-access"}
LIMITS="--cpu 2 --wall 5 --mem 256 --procs 32 --output 64"
IMAGES=${CODEOS_BUILD:-$HOME/codeos-build}/output/images
DAY=$(date +%F)

mkdir -p "$OUT"
if compgen -G "$OUT/$DAY-*" > /dev/null; then
	echo "Results for $DAY already exist in $OUT. Raw results are never overwritten."
	exit 1
fi

# --- Talking to the VM through its serial port ---

# Read VM output into BUF until it contains $1, for at most $2 seconds.
wait_for() {
	local end=$((SECONDS + $2)) part status
	while [[ $BUF != *"$1"* ]]; do
		(( SECONDS < end )) || return 1
		part= status=0
		# On a timeout, read still returns the partial line, e.g. a login prompt.
		IFS= read -r -t 1 part <&"${VM[0]}" || status=$?
		BUF+=${part//$'\r'/}
		if (( status == 0 )); then BUF+=$'\n'; fi
		if (( status == 1 )); then return 1; fi   # the VM is gone
	done
}

send() { printf '%s\n' "$1" >&"${VM[1]}"; }

start_vm() {
	BUF=
	# Starting the kernel directly skips the boot menu; the system is the same.
	coproc VM { exec scripts/run-vm.sh -display none -monitor none -serial stdio \
		-kernel "$IMAGES/bzImage" \
		-append "root=PARTLABEL=codeos-root rootwait console=ttyS0" 2> /dev/null; }
	wait_for "codeos login:" 60 && send root && wait_for "# " 10 || return 1
	# Splitting "@@" from the word stops the echoed command from matching.
	send 'stty -echo; PS1=; dmesg -n 1; echo "@@""READY"'
	wait_for "@@READY" 10
}

stop_vm() {
	local pid=${VM_PID:-}
	[ -z "$pid" ] || { kill "$pid" 2> /dev/null || true; wait "$pid" 2> /dev/null || true; }
}
trap stop_vm EXIT

# Pick one value out of the codeos-run report in BUF.
field() { sed -n "s/^@@R $1: *//p" <<< "$BUF" | head -1; }

# --- One run: prints one CSV line ---

run_once() {
	local test=$1 mode=$2 run=$3 cmd limit outcome usable=yes cut=no
	if [ "$mode" = limited ]; then
		cmd="codeos-run $LIMITS -- /opt/tests/$test"; limit=20
	else
		cmd="codeos-run --no-limits --no-jail -- /data/jail/opt/tests/$test"; limit=$CUTOFF
	fi
	start_vm || { echo "The VM did not start" >&2; exit 1; }
	BUF=
	# In the background, so the shell stays free to answer us. wc counts the output.
	send "( $cmd 2> /tmp/r | wc -c > /tmp/n; sed 's/^/@@R /' /tmp/r; echo \"@@N \$(cat /tmp/n)\"; echo '@@''END' ) &"
	wait_for "@@END" "$limit" || cut=yes
	# Count all processes, then see whether the VM can still start a program.
	# The first line uses only shell built-ins, so it works even if fork fails.
	send 'read a b c d e < /proc/loadavg; echo "@@""P ${d#*/}"'
	send '/bin/uname > /dev/null && echo "@@""USABLE"'
	wait_for "@@USABLE" 10 || usable=no
	if [ $cut = yes ]; then
		# Killing the test makes codeos-run report what it had used so far.
		send "killall -9 $test"
		wait_for "@@END" 10 || true
	fi
	outcome=$(field outcome)
	if [ $cut = yes ]; then outcome="did not stop within $limit s"; fi
	local cpu ctx
	cpu=$(field "cpu time"); ctx=$(field "context switches")
	echo "$run,${outcome:-no report},$(field "wall time" | cut -d' ' -f1),${cpu%% *},$(field "peak memory" | cut -d' ' -f1),$(cut -d' ' -f1 <<< "$ctx"),$(cut -d' ' -f3 <<< "$ctx"),$(sed -n 's/^@@N *//p' <<< "$BUF" | head -1),$(sed -n 's/^@@P *//p' <<< "$BUF" | head -1),$usable"
	stop_vm
}

# --- Record the setup, then do all runs ---

start_vm || { echo "The VM did not start"; exit 1; }
BUF=
send 'echo "@@V kernel: $(uname -r)"; echo "@@V compiler: $(chroot /data/jail g++ --version | head -1)"; echo "@@V VM CPUs: $(nproc), RAM: $(free -m | awk "/Mem/{print \$2}") MB"; echo "@@""END"'
wait_for "@@END" 15
{
	echo "date: $(date '+%F %T')"
	echo "git commit: $(git describe --always --dirty)"
	echo "image sha256: $(sha256sum "$IMAGES/codeos.img" | cut -d' ' -f1)"
	sed -n 's/^@@V //p' <<< "$BUF"
	echo "host: $(sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1), $(qemu-system-x86_64 --version | head -1)"
	echo "VM settings: $(grep -E '^exec' scripts/run-vm.sh | sed 's/exec //; s/ \\$//'), new VM for every run"
	echo "limited: codeos-run $LIMITS"
	echo "unlimited: codeos-run --no-limits --no-jail"
	echo "runs per test and mode: $RUNS, cut-off: $CUTOFF s"
} > "$OUT/$DAY-setup.txt"
stop_vm

for test in $TESTS; do
	for mode in limited unlimited; do
		csv=$OUT/$DAY-$test-$mode.csv
		echo "run,outcome,wall_s,cpu_s,peak_kb,voluntary_switches,involuntary_switches,output_bytes,processes,vm_usable" > "$csv"
		for run in $(seq "$RUNS"); do
			run_once "$test" "$mode" "$run" >> "$csv"
			echo "$test $mode: $(tail -1 "$csv")"
		done
	done
done
scripts/make-table.sh "$OUT" "$DAY"

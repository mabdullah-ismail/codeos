# Comparison with and without protection, 2026-12-25

Medians measured in a VM. Setup: [2026-12-25-setup.txt](2026-12-25-setup.txt). Raw runs: the CSV files.
For runs that did not stop by themselves, the numbers show usage when we ended them.

| Test | Mode | Outcome | Wall time (s) | CPU time (s) | Peak memory (KB) | Context switches (vol/invol) | Output (bytes) | Processes in VM | VM can still start programs |
|---|---|---|---|---|---|---|---|---|---|
| file-network-access | limited | EXITED with code 0 (5/5) | 0.053 | 0.008 | 1696 | 22 / 1 | 76 | 67 | yes (5/5) |
| file-network-access | unlimited | EXITED with code 1 (5/5) | 0.032 | 0.006 | 592 | 14 / 0 | 43 | 67 | yes (5/5) |
| fork-bomb | limited | TIME LIMIT (wall clock) (5/5) | 5.002 | 0.011 | 1728 | 58 / 2 | 47 | 63 | yes (5/5) |
| fork-bomb | unlimited | did not stop within 30 s (5/5) | n/a | n/a | n/a | n/a / n/a | n/a | 15564 | no (5/5) |
| infinite-loop | limited | CPU LIMIT (5/5) | 2.042 | 2.009 | 1604 | 20 / 5 | 0 | 64 | yes (5/5) |
| infinite-loop | unlimited | did not stop within 30 s (5/5) | 29.945 | 29.916 | 592 | 13 / 24 | 0 | 67 | yes (5/5) |
| memory-bomb | limited | EXITED with code 1 (5/5) | 0.294 | 0.255 | 260680 | 21 / 1 | 28 | 67 | yes (5/5) |
| memory-bomb | unlimited | KILLED by signal 9 (Killed) (5/5) | 2.693 | 2.606 | 1995776 | 29 / 10 | 0 | 64 | yes (5/5) |
| output-flood | limited | OUTPUT LIMIT (5/5) | 0.044 | 0.007 | 1732 | 22 / 0 | 65536 | 68 | yes (5/5) |
| output-flood | unlimited | did not stop within 30 s (5/5) | 29.946 | 4.804 | 592 | 819591 / 108 | 3420770304 | 67 | yes (5/5) |
| sleep-forever | limited | TIME LIMIT (wall clock) (5/5) | 5.004 | 0.007 | 1672 | 21 / 0 | 0 | 64 | yes (5/5) |
| sleep-forever | unlimited | did not stop within 30 s (5/5) | 29.965 | 0.003 | 588 | 14 / 0 | 0 | 67 | yes (5/5) |

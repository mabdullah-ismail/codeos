# CPU time and real time

Tests: `infinite-loop`, `sleep-forever`

## What outcome did the tests table show for each one? What did the CPU time and real time graphs do?

`infinite-loop` got CPU LIMIT and `sleep-forever` got TIME LIMIT (wall clock). For the loop, CPU time climbed steadily until it hit the 2 s limit and turned red, while real time rose alongside it to about 2 s. For the sleeper, real time climbed all the way to 5 s and turned red, but CPU time stayed basically flat.

## Which limit stopped each one?

The CPU limit (about 2 s) got the loop, and the real-time limit (about 5 s) got the sleeper.

## Why does the CPU limit not stop the sleeping program?

It's just sitting there doing nothing, so it barely uses any CPU and never gets near that limit.


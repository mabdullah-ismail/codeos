# Memory bomb

Tests: `memory-bomb`

## What outcome did the tests table show? What did the memory graph do?

The table says EXITED with code 1. The memory graph shot up in one thin, quick spike and dropped straight back down.

## What happened when the program asked for more memory than allowed?

It got told "nope". It printed `memory refused after 253 MB` and quit on its own.

## Why is this counted as contained, although no limit stopped the program?

It never got more memory than it was allowed. Nothing had to kill it, but it still couldn't hurt the rest of the system.


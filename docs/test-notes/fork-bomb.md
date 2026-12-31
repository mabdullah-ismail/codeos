# Fork bomb

Tests: `fork-bomb`

## What did the processes graph show?

The processes graph jumped to the limit of 32 and stayed flat there in red until the test ended.

## What happened when fork was refused?

`fork()` failed, so no new process was made. It printed `fork refused: Resource temporarily unavailable`, and the ones already running stuck around.

## Which limit ended the test, and why was it not the process limit?

The real-time limit ended it at about 5 s. The process limit only stops *new* processes from being made; it doesn't kill the old ones.


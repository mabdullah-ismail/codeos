# Output flood, and file and network access

Tests: `output-flood`, `file-network-access`

## What stopped the output flood?

The output limit cut it off, which is why the last line stops at `floo`.

## What messages did the file and network test print?

`file outside jail: No such file or directory` and `network: blocked (unreachable)`.

## Which parts of the sandbox blocked the file and the network?

The file jail hid the file, and the network isolation (probably a separate network namespace) left it with no way to get online.


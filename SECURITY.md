# Security policy

Please report security problems privately through GitHub's
"Report a vulnerability" button on this repository rather than in a public issue.

## Threat model in short

- The GUI runs unprivileged and refuses to run as root.
- The only privileged code is `helper/memory-control-helper.c`, reachable only through
  `pkexec` and the polkit action `io.github.realact.memorycontrol.free-memory`.
  Changes to the helper or the policy need extra review: keep its input vocabulary fixed,
  never pass paths, environment or free-form text to it, and never make it setuid.
- Signals are only sent to the user's own processes, after pinning them with a pidfd
  and re-checking owner and start time.
- External programs (the disk cleanup app) are started without a shell.

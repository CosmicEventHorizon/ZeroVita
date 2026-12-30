Run `sh tests/relay/run.sh` from the repository with a host C++11 compiler.

The test compiles the actual `src/relay.cpp` against socket adapters for the host. It checks four concurrent 128 KiB streams, confirms that three finish while the fourth backend is stalled, and checks that an idle relay stops promptly. The previous shared-buffer implementation fails the byte comparison.

This checks forwarding and buffer isolation. It does not simulate the Vita kernel, application lifecycle or memory budgets; those require device testing.

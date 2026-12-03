# Tests

## Isolation tests

Each test checks one memory-protection case. They run the simulator headless
and check the console output.

    tests/run_tests.sh              # every test
    tests/run_tests.sh shm_share    # one test

Each test has three parts:

- `os/kernel/src/test_harness.c`: the kernel side. It spawns the test's processes
  and sets up any shared mappings by hand. Selected by `make TEST=<name>`.
- `user/src/test_<name>.c` (or `faulttest.c`): the user program(s).
- `tests/<name>.test`: which programs go to which disk sector, how long to run,
  the keys typed (`input:`, with `\r`, `\n`, `\b` escapes), and the output
  checks (`must:`, `mustnot:`, `once:`, `after:`).

| Test | What it checks |
|---|---|
| `faulttest` | A write to a page the process doesn't own is blocked and kills it |
| `shm_share` | Two processes share a page. The reader sees the writer's data, and nothing is killed |
| `shm_ro_write` | A read-only shared page: reads work, a write faults and kills only that process |
| `wnoread` | A page with the write bit but not the user bit: a write faults |
| `exit` | `exit_test` returns from main; the kernel reports code 0 and the survivor runs |
| `fgets` | `fgets` splits a long line across calls, keeps the newline, and handles backspace |
| `api` | The renamed API: `puts`, `putchar`, `getchar_nb` (-1 with no input), and `exit(7)` |
| `string` | `strcmp` gives a signed difference (0 only when equal); `strtok` splits, keeps the last token, returns NULL when done |
| `spawn` | A user program spawns two processes and gets slots 2 and 3; 0 sectors, an LBA above 255 and a full table return -1; the spawned programs run |

The programs write to virtual `$2000` (virtual page 8). The kernel decides
what that address maps to for each test.

## Notes

- The test build changes the kernel, so the runner calls `make clean` first.
  After running tests, run `make clean && make` to get the default build back.
- The simulator writes its console to `/tmp/bb6502_gpu`, the same file the
  normal run uses.
- The MMU has no write-only mapping. A write needs the user bit as well as the
  write bit, so `wnoread` is the closest case to write-only that can be tested.

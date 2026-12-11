# Memory debugging hyperiond (Valgrind and Heaptrack)

Run these outside VS Code. They use these helper scripts (Valgrind first, Heaptrack further below):

- [`bin/scripts/hyperion-valgrind.sh`](../../bin/scripts/hyperion-valgrind.sh) starts `hyperiond` under Valgrind and runs the report afterwards.
- [`bin/scripts/valgrind_report.py`](../../bin/scripts/valgrind_report.py) groups each leak or error by the first stack frame inside the repo. qmdnsengine counts as project code. The report is Markdown, written next to the log as `<log>.report.md`.

The launcher sets `QT_ENABLE_REGEXP_JIT=0` (Qt's regexp JIT causes false "uninitialised" reports) and your `qtlogging.ini`. It never pauses on errors.

## Valgrind commands

```bash
# Full run: Ctrl+C or SIGTERM at the end triggers the exit leak check
bin/scripts/hyperion-valgrind.sh run -- --debug

# Same, but lets you check for leaks while it runs
bin/scripts/hyperion-valgrind.sh live -- --debug
#   in a second terminal, after exercising a feature:
bin/scripts/hyperion-valgrind.sh check increased    # only leaks new since the last check
bin/scripts/hyperion-valgrind.sh check any          # everything currently leaked

# Re-summarise a log (defaults to the newest one)
bin/scripts/hyperion-valgrind.sh report valgrind-logs/valgrind.1234.log
```

Arguments after `--` go to `hyperiond`. Logs go to `./valgrind-logs`. Override `BIN` (executable, default `build/bin/hyperiond`), `OUTDIR` and `EXTRA_VG` (extra Valgrind options) as environment variables.

Use a Debug or RelWithDebInfo build so stacks have function names and file:line information.

## Reading the Valgrind report

Each entry groups records by the first identified project frame and shows counts, an example log line, and up to 30 stack frames with project frames marked `>>`. Look at the original log for the complete record and other grouped stacks.

Valgrind may print only a filename, such as `systray.cpp:125`. The report matches it to a project source file only if the name (or relative path) is unique among the indexed project sources; such matches are marked as heuristic. Ambiguous or missing symbols may leave project frames unidentified, and a matching filename alone does not prove a frame belongs to the project. Build with debug information and check the original stack when in doubt. A project frame provides context, not proof that the project caused the leak; indirect bytes may also be counted in a definite loss record.

- **Definitely lost** and **indirectly lost** are leaks to fix first.
- **Possibly lost** is often a Qt parent/child pattern, so check it before changing code.
- **Still reachable** is usually global or singleton state. It is only worth chasing if it grows during a run.
- Invalid read or write, and uninitialised-value records, are errors rather than leaks. They are the most urgent.
- The `--all` section lists records without identified project frames. They may include library issues or project issues with missing or ambiguous symbols; do not assume they are harmless.

To analyse an issue with an assistant, paste the relevant report entry (a few entries is enough).

## Heaptrack (faster alternative)

Heaptrack records every allocation with its call stack and runs much faster than Valgrind (roughly 1.5-3x slowdown), so it suits long runs, timing-sensitive code and release builds. It finds leaks and growth over time, but not invalid reads/writes or uninitialised values; use Valgrind for those.

Install: `sudo apt install heaptrack heaptrack-gui` (the GUI is optional).

```bash
# Record without automatically launching heaptrack_gui.
# Stop hyperiond with Ctrl+C / SIGTERM so the data file is finalised.
heaptrack --record-only build/bin/hyperiond --debug
#   writes heaptrack.hyperiond.<pid>.zst in the current directory

# Attach to an already running process instead (experimental; may crash it)
heaptrack -p <pid>

# Text analysis
heaptrack_print -l -f heaptrack.hyperiond.<pid>.zst > leaks.txt   # leaked allocations with stacks
heaptrack_print -p -f heaptrack.hyperiond.<pid>.zst               # peak memory consumers
heaptrack_print -f new.zst -d old.zst                             # diff two runs (growth between versions)
heaptrack_print -l --filter-bt-function 'LedDevice' -f <file>     # only stacks containing a function

# Interactive: flame graph, consumed-over-time chart, leaks, caller/callee views
heaptrack_gui heaptrack.hyperiond.<pid>.zst
```

### Analysing without the GUI (e.g. on Wayland)

[`bin/scripts/heaptrack_report.py`](../../bin/scripts/heaptrack_report.py) reads a Heaptrack data file through `heaptrack_print` and groups each record by the first stack frame inside the repo (qmdnsengine included), like the Valgrind report. Stacks are printed innermost-first with project frames marked `>>`.

```bash
bin/scripts/heaptrack_report.py heaptrack.hyperiond.<pid>.zst                      # leaks (default)
bin/scripts/heaptrack_report.py heaptrack.hyperiond.<pid>.zst --mode peaks         # biggest consumers at peak
bin/scripts/heaptrack_report.py heaptrack.hyperiond.<pid>.zst --mode allocators    # most allocation calls
bin/scripts/heaptrack_report.py heaptrack.hyperiond.<pid>.zst --all --out leaks.md # also list non-project records, write to file
```

Without a GUI, compare separate recordings using `heaptrack_print -f new.zst -d old.zst`. Use the same build and comparable workloads, but run one for longer or repeat a particular operation more often. Increased outstanding allocations suggest a possible leak, backlog or cache; they do not prove continuous growth. Run several durations or cycle counts and look for a consistent trend after warm-up.

### Heaptrack GUI crashes on Wayland

Some Heaptrack versions automatically launch `heaptrack_gui` when recording ends. If Qt warnings or a segmentation fault appear **after** `heaptrack_gui detected, automatically opening the file...`, the GUI may have crashed rather than `hyperiond`. Check the executable and stack trace with `coredumpctl list` and `coredumpctl info <pid>`; the daemon's shutdown message alone does not establish that all cleanup succeeded.

Use `--record-only` to avoid the automatic GUI launch and `heaptrack_print` or `heaptrack_report.py` to analyse the recording. As a diagnostic workaround, try XWayland with `QT_QPA_PLATFORM=xcb heaptrack_gui <file>`; this is not guaranteed to fix the GUI.

Tips:
- To find growth while running, use the GUI "Consumed" chart. A steadily rising line after warm-up marks a leak or unbounded cache. Select a time range to see which stacks allocated in it.
- "Leaked" means recorded allocations not freed by the end of the recording, including potentially reachable library caches or globals. It is not the same as Valgrind's "definitely lost". A project frame identifies the allocation context, not necessarily its owner or cause. Also check the peak and "allocations" views for objects that are freed late.
- It needs symbols for readable stacks, so the same release-build advice applies: use RelWithDebInfo or keep a separate `.debug` file.
- Paste the relevant `heaptrack_print -l` entries to analyse an issue with an assistant.

## Release builds

A release build has no symbols, so Valgrind output is full of `???`.

1. **Build with symbols but keep optimisation.** Use `-DCMAKE_BUILD_TYPE=RelWithDebInfo`, or `Release` with `-g`. Add `-fno-omit-frame-pointer`, and leave out `-DNDEBUG` if you want asserts. Run the launcher with `BIN` pointing at that build. Inlining can make frames look slightly off.
2. **Use a stripped release binary with separate debug info.**
   - Before stripping: `objcopy --only-keep-debug hyperiond hyperiond.debug`
   - Then: `strip hyperiond` and `objcopy --add-gnu-debuglink=hyperiond.debug hyperiond`
   - Keep the `.debug` file for the exact build. With only raw addresses, `addr2line -Cfpie hyperiond.debug 0xADDR` resolves them.
   - Valgrind picks up the debug file when it sits next to the binary.

For a leak that only shows in the release build:

1. Reproduce it with the RelWithDebInfo build under Valgrind first.
2. If it doesn't reproduce, run the release build under Heaptrack (see above), or compare memory growth over time with `ps` and `/proc/<pid>/smaps_rollup`.
3. For a live process, attach `gdb` and set a breakpoint on suspect allocations.

Valgrind slows `hyperiond` a lot, which can change timing-dependent behaviour.

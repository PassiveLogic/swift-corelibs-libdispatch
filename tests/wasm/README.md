# WASI regression suite

This folder holds the regression tests of the full WASI port. They are not
part of the upstream series. The tests that go upstream are in `../wasi`.

## Build and test

You need the Swift toolchain and the matching Swift SDK for WASI, CMake 3.31
or newer, and Ninja. Node.js 19.8 or newer is optional. The tests that need it
show as disabled without it.

```sh
export SWIFT_WASI_TOOLCHAIN_PATH="$HOME/Library/Developer/Toolchains/swift-6.4.2-RELEASE.xctoolchain"
export SWIFT_WASI_SDK_PATH="$HOME/Library/org.swift.swiftpm/swift-sdks/swift-6.4.2-RELEASE_wasm.artifactbundle/swift-6.4.2-RELEASE_wasm/wasm32-unknown-wasip1"

cmake -S . -B build-wasi -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/WASI.cmake \
  -DSWIFT_WASI_TOOLCHAIN_PATH="$SWIFT_WASI_TOOLCHAIN_PATH" \
  -DSWIFT_WASI_SDK_PATH="$SWIFT_WASI_SDK_PATH" \
  -DBUILD_TESTING=ON
cmake --build build-wasi
ctest --test-dir build-wasi --output-on-failure
```

Add `-DENABLE_SWIFT=YES` to build and test the Swift overlay. Set
`-DWASI_TEST_RUNNER=wasmtime` to use wasmtime. The default is the WasmKit of
the toolchain.

## What single-threaded WASI does

- `dispatch_async` never runs its block before it returns.
- Queued work runs only in `dispatch_main()` or in a host turn
  (`_dispatch_wasi_event_loop_perform()`).
- A blocking wait runs no queued work. A timed wait sleeps to its deadline.
  An indefinite wait that queued work must satisfy crashes with a message that
  names the call.
- Drains do not nest. A serial queue, a workloop, and a data source that
  triggers itself run one item in each step, so they cannot hold the thread.
- A root-queue item runs with a worker identity. It does not own the main
  queue or the queues that the code below it holds.
- A wall-clock timer follows a clock change at the next wake.

## Event sources

Read and write sources use `poll()`, which wasi-libc maps to `poll_oneoff`.
`dispatch_main()` waits in `poll()` when it is idle. A host turn does one
`poll()` with no timeout. Nothing tells the host about a descriptor that
becomes ready later, so a reactor must call `perform` again to see it.

- Regular files and directories are always ready, and are never polled.
- A host without descriptor subscriptions in `poll_oneoff` crashes with a named
  message when the source is registered. Browser WASI shims are such hosts.
- A descriptor that is not open crashes at registration. A descriptor that is
  closed while its source is armed crashes at the next poll.
- Some hosts, such as wasmtime, do not report the end of a pipe. The descriptor
  then stays ready. If the client does not cancel the source,
  `dispatch_main()` crashes with a named message and does not spin.
- Signal sources get only signals from `raise()` in the same program. WASI has
  no other signals.
- WASI has no processes, so there are no process sources. The Swift overlay
  leaves out process and file-system object sources.

## How the tests run

- `add_wasi_unit_test()` uses the bsdtests harness and `WASI_TEST_RUNNER`.
- `add_wasi_crash_test()` passes when the guest crashes, and the output has the
  expected message and markers. See `expect-crash.cmake`.
- The host event loop tests use `run-wasi-host-event-loop-test.mjs`. It drives a
  reactor from the event loop of Node.
- The file, signal, clock-change, and Swift tests use `run-wasi-test.mjs`. It
  can delay stdin, map a folder, move the wall clock, and hide poll features.
- `wasi_test_pump()` in `wasi-test.h` runs queued work as a host event loop
  does. A test that does not end in `dispatch_main()` calls it before it checks
  a result.

The comment at the top of each test tells what the test checks.

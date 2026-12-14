# MiniDB

[Reproduce the native recovery run](https://github.com/momintaimor/MiniDB#reproduce-an-interrupted-write).

A C++17 persistence project: an append-only key–value file, a recoverable tail, a rebuilt hash index, and a small SQL-style command interface. The benchmark and replay are captured from this engine, not invented.

## Open it

- **No installation:** extract the whole folder and open **`index.html`**. Click **Reset → Next record** to walk through writes, try a key lookup, or click **Simulate restart** at the end of the log.
- **Linux or macOS native build:** Run `./build.sh` with a C++17 compiler, then `./bin/minidb demo`. Set `MINIDB_STATIC=1` to request a fully static GNU/Linux binary.
- **Windows native build:** open `Build-Windows.cmd` in the Visual Studio x64 Native Tools Command Prompt, or from a terminal with MinGW-w64 g++ on PATH. Use `bin\minidb.exe` after building. A Windows executable is **not** included and the Windows build script has not been executed in this Linux environment. The offline showcase is the no-compiler path.

The browser replays native results and lets you inspect the recorded log. It does not run the C++ engine and does not save files.

## Native demo commands

On Linux or macOS with a C++17 compiler:

```sh
./build.sh
./bin/minidb sample.mdb sql "INSERT INTO kv VALUES ('atlas', 'applied');"
./bin/minidb sample.mdb sql "UPDATE kv SET value = 'interview' WHERE key = 'atlas';"
./bin/minidb sample.mdb sql "SELECT value FROM kv WHERE key = 'atlas';"
./bin/minidb sample.mdb scan atlas
./bin/minidb sample.mdb sql "DELETE FROM kv WHERE key = 'atlas';"
./bin/minidb sample.mdb stats
./bin/minidb demo
./bin/minidb bench 10000
```

On Windows, use PowerShell with `bin\minidb.exe` in place of `./bin/minidb`. `sql` without a statement reads one statement per input line; EOF or `.exit` exits. Keywords are case-insensitive, strings are single-quoted, and `''` escapes an apostrophe. The subset supports `INSERT INTO kv VALUES …`, `UPDATE kv SET value … WHERE key …`, `SELECT value|* FROM kv [WHERE key …]`, and `DELETE FROM kv WHERE key …`. There is one built-in table with no schemas, joins, or arbitrary predicates. Direct commands include `put`, `get`, `scan`, `del`, `list`, and `stats`.

## Engine design

1. **Write a binary frame.** Each record has a 16-byte header: four-byte `MDB1` magic, a little-endian 32-bit body length, a 32-bit body checksum, then a checksum of those first 12 header bytes. The body is an operation byte (`P` or `D`), a little-endian key length, the key, and the remaining value bytes. Checksums are FNV-1a for accidental damage detection, not cryptographic authenticity.
2. **Flush before acknowledgment.** A native write flushes the stdio buffer and calls `fsync` (POSIX) or `_commit` (Windows) before adding the pointer to the in-memory index. A failed append/flush makes that open store unusable until reopen, because the result is uncertain. One process owns the file with an exclusive OS lock. The benchmark alone uses a buffered synthetic fixture; its measured portion is read-only.
3. **Rebuild and recover.** Startup scans all valid records to reconstruct a key-to-latest-offset hash index. A tombstone deletes the key from the index. A trailing incomplete header or checksum-validated header with an incomplete body is truncated. Opening a file with a fully read but damaged header or body fails without deleting bytes. The native demo appends a known 16-byte prefix from another valid frame, verifies the old values survive, then verifies a clean second restart.
4. **Measure equivalent operations.** Indexed lookup retrieves a pointer then reads and verifies one frame. Sequential lookup streams all records and returns the most recent live value. The benchmark uses the same seeded successful lookups in both paths, validates matching outputs, warms the cache, alternates run order, and reports medians.

This is a single-process, local learning database, not a replacement for SQLite. File open costs O(total historical records); memory scales with live key count. Old records are not compacted. FNV is not a guarantee against malicious or every possible corruption. There is no directory fsync for new file creation, multi-write transaction, B+ tree, page cache, range index, network protocol, concurrent access, or hard power-loss claim. The file format is little-endian by design.

## Reproduce and verify

```sh
./build.sh
python3 tests/test_cli.py
python3 capture.py
node tests/test_showcase.cjs   # optional offline replay check
```

`tests/test_cli.py` covers separate-process persistence, overwrites/deletion, both interrupted-write cases, corruption handling, bounds, SQL quoting and errors, and deterministic indexed-vs-scan agreement. `capture.py` regenerates the embedded trace and benchmark used by the offline gallery. It expects a GNU-style `c++ --version` command; if your compiler command is different, set `CXX`. See **evidence.js** for the exact observations and conditions. Treat the measured speedup as specific to the recorded workload, build and machine.

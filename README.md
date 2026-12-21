# Custom Mini-Shell and File System Analysis Tool (`minishell`)






**Sakarya University — Software Engineering Department**  
**Course:** SWE-301 / BSM-308 System Programming (2026–2027 Fall Term Project 2)

A modular POSIX C application that combines a custom interactive mini-shell with left-to-right file descriptor redirection, recursive directory and inode analysis, file/link manipulation utilities, and a controlled 4-method I/O buffering benchmark.

---

## Table of Contents
- [Team Members & Responsibilities](#team-members--responsibilities)
- [Repository Structure](#repository-structure)
- [Features](#features)
- [Build & Run](#build--run)
- [Usage & Command Reference](#usage--command-reference)
- [Automated Test Suite](#automated-test-suite)
- [Experimental Summary (E1–E4)](#experimental-summary-e1e4)
- [Known Limitations & Future Work](#known-limitations--future-work)

---

## Team Members & Responsibilities

| Member | Student ID | Module / Files | Implementation Scope | Research Questions |
| :--- | :--- | :--- | :--- | :--- |
| **Civancan Aktaş** (Student 1) | `B241202077` | `main.c`, `shell.c`, `redirection.c` | Quote-aware tokenizer, `fork`/`execvp`/`waitpid`, `dup2` redirections (`>`, `>>`, `<`, `2>`, `2>&1`, `N>`), parent `myumask` descriptor save/restore | RQ1, H4 |
| **Mert Önder** (Student 2) | `B241202071` | `dir_manager.c` | `myls -F`, `mydu [-n]`, `opendir`/`readdir`/`closedir`, `lstat()`, dynamic `PathList` & `(st_dev, st_ino)` `InodeSet` | RQ2, RQ3, H3 |
| **Mert Ali Maden** (Student 3) | `B231202043` | `file_ops.c` | `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, 4-method `mycat_bench` | RQ4, H1, H2 |

---

## Repository Structure

```text
.
├── Makefile
├── README.md
├── doc/
│   └── Project_Report.pdf        # 10-page technical report (E1–E4 tables, charts, discussion)
├── include/
│   ├── shell.h
│   ├── redirection.h
│   ├── dir_manager.h
│   └── file_ops.h
├── src/
│   ├── main.c
│   ├── shell.c
│   ├── redirection.c
│   ├── dir_manager.c
│   └── file_ops.c
└── tests/
    ├── test_suite.sh             # Automated 10-scenario PASS/FAIL test script
    ├── testdata/
    └── expected/
```

---

## Features

- **Interactive Mini-Shell Core:** Reads commands via `fgets()`, ignores empty lines, supports single/double quote-aware argument tokenization, and runs external commands in child processes using `fork()`, `execvp()`, and `waitpid()`. Automatically toggles prompt output using `isatty(STDIN_FILENO)`.
- **Left-to-Right Redirection Engine:** Parses up to `MAX_REDIRS` (`16`) redirection records (`>`, `>>`, `<`, `2>`, `2>&1`, and custom descriptors `N>` such as `3>` and `9>`). Applies redirections sequentially via `open()` and `dup2()`, closing temporary descriptors immediately after duplication.
- **Parent-Safe `myumask`:** Executes `myumask` inside the parent process so mask updates persist across subsequent commands. When combined with redirections, it backs up and restores `stdin`/`stdout`/`stderr` using `dup()` and `dup2()`.
- **Cycle-Safe Directory & Inode Analysis:**
  - `myls -F` copies names with `strdup()`, sorts with `qsort()`, and classifies entries with `lstat()` (`/` directory, `@` symbolic link, `*` executable).
  - `mydu [-n]` follows the bounded-descriptor `prsize8` pattern (collects subdirectory paths, calls `closedir()` before recursing), skips `.` and `..`, does not follow symbolic links, and tracks `(st_dev, st_ino)` pairs to prevent hard-link double counting and directory cycles.
- **File, Link & I/O Benchmark Utilities:** Wraps `link()`, `symlink()`, `readlink()`, `chmod()`, `umask()`, and `unlink()` with full `perror()` reporting. `mycat_bench` compares unbuffered/buffered system calls (`read`/`write` with `write_all()` short-write handling) against `stdio` (`fgetc`/`fputc` with `int` and `fread`/`fwrite` with `fflush()`/`ferror()` checks before `fclose()`).

No external libraries are required; the project uses only standard C11 and POSIX interfaces.

---

## Build & Run

### Prerequisites
- Linux or WSL2 (Ubuntu) environment
- `gcc` and `make` (`sudo apt install build-essential`)

### Compile
Compiles with `-Wall -Wextra -Wpedantic -std=c11 -D_POSIX_C_SOURCE=200809L` and zero warnings:

```bash
make clean && make
```

### Run Interactive Shell
```bash
./minishell
```

### Clean Build Artifacts
```bash
make clean
```

---

## Usage & Command Reference

### Built-in Commands

| Command | Description |
| :--- | :--- |
| `myls -F [directory]` | Lists directory entries in sorted order with type suffixes (`/`, `@`, `*`) using `lstat()`. |
| `mydu [-n] [directory]` | Computes total logical file size (`st_size`) in bytes and KiB/MiB. `-n` disables hard-link `(st_dev, st_ino)` tracking. |
| `mylink <source> <target>` | Creates a hard link via `link()`. |
| `mysymlink <target> <link_name>` | Creates a symbolic link via `symlink()`. |
| `myreadlink <link_name>` | Reads and prints the target path of a symbolic link via `readlink()`. |
| `mychmod <octal_mode> <file>` | Changes file permission bits via `chmod()` (e.g., `0600`, `0755`). |
| `myumask [octal_mask]` | Prints the current mask or sets a new process `umask` (e.g., `0027`). |
| `myunlink <file>` | Removes a directory entry via `unlink()`. |
| `mycat_bench <source> <prefix> [method]` | Copies `<source>` to separate target files using one or all methods (`A`, `B_128B`, `B_1K`, `B_8K`, `B_64K`, `C`, `D_128B`, `D_1K`, `D_8K`, `D_64K`). |
| `exit` | Exits `minishell`. |

### Redirection Examples

```bash
# Output overwrite and append
echo "first line" > out.txt
echo "second line" >> out.txt

# Input redirection
cat < out.txt

# Standard error redirection
ls /nonexistent 2> err.txt

# Redirection order (left-to-right semantics)
./redir_test > combined.txt 2>&1   # Both stdout and stderr go to combined.txt
./redir_test 2>&1 > only_out.txt   # stderr goes to terminal; stdout goes to only_out.txt

# Custom file descriptor redirection (N>)
./fd_test 3> fd3.txt 9> fd9.txt
```

---

## Automated Test Suite

Run all 10 minimum verification scenarios inside an isolated temporary directory (no root privileges required):

```bash
make test
```

Covered scenarios:
1. External command execution and child wait (`fork`/`execvp`/`waitpid`)
2. Output overwrite (`>`) and append (`>>`) redirection
3. Standard input (`<`) redirection
4. Redirection order (`> file 2>&1` vs `2>&1 > file`)
5. Custom file descriptor redirection (`3>` and `9>`)
6. `myls -F` classification (`/`, `@`, `*`)
7. `mydu` vs `mydu -n` hard-link deduplication
8. `mylink`, `mysymlink`, `myreadlink`, `mychmod`, and `myumask`
9. Open file descriptor readability after `unlink()`
10. Byte-for-byte correctness (`cmp -s`) across all 10 `mycat_bench` outputs

---

## Experimental Summary (E1–E4)

**Environment:** Linux `6.18.33.2-microsoft-standard-WSL2` (`x86_64`), `ext4` (`/dev/sdd`), AMD Ryzen 7 7840HS (16 threads), 15 GiB RAM.  
**Timing Command (E4):**
```bash
TIMEFORMAT='%R %U %S'; time printf "mycat_bench bench_20m.bin out B_8K\nexit\n" | ./minishell >/dev/null
```
*(Covers file open, full copy loop, `fflush()`, and `close()`/`fclose()`. Each configuration was executed 3 times on a 20 MiB / `20,971,520` B file and verified with `cmp -s`.)*

| Experiment | Key Result | Hypothesis |
| :--- | :--- | :--- |
| **E1 — Redirection Order** | `> out.txt 2>&1` sends both streams to file; `2>&1 > out.txt` leaves `stderr` on terminal and `stdout` in file. | **H4 Supported** |
| **E2 — Traversal Scaling (`mydu`)** | `100` files (`d=2`): `0.003 s` → `1,000` files (`d=5`): `0.007 s` → `3,000` files (`d=10`): `0.030 s` (`0` errors). | Linear scaling |
| **E3 — Hard-Link Inode Effect** | True size: `350.00 KiB` (`358,400 B`). `mydu`: `350.00 KiB` (`0.00%` error). `mydu -n`: `800.00 KiB` (`+128.57%`, `100 KiB` × 2 + `250 KiB` × 1 extra hard links). | **H3 Supported** |
| **E4 — 20 MiB Copy Benchmark** | Mean real time: `read/write 1 B` `38.685 s` (`90.6%` sys) vs. `64 KiB` `0.024 s` (`1,611×` faster); `fgetc/fputc` `0.215 s`; `fread/fwrite` `0.026–0.045 s`. All `cmp -s` checks: `OK`. | **H1 Supported, H2 Partially Supported** |

Full tables, charts, and technical analysis are available in [doc/Project\_Report.pdf](https://www.google.com/search?q=doc%2FProject_Report.pdf).

---

## Known Limitations & Future Work

- **Out of Scope:** Pipes (`|`), background execution (`&`), job control signals, and environment variable expansion (`$VAR`) are not implemented.
- **Redirection Operators:** Append on arbitrary descriptors (`2>>`, `3>>`) and general descriptor duplication (`N>&M` beyond `2>&1`) are not currently supported.
- **Inode Lookup Complexity:** `InodeSet` uses a dynamic array with linear `O(N)` search. Replacing it with an `O(1)` hash table is the primary optimization for multi-million-file directory trees.
- **External Timing:** `mycat_bench` reports copy completion; `real`/`user`/`sys` timing is collected externally via `time` or `/usr/bin/time`.

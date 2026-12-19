<<<<<<< HEAD
# Custom Mini-Shell and File System Analysis Tool (`minishell`)

Sakarya University — Software Engineering Department  
2026–2027 System Programming (SWE-301 / BSM-308) Term Project 2

## Team Members & Responsibilities
- **Civancan Aktaş (Student 1):** Mini-shell core (`shell.c`, `main.c`), command parsing, process management (`fork`/`execvp`/`waitpid`), I/O redirection (`redirection.c`: `>`, `>>`, `<`, `2>`, `2>&1`, `N>`), RQ1 & H4.
- **Mert Önder (Student 2):** Directory traversal & inode analysis (`dir_manager.c`: `myls -F`, `mydu [-n]`), `opendir`/`readdir`/`closedir`, `stat`/`lstat`, `(st_dev, st_ino)` tracking, RQ2, RQ3 & H3.
- **Mert Ali Maden (Student 3):** File/link operations & I/O benchmark (`file_ops.c`: `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, `mycat_bench`), RQ4, H1 & H2.

## Build & Run
Requirements: Linux/POSIX environment with `gcc` and `make`.

```bash
make clean && make
./minishell
```

## Supported Commands & Redirections
### Built-in Commands
- `myls -F [directory]` — Lists directory entries sorted alphabetically with suffixes (`/` directory, `@` symbolic link, `*` executable).
- `mydu [-n] [directory]` — Computes total logical file size (`st_size`) recursively while preventing hard-link double counting via `(st_dev, st_ino)`. Use `-n` to disable hard-link tracking.
- `mylink <source> <target>` — Creates a hard link (`link()`).
- `mysymlink <target> <link_name>` — Creates a symbolic link (`symlink()`).
- `myreadlink <link_name>` — Reads and prints symbolic link target (`readlink()`).
- `mychmod <octal_mode> <file>` — Updates permission bits (`chmod()`).
- `myumask [octal_mask]` — Displays or updates the shell's file mode creation mask (`umask()`).
- `myunlink <file>` — Removes a directory entry (`unlink()`).
- `mycat_bench <source> <target_prefix> [method]` — Copies `<source>` using 4 I/O methods:
  - `A`: 1-byte `read()`/`write()`
  - `B_128B`, `B_1K`, `B_8K`, `B_64K`: Buffered `read()`/`write()`
  - `C`: `fgetc()`/`fputc()` (using `int`)
  - `D_128B`, `D_1K`, `D_8K`, `D_64K`: Buffered `fread()`/`fwrite()`
- `exit` — Exits `minishell`.

### Redirection Examples (Applied Left-to-Right)
```bash
echo test > out.txt
echo more >> out.txt
cat < input.txt
./prog > out.txt 2>&1
./prog 2>&1 > out.txt
./fd_prog 3> fd3.txt 9> fd9.txt
```

## Automated Tests
Runs in an isolated temporary directory without root privileges and reports `PASS`/`FAIL` for all 10 minimum scenarios:
```bash
make test
```

## Known Limitations
- Pipes (`|`), background execution (`&`), job control, and environment variable expansion (`$VAR`) are outside the project scope.
- `mycat_bench` reports copy completion; timing (`real`, `user`, `sys`) is measured externally with `time` or `/usr/bin/time`.
=======
# Custom Mini-Shell and File System Analysis Tool (`minishell`)

Sakarya University — Software Engineering Department  
2026–2027 System Programming (SWE-301 / BSM-308) Term Project 2

## Team Members & Responsibilities
- **Civancan Aktaş (Student 1):** Mini-shell core (`shell.c`, `main.c`), command parsing, process management (`fork`/`execvp`/`waitpid`), I/O redirection (`redirection.c`: `>`, `>>`, `<`, `2>`, `2>&1`, `N>`), RQ1 & H4.
- **Mert Önder (Student 2):** Directory traversal & inode analysis (`dir_manager.c`: `myls -F`, `mydu [-n]`), `opendir`/`readdir`/`closedir`, `stat`/`lstat`, `(st_dev, st_ino)` tracking, RQ2, RQ3 & H3.
- **Mert Ali Maden (Student 3):** File/link operations & I/O benchmark (`file_ops.c`: `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, `mycat_bench`), RQ4, H1 & H2.

## Build & Run
Requirements: Linux/POSIX environment with `gcc` and `make`.

```bash
make clean && make
./minishell
```

## Supported Commands & Redirections
### Built-in Commands
- `myls -F [directory]` — Lists directory entries sorted alphabetically with suffixes (`/` directory, `@` symbolic link, `*` executable).
- `mydu [-n] [directory]` — Computes total logical file size (`st_size`) recursively while preventing hard-link double counting via `(st_dev, st_ino)`. Use `-n` to disable hard-link tracking.
- `mylink <source> <target>` — Creates a hard link (`link()`).
- `mysymlink <target> <link_name>` — Creates a symbolic link (`symlink()`).
- `myreadlink <link_name>` — Reads and prints symbolic link target (`readlink()`).
- `mychmod <octal_mode> <file>` — Updates permission bits (`chmod()`).
- `myumask [octal_mask]` — Displays or updates the shell's file mode creation mask (`umask()`).
- `myunlink <file>` — Removes a directory entry (`unlink()`).
- `mycat_bench <source> <target_prefix> [method]` — Copies `<source>` using 4 I/O methods:
  - `A`: 1-byte `read()`/`write()`
  - `B_128B`, `B_1K`, `B_8K`, `B_64K`: Buffered `read()`/`write()`
  - `C`: `fgetc()`/`fputc()` (using `int`)
  - `D_128B`, `D_1K`, `D_8K`, `D_64K`: Buffered `fread()`/`fwrite()`
- `exit` — Exits `minishell`.

### Redirection Examples (Applied Left-to-Right)
```bash
echo test > out.txt
echo more >> out.txt
cat < input.txt
./prog > out.txt 2>&1
./prog 2>&1 > out.txt
./fd_prog 3> fd3.txt 9> fd9.txt
```

## Automated Tests
Runs in an isolated temporary directory without root privileges and reports `PASS`/`FAIL` for all 10 minimum scenarios:
```bash
make test
```

## Known Limitations
- Pipes (`|`), background execution (`&`), job control, and environment variable expansion (`$VAR`) are outside the project scope.
- `mycat_bench` reports copy completion; timing (`real`, `user`, `sys`) is measured externally with `time` or `/usr/bin/time`.
>>>>>>> 3ea8310675b923a8da1d15019852f784c1524bd5

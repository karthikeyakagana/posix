# AOS Assignment 2 — POSIX Shell (C++)

A compact POSIX-style shell implemented in C++. It supports semicolon-separated command lists, background jobs (`&`), I/O redirection (`<`, `>`, `>>`), pipelines (`|`), prompt formatting, history, autocomplete, and commands (`cd`, `pwd`, `echo`, `ls`, `pinfo`, `search`).

## Build & Run
```bash
make            # builds the binary: ./shell
./shell         # run the shell
make clean      # remove objects and binary
```
Toolchain: `g++ -std=gnu++17` with warnings enabled (see `makefile`).

## Repository Layout
```
code/
├── include/
│   └── shell.hpp
├── src/
│   ├── main.cpp
│   ├── prompt.cpp
│   ├── parse.cpp
│   ├── execution.cpp
│   ├── buildcommands.cpp
│   ├── pinfo.cpp
│   ├── search.cpp
│   ├── history.cpp
│   ├── cmdlineedit.cpp
│   ├── signal.cpp
│   └── utils.cpp
├── makefile
└── README.md
```

## What maps to what (by assignment requirement)

1) **Prompt & basic UI** — `prompt.cpp`, `parse.cpp`  
   - Formats `<user@host:cwd>` with `~` for home and color tint.  
   - Tokenization resilient to extra spaces/tabs via `tokenise()`, `split_semicolons()`.

2) **Built‑ins: `cd`, `pwd`, `echo`** — `buildcommands.cpp`  
   - `build_cd()` handles `.` `..` `-` `~` and maintains `prevdir`.  
   - `build_pwd()` prints absolute path; `build_echo()` prints args as-is (spaces preserved).  
   - These do **not** use `exec*` (implemented directly).

3) **`ls` with `-a`, `-l` (multi-args, files/dirs)** — `buildcommands.cpp`  
   - `build_ls()` decodes flags in any order, supports multiple targets.  
   - `lists()` prints one-column default or long format (`-l`) with permissions, links, owner/group, size, mtime.  

4) **System commands (fg/bg) & PID print for background** — `execution.cpp`  
   - `launch_seg()` forks; foreground waits with `waitpid(WUNTRACED)`; background uses `setpgid(0,0)` and prints `[pid]`.  

5) **`pinfo`** — `pinfo.cpp`  
   - Reads `/proc/<pid>/{stat,statm,exe}`; prints status `{R/S/S+/Z/T}`, virtual memory, and executable path (`~`-shortened).  
   - Appends `+` when the process is the shell’s current foreground job.

6) **`search <name>`** — `search.cpp`  
   - Recursive directory walk from CWD using `opendir/readdir`, returns `True`/`False`.

7) **I/O redirection `<`, `>`, `>>`** — `parse.cpp`, `utils.cpp`, `buildcommands.cpp`, `execution.cpp`  
   - `parse.cpp` recognizes `<`, `>`, `>>` into `cmdseg.redir`.  
   - `utils.cpp` provides `openinputfile()` and `openoutputfile()` (0644, append vs truncate).  
   - `run_built()` wires redirection for built‑ins; `execution.cpp` handles it for external commands via `dup2`.

8) **Pipelines (`|`) with any length** — `parse.cpp`, `execution.cpp`  
   - `parse_pipe()` splits stages; `run_pipeline()` creates `pipe()` chains and connects each stage’s stdin/stdout.

9) **Redirection within pipelines** — `parse.cpp`, `buildcommands.cpp`, `execution.cpp`  
   - Per‑segment redirections are honored alongside the pipeline, e.g. `… | grep … > out.txt`.

10) **Simple signals** — `signal.cpp`, `execution.cpp`, `cmdlineedit.cpp`  
   - `SIGINT`/`SIGTSTP` forwarded to active foreground child (Ctrl‑C/Ctrl‑Z).  
   - `SIGCHLD` reaps and prints when background jobs exit.  
   - Ctrl‑D cleanly exits the shell from line editor (`cmdlineedit.cpp`).

11) **Autocomplete (TAB)** — `cmdlineedit.cpp`  
   - Raw TTY editor with: file/dir completion from CWD, command completion for built‑ins and `$PATH` commands, common‑prefix fill & listing on ambiguity.

12) **History (persisted, max 20; print last 10 by default)** — `history.cpp`, `cmdlineedit.cpp`, `main.cpp`  
   - Maintains an on‑disk history file in the user’s HOME; avoids duplicate consecutive entries.  
   - `build_history()` supports `history <n>`.  
   - Up/Down arrows browse history into the editable prompt buffer.


## Approach

### 1) Design goals
- **Correctness first**: each requirement works in isolation (built‑ins, redirection, pipes, signals), then compose them.
- **Keep the shell responsive**: never block the shell itself on Ctrl‑C/Z intended for a child; only the current foreground job is affected.
- **Minimal abstractions**: represent each *job* and *segment* explicitly so it’s easy to connect pipes and apply redirections.

### 2) Architecture:
```
+-------------------------------+
|          main.cpp             |
|  REPL: prompt → read → run    |
+-------------------------------+
            │ line
            ▼
+-------------------------------+
|          parse.cpp            |
| split at ';' → jobs           |
| for each job:                 |
|   split at '|' → segments     |
|   detect < > >>               |
+-------------------------------+
            │ pipeline spec
            ▼
+-------------------------------+
|        execution.cpp          |
| build pipes → fork children   |
| wire dup2 + redirections      |
| run built‑ins or execvp       |
| wait (fg) / record (bg)       |
+-------------------------------+
   │ signals         │ built‑ins
   ▼                 ▼
signal.cpp     buildcommands.cpp
                   │
                   ├─ ls (lists, permissions, pad helpers)
                   ├─ cd / pwd / echo
                   ├─ pinfo (/proc), search (recursive)
                   └─ history (file) + line editor hooks
```

### 3) Parsing strategy
1. **Job split**: break the input on `;` into independent jobs, trimming extra spaces/tabs. Empty pieces are ignored.
2. **Pipeline split**: for each job, split on `|` to get *segments*. Each segment is then tokenized to find **redirections**:
   - `infile` after `<`
   - `outfile` after `>` (truncate) or `>>` (append)
   - the rest of the tokens become `argv` for that segment
3. **Data model** (conceptual):
```cpp
struct redir { string in, out; bool append; };
struct cmdseg { vector<string> argv; redir r; bool is_builtin; };
struct Pipe { vector<cmdseg> seg; bool background; };
```
This mirrors how the executor needs information and makes *per‑segment* redirection inside pipelines straightforward.

### 4) Execution model (pipelines + redirections)
For each `Job`:
- Create a chain of `pipe()` fds for N segments.
- For segment *i*:
  - **Child**: `fork()` → setpgid, then
    - If `r.in` exists, `open()` and `dup2(fd, STDIN_FILENO)`.
    - If `r.out` exists, `open()` with `O_TRUNC` or `O_APPEND` and `dup2(fd, STDOUT_FILENO)`.
    - If not first segment, `dup2(prev_read, STDIN_FILENO)`.
    - If not last segment,  `dup2(curr_write, STDOUT_FILENO)`.
    - Close all unused fds promptly.
    - If builtin → call handler; else → `execvp(argv[0], argv)`.
  - **Parent**:
    - Close write end immediately after forking child i.
    - Keep the read end to pass into segment i+1.

### 5) Job control & signals (Ctrl‑C / Ctrl‑Z / background reaping)
- I track the **current foreground PID**.  
  - **Ctrl‑C (SIGINT)**: forwarded to that PID only → interrupts the running child without killing the shell.
  - **Ctrl‑Z (SIGTSTP)**: forwarded to that PID → the child stops and the shell regains control; the state is reflected with `S/S+` in `pinfo`.

### 6) Built commands vs external programs
- Built the commands (`cd`, `pwd`, `echo`, `ls`, `pinfo`, `search`, `history`) run **in‑process** so they can change shell state (e.g., `cd`). I handled redirections around them by temporarily duping stdin/stdout, running the builtin, then restoring the original fds.
- Everything else uses `execvp` after the redirection and pipe wiring.

### 7) `ls -a -l` details
- I iterate entries with `opendir/readdir` and skip dotfiles unless `-a` is present.
- For `-l`, I call `lstat` and format:
  - permission bits (`-rwxr-xr--`), link count, owner, group, size, mtime
- I implemented small **padding helpers** (left/right) to align columns, which keeps output stable across terminals.

### 8) `pinfo` strategy
- Read `/proc/<pid>/stat` to get state, `/proc/<pid>/statm` for memory, and resolve `/proc/<pid>/exe` for the absolute path.
- If `<pid>` is omitted, I use the shell’s own PID.
- I add a `+` to the process state when it matches the **current foreground** child, so `S+` means “stopped and in the foreground group.”

### 9) Line editor & autocomplete
- I enable **raw mode** with `termios` to read keys one byte at a time.
- Supported keys: Enter, Backspace, arrows (left/right for cursor movement; up/down to recall history), and **TAB** for completion.
- Autocomplete:
  - Gather candidates from CWD (files/dirs) and from `$PATH` (executables) + built‑ins.
  - If one match → insert it.
  - If multiple → compute the **longest common prefix** and insert it; on a second TAB, print a compact list of choices.
- Ctrl‑D on an empty line exits cleanly (restoring terminal settings).

### 10) History
- Commands you run are appended to a file in `$HOME` (capped length). Adjacent duplicates are ignored.
- `history` prints the last 10 by default or `history N` for a custom count.
- Up/Down keys move through the in‑memory ring and paste the command back into the editable buffer.

### 11) Redirection + pipeline examples (tested)
```bash
# 1) Redirect both ends
cat < in.txt | wc -l > lines.txt

# 2) Append mode
echo first  >> log.txt
echo second >> log.txt
```

### 12) Error handling & edge cases
- Missing files (`cat < no_such.txt`), permission errors, and bad redirection syntax produce clear `perror` messages.
- Empty commands from extra `;` or `|` are skipped, so `echo a || echo b` doesn’t crash.

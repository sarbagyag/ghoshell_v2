# ghoshell_v2

A handwritten Unix shell in C that supports multi-stage pipelines, I/O redirection (`<`, `>`, `>>`), and built-in command detection. Written from scratch to understand how real shells work under the hood.

---

## Features

- Interactive REPL with a custom prompt (`ghoshell_v2>`)
- Multi-command pipelines: `cmd1 | cmd2 | cmd3 | ...` (up to 32 stages)
- Input redirection: `cmd < file`
- Output redirection: `cmd > file` and `cmd >> file` (append)
- Mixed redirection and pipes: `cmd1 < infile | cmd2 > outfile`
- Built-in detection stub for `cd`, `exit`, `help`
- AddressSanitizer enabled in debug builds

---

## File Structure

```
ghoshell_v2/
├── ghoshell_v2.h   — shared types (Command, Pipeline) and function declarations
├── shell.c         — main loop, prompt, Pipeline teardown
├── parser.c        — tokeniser: splits input into a Pipeline of Commands
├── executor.c      — creates pipes, forks children, sets up dup2, calls execvp
├── builtins.c      — is_builtin() predicate (cd / exit / help)
└── Makefile        — clang build with -Wall -Wextra -fsanitize=address
```

---

## Build & Run

```sh
make          # produces ./ghoshell_v2
./ghoshell_v2
```

```sh
make clean    # remove object files and binary
```

---

## Architecture Overview

### High-Level Component Flow

```mermaid
flowchart TD
    A["main()\nshell.c"] -->|"fgets() raw string"| B["parse_input()\nparser.c"]
    B -->|"strsep on '|'"| C["parse_command()\nparser.c"]
    C -->|"fills Command{args, infile, outfile, append}"| D["Pipeline *p\n{cmds[], num_cmds}"]
    D --> E{"num_cmds?"}
    E -->|"== 0"| F["continue (empty input)"]
    E -->|"== 1"| G["single-command path\nexecutor.c"]
    E -->|"> 1"| H["pipeline path\nexecutor.c"]
    G --> G1["fork()"]
    G1 -->|"child"| G2["setup_redirects()\nexecvp()"]
    G1 -->|"parent"| G3["waitpid()"]
    H --> H1["pipe() × (N-1)"]
    H1 --> H2["fork() × N children"]
    H2 -->|"each child"| H3["dup2 pipe ends\nsetup_redirects()\nexecvp()"]
    H2 -->|"parent"| H4["close all pipe fds\nwait() × N"]
    G2 & H3 --> I["is_builtin() check\nbuiltins.c"]
```

### Data Structures

```mermaid
classDiagram
    class Pipeline {
        +Command* cmds
        +int num_cmds
    }
    class Command {
        +char** args
        +char* infile
        +char* outfile
        +int append
    }
    Pipeline "1" --> "1..32" Command : cmds[]
```

---

## How a Pipeline Executes

For the input `cat file.txt | grep foo | wc -l`, the shell creates **2 pipes** and **3 child processes**. The parent never touches the data — it only waits.

### Pipe Chain Data Flow

```mermaid
flowchart LR
    FD0([stdin\nfd 0])
    CMD0["cat file.txt\nchild 0"]
    P0[["pipe[0]\n[1]→[0]"]]
    CMD1["grep foo\nchild 1"]
    P1[["pipe[1]\n[1]→[0]"]]
    CMD2["wc -l\nchild 2"]
    FD1([stdout\nfd 1])

    FD0 --> CMD0
    CMD0 -->|"write end\npipe[0][1]"| P0
    P0 -->|"read end\npipe[0][0]"| CMD1
    CMD1 -->|"write end\npipe[1][1]"| P1
    P1 -->|"read end\npipe[1][0]"| CMD2
    CMD2 --> FD1
```

### Per-Child Setup Sequence

```mermaid
sequenceDiagram
    participant Parent as Parent shell
    participant Kernel
    participant Child as Child i

    Parent->>Kernel: pipe(pipefds[i]) for each gap
    Parent->>Kernel: fork()
    Kernel-->>Child: returns 0 (child branch)

    note over Child: Wire up stdin
    Child->>Kernel: dup2(pipefds[i-1][0], STDIN_FILENO)  [if i > 0]

    note over Child: Wire up stdout
    Child->>Kernel: dup2(pipefds[i][1], STDOUT_FILENO)   [if i < N-1]

    note over Child: Leak prevention
    Child->>Kernel: close(pipefds[j][0/1]) for all j

    note over Child: File redirects (< >)
    Child->>Kernel: setup_redirects() — dup2 over fds 0/1 again if needed

    note over Child: Hand off to program
    Child->>Kernel: execvp(args[0], args)
    note over Child: process image replaced — child is gone

    Parent->>Kernel: close all pipe fds (critical — unblocks EOF)
    Parent->>Kernel: wait(NULL) × N
```

---

## Key System Calls Explained

### `fork()`

```c
pid_t pid = fork();
```

Duplicates the calling process. The kernel returns **twice**:
- In the **parent**: `pid` = child's PID (> 0)
- In the **child**: `pid` = 0

Both processes share the same open file descriptors at the moment of the fork, which is exactly what makes pipes work — the pipe file descriptors are inherited by every child.

### `pipe()`

```c
int pipefds[2];
pipe(pipefds);
// pipefds[0] = read end
// pipefds[1] = write end
```

Creates a unidirectional kernel buffer. One process writes to `[1]`, another reads from `[0]`. A read on an empty pipe **blocks** until data arrives *or* all write-end file descriptors are closed — this is why the parent **must** close its copies of the pipe ends after forking, otherwise `wc -l` would hang forever waiting for EOF that never comes.

### `dup2()`

```c
dup2(pipefds[i-1][0], STDIN_FILENO);  // redirect stdin
dup2(pipefds[i][1],   STDOUT_FILENO); // redirect stdout
```

Makes file descriptor `newfd` (e.g. `STDIN_FILENO = 0`) refer to the same open file description as `oldfd`. After this call, anything the process reads from `stdin` comes from the pipe's read end. The old `oldfd` is still open, so we `close()` it immediately after — leaving only the standard slot wired up.

I/O redirections (`< infile`, `> outfile`) use the exact same mechanism in `setup_redirects()`, just replacing the pipe fd with a file opened via `open()`.

### `execvp()`

```c
execvp(p->cmds[i].args[0], p->cmds[i].args);
```

Replaces the child's process image with a new program. The `v` means the arguments are passed as a `NULL`-terminated array; the `p` means the shell's `PATH` is searched automatically. File descriptors **survive** `execvp` (unless marked `O_CLOEXEC`), so the dup2'd stdin/stdout plumbing carries over into `grep`, `wc`, etc.

If `execvp` returns at all, the program wasn't found — `perror` and `exit(1)` prevent the child from running the parent's main loop.

---

## Parser: How Input Becomes a Pipeline

```
"cat file.txt | grep foo | wc -l\n"
         │
         │  strsep on '|'
         ▼
 segments: ["cat file.txt ", " grep foo ", " wc -l\n"]
         │
         │  parse_command() on each segment
         │  strsep on ' \t\n'
         ▼
 Command 0: args=["cat","file.txt",NULL]  infile=NULL outfile=NULL
 Command 1: args=["grep","foo",NULL]      infile=NULL outfile=NULL
 Command 2: args=["wc","-l",NULL]         infile=NULL outfile=NULL
```

Redirect tokens (`<`, `>`, `>>`) are consumed in-place: when the tokeniser sees `>`, it immediately calls `strsep` again to grab the filename and stores it in `cmd->outfile`, skipping that token from `args`.

---

## Memory Layout

`free_pipeline()` in `shell.c` mirrors the allocation in `parser.c`:

```
malloc(Pipeline)
  └── malloc(MAX_CMDS × sizeof(Command))   ← p->cmds
        └── malloc(MAX_ARGS × sizeof(char*)) per Command ← cmd->args
                   (pointers into the fgets buffer — NOT heap strings)
```

`cmd->args` holds pointers into the original `input[]` stack buffer (which `strsep` null-terminates in place). Only the pointer arrays themselves are heap-allocated, so `free_pipeline` frees `cmd->args` and `p->cmds` and `p` — but **not** the string data.

---

## Limits

| Constant    | Value | Meaning                    |
|-------------|-------|----------------------------|
| `MAX_INPUT` | 1024  | Max bytes per input line   |
| `MAX_ARGS`  | 64    | Max arguments per command  |
| `MAX_CMDS`  | 32    | Max stages in one pipeline |

---

## What's Not Yet Implemented

- **Built-in execution** — `is_builtin()` detects `cd / exit / help` but `executor.c` just prints an error; builtins must run in the parent process (no fork) to affect shell state
- **Signal handling** — `Ctrl-C` kills the shell itself instead of only the foreground job
- **Background jobs** (`&`)
- **Environment variable expansion** (`$HOME`, `$PATH`, etc.)
- **Quoting** — `echo "hello world"` is parsed as three tokens

---

## Example Session

```
ghoshell_v2> ls -l | grep ".c" | wc -l
       4
ghoshell_v2> cat test.txt | sort | uniq -c | sort -rn | head -5
ghoshell_v2> cat < test.txt | grep foo > out.txt
ghoshell_v2> ^D
```

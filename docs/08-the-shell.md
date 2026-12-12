# 08: The shell

*Implemented in milestone 6.* This is the payoff: an interactive prompt running
on the bare kernel. Build steps in
[milestones/milestone-6-shell.md](milestones/milestone-6-shell.md).

## What it is

A read–eval–print loop (REPL). It reads a line from the keyboard buffer, parses
it into a command and arguments, dispatches to a built-in, prints the result,
and loops. No processes, no external programs: every command is a C function
compiled into the kernel.

```
loop:
    print "nutshell> "
    line = read_line()          # from the keyboard ring buffer (M4)
    argv = tokenize(line)       # split on spaces
    cmd  = lookup(argv[0])      # find matching built-in
    if cmd: cmd(argc, argv)
    else:   print "unknown command"
```

## Built-in commands (v1.0.0)

| Command | Does |
|---------|------|
| `help` | List available commands. |
| `echo <args>` | Print the arguments back. |
| `clear` | Clear the screen (VGA). |
| `mem` | Show memory stats (total/used/free frames: from M5). |
| `memfrag` | Show contiguous free runs and allocated versus reserved frames. |
| `uptime` | Show timer ticks / seconds since boot (from M3). |
| `irqstats` | List delivery counters for PIC lines 0 to 15. |
| `serialstats` | Show COM1 bytes dropped after the transmit-ready wait expired. |
| `reboot` | Reboot the machine (8042 pulse or triple-fault). |
| `panic` | Deliberately trigger a fault: proves the exception handlers. |

Adding a command = one function + one row in the dispatch table. Keep them
tiny; the shell's value is the *machinery*, not a big command set.

## Command table pattern

```c
typedef void (*cmd_fn)(int argc, char **argv);

struct command {
    const char *name;
    const char *help;
    cmd_fn      fn;
};

static const struct command commands[] = {
    { "help",   "list commands",        cmd_help },
    { "echo",   "print arguments",      cmd_echo },
    { "clear",  "clear the screen",     cmd_clear },
    { "mem",    "memory statistics",    cmd_mem },
    { "uptime", "time since boot",      cmd_uptime },
    { "reboot", "restart the machine",  cmd_reboot },
};
```

Dispatch is a linear search over this table: clear and more than fast enough.

## Parsing

A minimal tokenizer: split the input line on runs of spaces into an `argv`
array (fixed max args), null-terminate each token in place. No quoting, no pipes
in v1: those are stretch goals.

The implementation uses a 128-byte input line and at most 16 arguments.
A full line ignores further insertions until a character is removed.
An empty line immediately produces another prompt.

## Manual acceptance test

Run `make run`, then type the following at successive prompts:

| Input | Expected result |
|-------|-----------------|
| `help` | Lists the built-ins with one-line descriptions. |
| `echo hello world` | Prints `hello world`. |
| `mem` | Prints total/used/free frames and heap bytes. |
| `uptime` | Prints elapsed whole seconds. |
| `irqstats` | Prints each IRQ count since boot. IRQ 0 tracks the timer and IRQ 1 tracks keyboard activity. |
| `does-not-exist` | Prints a friendly unknown-command message and another prompt. |
| Backspace while editing | Removes the previous character without underflowing an empty line. |
| `clear` | Clears VGA and places the next prompt at the top left. |
| `panic` | Prints a vector-0 fault report and halts. |
| `reboot` | Prints `Rebooting...` and resets through the 8042 controller. |

For a headless smoke test, boot with serial redirected to `serial.log` and the
QEMU monitor on standard input, then issue `sendkey` commands for `help` and
`echo hello world`. The milestone verification captured both command outputs,
memory/uptime output, unknown and empty-line recovery, and a successful reset
under `-no-reboot`.

## What to demonstrate (the GIF)

Power on → banner → `help` → `echo hello world` → `mem` → `uptime` → `clear`.
That 10-second clip is the headline of the whole project.

## Stretch goals

- Quoting and simple argument parsing.
- A tiny in-RAM filesystem with `ls`/`cat`.

## Fix a typo in place

Type `echo helo`, press Left, type `l` and press Enter. The result is
`hello`. Enter submits the entire line wherever the cursor is. Use Home
and End to jump between the edges. Backspace removes the character to
the left of the cursor. Delete removes the character to its right.
Movement and deletion stop at the edges of the input.

## Recall a command

Type `echo one`, press Enter, then type `echo two` without submitting.
Up recalls `echo one`. Down restores the unfinished `echo two` and its cursor position. Edit the
line and press Enter when ready. Neither arrow runs a command.

The shell keeps the eight most recent nonblank lines in RAM until reboot.
Consecutive identical lines share a slot. Moving beyond either end leaves
the line in place. Editing a recalled line changes a working copy. Moving
away discards those edits, and submitting saves the new text. Scripted
`shell_execute` calls do not enter history.

## Tab completion

Type `ec` then Tab to complete `echo ` and enter your message. Tab only
completes a unique command name at the end of the line. Empty lines, arguments and ambiguous
prefixes such as `me` stay unchanged. Enter still runs the command.

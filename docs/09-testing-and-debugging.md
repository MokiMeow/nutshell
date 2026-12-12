# 09: Testing & debugging

Kernel bugs don't give you a stack trace by default: the machine just resets.
These are the techniques that make Nutshell debuggable.

## Serial logging is your best friend

The COM1 driver (milestone 0) prints to a port QEMU forwards to your terminal
(`make run` uses `-serial stdio`). Unlike the VGA screen, serial output is easy
to capture, scroll, and grep. **Log liberally to serial**, especially in
interrupt handlers and during bring-up. CI relies on it too
(`.github/workflows/ci.yml` greps the serial log for the boot banner).

COM1 polls for transmit readiness for a bounded number of attempts. When a
byte times out, subsequent bytes each check readiness once until the UART
recovers. VGA output continues in either case. The `serialstats` shell command
reports dropped serial bytes, and `make test-host` checks timeout and recovery
with simulated port I/O. The [Linux 8250 driver](https://raw.githubusercontent.com/torvalds/linux/master/drivers/tty/serial/8250/8250_port.c)
also bounds its transmit-ready wait.

## GDB source-level debugging

QEMU has a built-in GDB stub. Start the kernel halted:

```bash
make debug        # qemu ... -s -S  (stub on :1234, CPU frozen)
```

In another terminal:

```bash
gdb build/kernel.bin
(gdb) target remote :1234
(gdb) break kernel_main
(gdb) continue
(gdb) layout src
```

You can set breakpoints, step C code, and inspect memory and registers.

## The triple-fault trap

If the CPU faults, and while handling that fault it faults again, and again,
it **triple-faults** and resets, which looks like a silent reboot loop. Before
the IDT exists (pre-M3) any CPU exception does this. After M3, install exception
handlers early so a fault *prints* instead of resetting. When you see QEMU
rebooting in a loop, suspect an unhandled exception.

Tip: run QEMU with `-no-reboot -no-shutdown` and `-d int,cpu_reset` to make it
halt on a triple fault and dump the CPU state instead of rebooting:

```bash
qemu-system-x86_64 -cdrom build/nutshell.iso -no-reboot -no-shutdown \
    -d int,cpu_reset -serial stdio
```

## Automated smoke test (CI)

CI boots the ISO headless and checks the serial log for a known marker:

```bash
timeout 20 qemu-system-x86_64 -cdrom build/nutshell.iso \
    -display none -serial file:serial.log -no-reboot || true
grep -q "Nutshell" serial.log
```

As milestones land, extend the marker set: each subsystem's `*_init` can print
a line like `[ok] idt`, and CI can assert they all appear. A QEMU **isa-debug-exit**
device (port `0xF4`) lets a kernel test build exit QEMU with a chosen code: the
basis for pass/fail kernel tests if you want them in milestone 7.

Milestone 7 implements that path. `make test` builds a separate
`build/nutshell-test.iso`, repeats the PMM and heap tests, dispatches a scripted
shell command, and writes guest status zero to `0xF4`. QEMU encodes that as
host status one; `tests/run-selftest.sh` validates and translates it to a
normal successful exit code for CI.

Each test writes its logs under the selected `BUILD` directory.
`make test BUILD=build/isa-baseline` keeps both the serial log and QEMU
diagnostics with that build. The runner reports missing serial markers
and prints QEMU diagnostics on failure.

The test image first runs synthetic Multiboot2 maps, then restores the real
boot map before initializing the heap. These tests cover overlapping reserved
ranges, modules, partial pages, malformed/truncated tags, extensible entries,
allocation exhaustion and invalid frees. The success marker is
`[ok] test-pmm-map`. A failure reports the source line in `src/pmm_test.c`.

Run the same allocator/parser code without GRUB or QEMU:

```bash
make test-host
make test-host BUILD=build/sanitized \
  HOST_CFLAGS="-O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
```

The host build also runs 12,288 single-byte mutations of the tag list inside a
fixed-size envelope. Its non-PIE executable keeps synthetic boot information
below the kernel's one-GiB boundary. It does not dereference allocated physical
frames and does not substitute for a real boot. If your sandbox prevents leak
sanitizer from inspecting processes, use `ASAN_OPTIONS=detect_leaks=0` for that
command; address and undefined-behavior checks remain enabled. The test uses no
dynamic host allocations.

CI runs optimized and sanitized host tests plus real kernel tests with 16, 64,
and 256 MiB of RAM. You can select another QEMU RAM size or binary:

```bash
make test QEMU_MEMORY=16M QEMU=qemu-system-x86_64
```

Normal and test builds track included headers automatically, so a header-only
edit rebuilds affected objects. Compiler warnings fail the build. A self-test
timeout is reported separately from an explicit guest failure; it can mean
either a slow host or a hung guest, and requires inspecting the serial log.

## Interactive input regression

`make test-keymap` also exercises the freestanding editor on the host.
It tests every cursor position for line lengths from 0 through 127, including
insertions into a full buffer, terminator placement and deletions at each edge.

`make test-interactive` boots the normal ISO and sends key events through QEMU's
local monitor. Unlike `shell_execute` unit calls, this exercises the real PS/2
IRQ, scancode decoder, ring buffer and line reader. It checks echo, Shift
symbols, mid-line editing, wrapped lines, history and draft cursor recovery,
backspace editing (including serial erasure), unknown-command recovery,
help/mem/uptime, line overflow and recovery, then the deliberate divide-error
fault report. Assertions match complete output lines, not just input echo.

The Bash runner uses a private FIFO, not a network listener. It preserves
`build/interactive-serial.log` and `build/interactive-monitor.log`, stops QEMU
on exit, and defaults to a 60-second overall timeout. Override
`INTERACTIVE_TIMEOUT` or `INTERACTIVE_KEY_DELAY` on unusually slow hosts. Do not
run multiple copies concurrently because their retained log paths are shared.

The test image also reports `[ok] test-boot-df` after verifying that entry to C
cleared an intentionally set direction flag. This catches an ABI violation that
normal firmware or unoptimized C loops can otherwise hide.

## Common failure modes

| Symptom | Likely cause |
|---------|--------------|
| QEMU reboots in a loop | unhandled CPU exception (triple fault) |
| Boots but blank screen, serial OK | VGA cursor/scroll bug; check `vga.c` |
| Keys do nothing (post-M4) | forgot the PIC EOI, or IRQ1 not unmasked |
| Timer never ticks | PIT not initialised, or IRQ0 masked |
| `grub-mkrescue` fails | missing `xorriso` / `mtools` / `grub-pc-bin` |

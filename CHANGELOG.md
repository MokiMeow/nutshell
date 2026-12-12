# Changelog

All notable changes to Nutshell are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project aims
to follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Edit commands in place with Left, Right, Home, End and Delete. Keep the cursor position when returning to a draft.
- Recall the last eight commands with Up and Down and restore unfinished input.
- Complete unique commands with Tab at the interactive prompt.
- Bound COM1 transmit waits and report dropped bytes with `serialstats`.
- Resize kernel heap allocations with `krealloc` while preserving data on failure.
- Aligned contiguous frame allocation and all-or-nothing range release.
- The `memfrag` shell command reports contiguous free runs and frame ownership.
- The `irqstats` shell command shows delivery counts for all 16 PIC lines.
- A headless `make test-interactive` runner that drives real PS/2 input through
  echo, Shift symbols, editing, command recovery, overflow and panic diagnostics.
- A boot ABI regression that deliberately sets the direction flag before entry
  normalization and verifies it is clear when C code starts.
- Synthetic Multiboot2 memory-map regressions in the QEMU test kernel and a
  GCC-only `make test-host` target, including 12,288 tag-byte mutations and
  address/undefined-behavior sanitizer CI coverage.
- QEMU allocator tests at 16, 64 and 256 MiB of RAM, with retained serial logs.
- Support Caps Lock for alphabetic PS/2 input, including correct interaction
  with either Shift key; release events do not toggle the state.
- Separate pure keymap decoding from the keyboard ISR and add a host-executable
  regression suite (`make test-keymap`) requiring no QEMU.

### Changed
- Skip fully occupied bitmap words in physical frame searches and preserve first-fit order.
- Expanded the README with explicit host requirements and current kernel
  limitations, and standardized first-party Markdown punctuation.

### Fixed
- Handle and report spurious PIC IRQ 7 and IRQ 15 without invoking device callbacks.
- Explicitly target the baseline x86-64 ISA instead of inheriting a newer host
  compiler default. This prevents pre-IDT faults on generic QEMU CPUs when
  building with Ubuntu 26.04's x86-64-v3 toolchain.
- Clear the unspecified bootloader direction flag before calling C, and erase
  deleted characters on serial terminals as well as VGA during line editing.
- Physical allocation preserves boot modules and every reserved overlap,
  validates complete boot tag chains before use, and fails closed on invalid
  initialization. Extensible memory-map versions and ignored reserved fields
  remain compatible with the Multiboot2 specification.
- Header changes rebuild both normal and test objects; C warnings now fail the
  build, and the self-test runner respects the selected QEMU binary/RAM size.
- Timeout diagnostics no longer imply that a potentially hung guest is healthy.
- Self-test harness: raised the QEMU timeout from 25s to 60s (and the CI
  smoke-boot from 20s to 60s) so slow cold/emulated runners without KVM are not
  mistaken for failures, and reported an infrastructure timeout (exit 2)
  separately from a guest test failure (exit 1).

## [1.0.0]: 2026-07-23

### Added
- Milestone 7: a separate isa-debug-exit kernel test image, full serial-marker
  CI assertions, scripted shell coverage, and real QEMU GIF/screenshot proof.
- Milestone 6: an interactive `nutshell> ` REPL with line editing, tokenized
  command dispatch, and `help`, `echo`, `clear`, `mem`, `uptime`, `reboot`, and
  `panic` built-ins.
- Milestone 5: multiboot memory-map parsing, a bitmap physical-frame allocator,
  and a PMM-backed 64 KiB first-fit heap with block splitting and coalescing.
- Milestone 4: an IRQ1 PS/2 keyboard driver with scancode-set-1 decoding,
  Shift handling, and a fixed-size input ring buffer.
- Milestone 3: a 256-entry IDT, uniform exception/IRQ assembly stubs, fault
  reports, remapped 8259 PIC handling, and a 100 Hz PIT tick counter.
- Milestone 2: a runtime 64-bit GDT, kernel code/data descriptors, and a loaded
  TSS with dedicated ring-0 and double-fault stacks.
- Milestone 1: freestanding memory and string helpers, integer formatting, and
  `kprintf` output mirrored to VGA text mode and COM1 serial.
- Milestone 0: bootable skeleton: multiboot2 header, 32→64-bit long-mode
  bring-up (paging, PAE, EFER.LME, 64-bit GDT), minimal VGA text driver and
  COM1 serial driver, and a `kernel_main` banner.
- Build system: `Makefile` (`make`/`iso`/`run`/`debug`/`clean`), `linker.ld`,
  GRUB config, and a WSL2 toolchain setup script.
- GitHub Actions CI that builds the ISO and smoke-boots it in QEMU, verifying
  the boot banner over serial.
- Documentation set under `docs/` and the `AGENTS.md` operating manual.

## [0.1.0]: milestone 0
- First bootable version: reaches 64-bit long mode and prints a banner.

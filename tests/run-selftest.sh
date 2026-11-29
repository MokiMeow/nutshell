#!/usr/bin/env bash
set -euo pipefail

iso=${1:-build/nutshell-test.iso}
build_dir=${2:-build}
log=$build_dir/selftest-serial.log
qemu_log=$build_dir/selftest-qemu.log
# Allow slow cold runs under TCG. Override with SELFTEST_TIMEOUT as needed.
timeout_seconds=${SELFTEST_TIMEOUT:-60}

mkdir -p -- "$build_dir"
rm -f -- "$log" "$qemu_log"
: >"$log"
status=0
timeout --kill-after=5s "$timeout_seconds" "${QEMU:-qemu-system-x86_64}" \
    -m "${QEMU_MEMORY:-128M}" \
    -cdrom "$iso" \
    -display none \
    -serial "file:$log" \
    -device isa-debug-exit,iobase=0xf4,iosize=0x04 \
    -no-reboot >"$qemu_log" 2>&1 || status=$?

echo "----- selftest serial -----"
cat -- "$log"

# GNU timeout returns 124 after a time limit and 137 after a SIGKILL.
if [[ $status -eq 124 ]]; then
    cat -- "$qemu_log" >&2
    echo "TIMEOUT: self-test exceeded ${timeout_seconds}s before QEMU exited" >&2
    echo "         Check the serial log: the guest may have hung or the runner may be slow." >&2
    exit 2
fi
if [[ $status -eq 137 ]]; then
    cat -- "$qemu_log" >&2
    echo "FAIL: QEMU was killed, possibly after the ${timeout_seconds}s time limit" >&2
    exit 2
fi

# isa-debug-exit encodes a guest value as (value << 1) | 1. The guest writes
# zero for success, so QEMU returns one. Require serial evidence as well.
if [[ $status -ne 1 ]]; then
    cat -- "$qemu_log" >&2
    echo "FAIL: unexpected QEMU self-test exit status: $status" >&2
    exit 1
fi

for marker in "[ok] test-boot-df" "[ok] test-pmm-map" "[ok] test-pmm" \
    "[ok] test-heap" "scripted-shell-ok" "[ok] test-shell" "[ok] kernel-selftest"; do
    if ! grep -Fq -- "$marker" "$log"; then
        cat -- "$qemu_log" >&2
        printf 'FAIL: missing guest serial marker: %s\n' "$marker" >&2
        exit 1
    fi
done

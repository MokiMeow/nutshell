#!/bin/sh
# A failed packager must leave either the previous complete ISO or no ISO.
set -eu

work=$(mktemp -d ./iso-package-test.XXXXXX)
good=$work/rebuilt.iso
fresh=$work/fresh.iso
staging=$work/staging
trap 'rm -f -- "$good" "$fresh"; rmdir -- "$staging" "$work"' EXIT
mkdir -- "$staging"
printf 'previous complete image\n' >"$good"
unset SOURCE_DATE_EPOCH

for output in "$good" "$fresh"; do
    status=0
    sh scripts/package-iso.sh "$output" "$staging" sh -c '
        test "$1" = -o
        printf "partial image\n" >"$2"
        exit 7
    ' test-packager || status=$?
    test "$status" -eq 7
done
if [ "$(cat -- "$good")" != 'previous complete image' ] || [ -e "$fresh" ]; then
    echo '[FAIL] failed packager changed the ISO output' >&2
    exit 1
fi

SOURCE_DATE_EPOCH=1700000000 sh scripts/package-iso.sh "$good" "$staging" sh -c '
    test "$1" = -o && test "$4" = --modification-date=2023111422132000 || exit 1
    printf "new complete image\n" >"$2"
' test-packager
test "$(cat -- "$good")" = 'new complete image'
printf '[ok] ISO packaging preserves the previous output on failure\n'

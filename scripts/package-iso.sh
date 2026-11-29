#!/bin/sh
set -eu

output=$1
staging=$2
shift 2

if [ "${SOURCE_DATE_EPOCH+x}" != x ]; then
    exec "$@" -o "$output" "$staging"
fi

case "$SOURCE_DATE_EPOCH" in
    ''|*[!0-9]*)
        echo 'SOURCE_DATE_EPOCH must be a nonnegative integer' >&2
        exit 2
        ;;
esac

export LC_ALL=C TZ=UTC
if ! timestamp=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y%m%d%H%M%S) || [ "${#timestamp}" -ne 14 ]; then
    echo 'SOURCE_DATE_EPOCH is outside the supported ISO date range' >&2
    exit 2
fi

# GRUB may set its own volume date before forwarding these xorriso options.
exec "$@" -o "$output" "$staging" \
    "--modification-date=${timestamp}00" --set_all_file_dates "${timestamp}00"

#!/usr/bin/env bash

set -euo pipefail

log="$1"
elf="$2"
nm_tool="$3"
clean_log="$(mktemp)"
trap 'rm -f "$clean_log"' EXIT

tr -d '\r' < "$log" > "$clean_log"
grep -Fqx 'TEST PASS arm64_backtrace' "$clean_log"
! grep -Fq 'CHECK FAIL' "$clean_log"

"$nm_tool" "$elf" | grep -qE ' T (dump_stack|backtrace_from_context)$'

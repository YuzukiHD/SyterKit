#!/usr/bin/env bash

set -euo pipefail

log="$1"
elf="$2"
nm_tool="$3"
objdump_tool="$4"
clean_log="$(mktemp)"
disassembly="$(mktemp)"
trap 'rm -f "$clean_log" "$disassembly"' EXIT

tr -d '\r' < "$log" > "$clean_log"
grep -Fqx 'TEST PASS arm64_startup' "$clean_log"
! grep -Fq 'CHECK FAIL' "$clean_log"

symbol_value() {
	"$nm_tool" -n "$elf" | awk -v symbol="$1" \
		'$3 == symbol { print "0x" $1; exit }'
}

require_symbol() {
	local value
	value="$(symbol_value "$1")"
	[[ -n "$value" ]] || {
		echo "test: missing ELF symbol $1" >&2
		exit 1
	}
	printf '%s' "$value"
}

spl_start=$(( $(require_symbol __spl_start) ))
entry=$(( $(require_symbol _start) ))
(( entry == spl_start + 0x80 ))

vectors=$(( $(require_symbol arm64_vectors) ))
(( vectors % 2048 == 0 ))

stack_start=$(( $(require_symbol __stack_srv_start) ))
stack_end=$(( $(require_symbol __stack_srv_end) ))
(( stack_end - stack_start == 0x4000 ))
(( stack_end % 16 == 0 ))

"$objdump_tool" -d "$elf" > "$disassembly"
grep -Fq 'wfi' "$disassembly"

# Radxa Cubie A7A2

The Radxa Cubie A7A2 is an Allwinner A735 (sun60iw3, silicon `sun60iw3p1`) board.
Unlike the A733-based Radxa Cubie A7A, the A735 Boot ROM enters the first-stage
image in AArch64, so this target is SyterKit's first ARM64 board and uses the
`arch/arm64` firmware entry.

## Supported configuration

| Configuration | Application | Output |
| --- | --- | --- |
| `radxa-cubie-a7a2_sram_defconfig` | `hello_world` | SRAM FEL and boot-media images |

Build it with an AArch64 bare-metal toolchain (or a distro cross compiler).
The default prefix is `aarch64-linux-gnu-`; pass `CROSS_COMPILE` for a
different toolchain:

```sh
make radxa-cubie-a7a2_sram_defconfig
make -j$(nproc)
# or: make CROSS_COMPILE=aarch64-none-elf- -j$(nproc)
```

The SRAM image is linked at `0x43000`, matching the A735 Boot ROM entry point.
The FEL image is linked at `0x44c00`, matching the vendor FES entry point.

## Hardware notes

- Debug console: UART0, 115200 8N1, PB9 (TX) and PB10 (RX).
- Storage: SD/eMMC on SMHC0 and UFS on the Sunxi UFS host. The devicetree
  describes both controllers, but only UART, SID and the pin controller are
  used by the SRAM application.
- Exceptions: the AArch64 vector table saves the complete register frame and
  dispatches synchronous exceptions, IRQ, FIQ and SError to weak handlers.
  `CONFIG_BACKTRACE_MIN` enables frame-pointer call traces from faults and
  from `dump_stack()`.
- Interrupts: no GIC driver is provided yet. The vendor SPL does not
  initialize the GIC-600, so the board keeps IRQs masked by default.
- DRAM initialization is not yet wired into this target. The vendor A735 DRAM
  library is AArch64 and can be linked later together with the board-specific
  DRAM parameter table; the A733 parameter set is not compatible.

## Tests

The AArch64 QEMU cases under `test/cases/` cover the shared startup path,
exception entry/return, frame-pointer backtrace, and the log formatter:

```sh
make -C test startup_arm64_qemu exception_arm64_qemu \
	backtrace_arm64_qemu format_arm64_qemu
```

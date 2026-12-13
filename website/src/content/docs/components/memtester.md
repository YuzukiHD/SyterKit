---
title: Memtester Memory Test
description: Bare-metal DRAM stress-testing architecture, 16 test patterns, and API reference for memtester 4.6.0 in SyterKit
---

`components/memtester/` ports **memtester 4.6.0** to SyterKit's bare-metal environment. It removes POSIX `mmap`/`mlock` dependencies, provides minimal compatibility headers in `components/memtester/shim/`, and accepts a physical memory base address and byte length directly from the application to verify DRAM calibration, timing margins, and stability on new boards.

## Workflow & Memory Partitioning

```mermaid
flowchart TB
    CALL["memtester_run(base, bytes, loops)"] --> SPLIT["Split test region in half<br/>bufa = base<br/>bufb = base + bytes / 2"]
    SPLIT --> STUCK["1. test_stuck_address(bufa, total_words)<br/>Address-line stuck & decode integrity test"]
    STUCK --> LOOP["2. Run 15 data pattern comparison tests sequentially<br/>(tests[0..14])"]
    LOOP --> CMP["Write identical patterns or computed values to bufa / bufb<br/>Compare word-by-word and record duration (time_ms)"]
    CMP --> FILL["memset(base, 0xFF, bytes) after each test"]
    FILL --> RET["Return exit_code<br/>0=Pass | 0x02=Address-line failure | 0x04=Data test failure"]
```

## Built-in 16 Memory Tests

1. **Stuck Address**: Detects shorted/open address lines and chip-select faults.
2. **Random Value**: Full random word comparison driven by a built-in `xorshift32` PRNG.
3. **Compare XOR / SUB / MUL / DIV / OR / AND** (6 tests): Dual-buffer consistency checks after arithmetic and bitwise operations.
4. **Sequential Increment**: Sequential incrementing pattern verification.
5. **Solid Bits**: Alternating all-0 / all-1 flips to expose power droop and refresh issues.
6. **Block Sequential**: Block-level sequential value check.
7. **Checkerboard**: `0x55555555` / `0xAAAAAAAA` checkerboard interference test.
8. **Bit Spread**: Bit-spread crosstalk check.
9. **Bit Flip**: Repeated single-bit toggle stress test.
10. **Walking Ones / Walking Zeroes** (2 tests): Walking-1 and walking-0 bit-line coupling checks.

## Kconfig Option

```ini
CONFIG_COMPONENT_MEMTESTER=y
```

## API Reference

```c
/**
 * @brief Run memtester 4.6.0 test loops over a memory region
 * @param base  Start address of the region to test (typically DRAM, avoiding firmware memory)
 * @param bytes Total size in bytes (internally split equally into bufa and bufb)
 * @param loops Number of iterations; pass 0 for infinite stress testing
 * @return 0 if all tests pass; otherwise a failure bitmask:
 *         EXIT_FAIL_ADDRESSLINES (0x02) | EXIT_FAIL_OTHERTEST (0x04)
 */
int memtester_run(void *base, size_t bytes, unsigned int loops);
```

## Usage Example

```c
extern int memtester_run(void *base, size_t bytes, unsigned int loops);

int run_dram_stress(void)
{
    /* Run 3 full stress-test passes on 16 MiB of DRAM starting at 0x42000000 */
    int ret = memtester_run((void *)0x42000000, 16 * 1024 * 1024, 3);
    if (ret != 0)
        pr_err("DRAM test failed with code 0x%x\n", ret);
    return ret;
}
```

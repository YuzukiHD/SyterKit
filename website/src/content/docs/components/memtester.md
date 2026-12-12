---
title: Memtester 内存测试组件
description: memtester 4.6.0 在 SyterKit 中的裸机 DRAM 压力测试架构、16 项检测算法与 API 详解
---

`components/memtester/` 将经典的 **memtester 4.6.0** 完整移植到了 SyterKit 裸机环境。它移除了 POSIX `mmap`/`mlock` 依赖，通过 `components/memtester/shim/` 提供精简头适配，由应用程序直接传入待测物理内存基址与长度，用于验证新板卡 DRAM 参数校准、时序裕量与稳定性。

## 工作原理与内存划分

```mermaid
flowchart TB
    CALL["memtester_run(base, bytes, loops)"] --> SPLIT["将测试区平分为两半<br/>bufa = base<br/>bufb = base + bytes / 2"]
    SPLIT --> STUCK["1. test_stuck_address(bufa, total_words)<br/>地址线粘连与解码完整性测试"]
    STUCK --> LOOP["2. 依次执行 15 项数据模式对比测试<br/>(tests[0..14])"]
    LOOP --> CMP["向 bufa / bufb 写入相同模式或运算结果<br/>逐字比对并记录耗时 (time_ms)"]
    CMP --> FILL["每项测试后 memset(base, 0xFF, bytes)"]
    FILL --> RET["返回 exit_code<br/>0=全部通过 | 0x02=地址线故障 | 0x04=数据测试故障"]
```

## 内置 16 项内存检测清单

1. **Stuck Address**：检测地址总线短路、开路或片选异常。
2. **Random Value**：基于内置 `xorshift32` PRNG 的全随机字比对。
3. **Compare XOR / SUB / MUL / DIV / OR / AND**（6 项）：算术与位逻辑变换后的双区一致性校验。
4. **Sequential Increment**：顺序递增序列检测。
5. **Solid Bits**：全 0 / 全 1 翻转测试，暴露电源塌陷与刷新问题。
6. **Block Sequential**：块级顺序值检测。
7. **Checkerboard**：`0x55555555` / `0xAAAAAAAA` 棋盘格干扰检测。
8. **Bit Spread**：位扩散串扰检测。
9. **Bit Flip**：单比特反复翻转压力测试。
10. **Walking Ones / Walking Zeroes**（2 项）：游走 1 与游走 0 位线耦合检测。

## Kconfig 配置

```ini
CONFIG_COMPONENT_MEMTESTER=y
```

## API 参考

```c
/**
 * @brief 对指定内存区域执行 memtester 4.6.0 完整测试循环
 * @param base  待测内存起始地址（通常为 DRAM 区域，需避开固件自身占用空间）
 * @param bytes 待测总字节数（内部平分为 bufa 与 bufb 两半）
 * @param loops 循环轮数；传入 0 表示无限循环压力测试
 * @return 0 表示全部通过；非 0 为故障位掩码：
 *         EXIT_FAIL_ADDRESSLINES (0x02) | EXIT_FAIL_OTHERTEST (0x04)
 */
int memtester_run(void *base, size_t bytes, unsigned int loops);
```

## 使用示例

```c
extern int memtester_run(void *base, size_t bytes, unsigned int loops);

int run_dram_stress(void)
{
    /* 对 0x42000000 起的 16 MiB DRAM 执行 3 轮全量压力测试 */
    int ret = memtester_run((void *)0x42000000, 16 * 1024 * 1024, 3);
    if (ret != 0)
        pr_err("DRAM test failed with code 0x%x
", ret);
    return ret;
}
```

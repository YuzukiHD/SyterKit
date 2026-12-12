---
title: PWM 脉宽调制驱动
description: 全志多通道 PWM 控制器时钟源分频、占空比/周期/极性配置与背光/蜂鸣器应用 API
---

`drivers/pwm/pwm.c` 实现了全志多通道 PWM 控制器驱动，支持独立周期（ns）、占空比（ns）、极性翻转以及通道动态启停，常用于 LCD 屏幕背光亮度调节（对接 `drivers/display/backlight`）与风扇/电机控制。

## 通道配置流程

```mermaid
flowchart LR
    DT["pwm-dt.h 读取 sunxi_pwm_t<br/>allwinner,sunxi-pwm"] --> INIT["sunxi_pwm_init(&pwm)<br/>使能时钟/复位并初始化通道"]
    INIT --> CFG["sunxi_pwm_set_config(&pwm, ch, &cfg)<br/>计算预分频与 period/duty 寄存器并输出波形"]
    CFG --> REL["sunxi_pwm_release(&pwm, ch)<br/>关闭指定通道输出"]
    REL --> DEINIT["sunxi_pwm_deinit(&pwm)<br/>关闭控制器"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_PWM`
- **DTS 绑定**：`dts/bindings/pwm/allwinner,sunxi-pwm.yaml`（`compatible = "allwinner,sunxi-pwm"`）
- **DT 读取器**：`dts/include/dt-compatible/pwm-dt.h`

## 核心 API 参考 (`include/drivers/pwm/pwm.h`)

| 函数签名 | 说明 |
| --- | --- |
| `void sunxi_pwm_init(sunxi_pwm_t *pwm)` | 初始化 PWM 控制器时钟、复位与引脚复用 |
| `void sunxi_pwm_deinit(sunxi_pwm_t *pwm)` | 关闭 PWM 控制器并复位 |
| `int sunxi_pwm_set_config(sunxi_pwm_t *pwm, int channel, sunxi_pwm_config_t *config)` | 配置指定通道的周期、占空比、极性与模式并启动输出 |
| `int sunxi_pwm_release(sunxi_pwm_t *pwm, int channel)` | 停止并释放指定 PWM 通道 |

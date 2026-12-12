---
title: PCIe 控制器驱动 (RC / EP / PHY)
description: 全志 PCIe (DesignWare Core) Root Complex、Endpoint、SerDes PHY、iATU 地址映射与链路训练完整架构与 API
---

`drivers/pcie/` 实现了模块化的 PCIe 驱动栈（面向 `sun55iw6` 等带 PCIe 接口的全志 SoC），清晰解耦为 **Core 核心层**、**PHY 物理层**、**Controller 控制器层（DBI/APP/iATU/LTSSM）**、**RC（Root Complex）层** 与 **EP（Endpoint）层**。

## 模块分层架构图

```mermaid
flowchart TB
    APP["应用层 (RC 枚举 / EP 设备仿真)"] --> CORE["pcie-core.c<br/>pcie_init() / pcie_init_dt() / pcie_wait_for_link()"]
    CORE --> RC["pcie-rc (Root Complex)<br/>CONFIG_DRIVER_PCIE_RC<br/>配置空间访问 / 枚举"]
    CORE --> EP["pcie-ep (Endpoint)<br/>CONFIG_DRIVER_PCIE_EP<br/>BAR 配置 / Header 初始化"]
    RC --> CTRL["pcie-controller (DWC)<br/>DBI / APP / iATU Outbound & Inbound / LTSSM"]
    EP --> CTRL
    CORE --> PHY["pcie-phy (SerDes / Combo PHY)<br/>参考时钟 / Lane 复位 / 链路速率"]
```

## 链路建立流程 (LTSSM)

```mermaid
flowchart LR
    A["pcie_platform_power_on()<br/>上电与参考时钟使能"] --> B["pcie_phy_init()<br/>初始化高速 SerDes PHY"]
    B --> C["pcie_controller_set_mode(RC/EP)<br/>配置工作模式与 BAR/iATU"]
    C --> D["pcie_controller_ltssm(ctrl, true)<br/>启动硬件链路训练状态机"]
    D --> E["pcie_wait_for_link(pcie, timeout_us)<br/>等待 Link Up (Gen1/Gen2/Gen3)"]
    E --> F["RC 扫描总线配置空间 /<br/>EP 响应主机 BAR 访问"]
```

## Kconfig 与 DTS 绑定

- **Kconfig**：`CONFIG_DRIVER_PCIE`、`CONFIG_DRIVER_PCIE_RC`、`CONFIG_DRIVER_PCIE_EP`
- **DTS 绑定**：`dts/bindings/pcie/allwinner,sun55iw6-pcie.yaml`（`allwinner,sun55iw6-pcie-rc` / `allwinner,sun55iw6-pcie-ep`）
- **DT 读取器**：`dts/include/dt-compatible/pcie-dt.h`

## 核心 API 参考 (`include/drivers/pcie/`)

| 函数签名 | 说明 |
| --- | --- |
| `void pcie_config_sun55iw6(struct pcie_config *config, enum pcie_mode mode)` | 填充 `sun55iw6` 平台默认 RC/EP 配置参数 |
| `int pcie_platform_power_on(const struct pcie_config *config)` | 使能 PCIe 域电源、时钟与复位 |
| `int pcie_init(struct pcie *pcie, const struct pcie_config *config)` | 按配置结构体初始化整套 PCIe 栈 |
| `int pcie_init_dt(struct pcie *pcie, int node)` | 从编译期设备树节点直接初始化 PCIe |
| `int pcie_wait_for_link(struct pcie *pcie, uint32_t timeout_us)` | 阻塞等待物理链路训练进入 Link Up 状态 |
| `void pcie_exit(struct pcie *pcie)` | 关闭链路并释放控制器/PHY |
| `int pcie_controller_dbi_read / write(...)` | 读写 DWC 内部 DBI 寄存器空间 |
| `int pcie_controller_app_read / write(...)` | 读写全志平台 APP 包装层寄存器 |
| `int pcie_controller_set_ep_bar(...)` | 为 Endpoint 模式配置 BAR 空间大小与 32/64 位属性 |
| `int pcie_controller_change_speed(struct pcie_controller *ctrl, uint8_t link_gen)` | 切换目标链路速率世代（Gen1/2/3） |
| `int pcie_controller_ltssm(struct pcie_controller *ctrl, bool enable)` / `bool pcie_controller_link_up(...)` | 启停 LTSSM 并查询物理链路状态 |

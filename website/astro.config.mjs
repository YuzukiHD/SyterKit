import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';
import remarkBaseLinks from './src/plugins/remark-base-links.mjs';
import remarkMermaid from './src/plugins/remark-mermaid.mjs';

const base = '/SyterKit';

export default defineConfig({
  site: 'https://yuzukihd.github.io',
  base,
  markdown: {
    remarkPlugins: [remarkMermaid, [remarkBaseLinks, base]],
  },
  integrations: [
    starlight({
      title: 'SyterKit 文档',
      description: '全志 SoC 裸机固件框架与引导加载程序工具集完整中文技术文档',
      defaultLocale: 'root',
      locales: {
        root: {
          label: '简体中文',
          lang: 'zh-CN',
        },
      },
      logo: {
        src: './src/assets/logo.png',
        alt: 'SyterKit Logo',
      },
      favicon: '/favicon.png',
      social: {
        github: 'https://github.com/YuzukiHD/SyterKit',
      },
      customCss: ['./src/styles/custom.css'],
      components: {
        Footer: './src/components/CustomFooter.astro',
      },
      sidebar: [
        {
          label: '入门指南',
          items: [
            { label: '项目概述', link: '/getting-started/overview/' },
            { label: '环境搭建与编译', link: '/getting-started/build/' },
            { label: '镜像烧录与启动', link: '/getting-started/flashing/' },
            { label: '开发板与 SoC 支持', link: '/getting-started/boards/' },
          ],
        },
        {
          label: '系统架构',
          items: [
            { label: '总体架构与启动流程', link: '/architecture/overview/' },
            { label: '构建系统 (Make & Kconfig)', link: '/architecture/build-system/' },
            { label: '驱动模型 (Driver Model)', link: '/architecture/driver-model/' },
            { label: '编译期设备树 (dt2c)', link: '/architecture/devicetree/' },
            { label: 'CPU 架构层 (ARM & RISC-V)', link: '/architecture/arch/' },
            { label: '核心子系统 (Core & Lib)', link: '/architecture/core-and-lib/' },
            { label: 'eFEX 运行时参数区', link: '/architecture/efex-param/' },
            { label: '裸机 Rust FFI', link: '/architecture/rust-ffi/' },
          ],
        },
        {
          label: '组件文档 (Components)',
          items: [
            { label: '组件总览', link: '/components/' },
            { label: 'CoreMark 性能基准组件', link: '/components/coremark/' },
            { label: 'Memtester 内存测试组件', link: '/components/memtester/' },
            { label: 'CLI 交互式 Shell 组件', link: '/components/cli/' },
            { label: '日志与格式化组件 (Log)', link: '/components/log/' },
            { label: '异常调用栈回溯 (Backtrace)', link: '/components/backtrace/' },
            { label: '内核镜像加载器 (Image Loader)', link: '/components/image-loader/' },
            { label: '虚拟文本终端 (VT)', link: '/components/vt/' },
            { label: '基础库 (ELF / FatFS / FDT / Malloc)', link: '/components/lib/' },
          ],
        },
        {
          label: '驱动文档 (Drivers)',
          items: [
            { label: '驱动总览与通用接口', link: '/drivers/' },
            { label: 'CLK 时钟与复位驱动', link: '/drivers/clk/' },
            { label: 'Display 显示子系统驱动', link: '/drivers/display/' },
            { label: 'DMA 直接内存访问驱动', link: '/drivers/dma/' },
            { label: 'DRAM 内存控制器驱动', link: '/drivers/dram/' },
            { label: 'GPIO / Pinctrl 引脚驱动', link: '/drivers/gpio/' },
            { label: 'I2C / TWI 总线驱动', link: '/drivers/i2c/' },
            { label: 'INTC 中断控制器 (GIC/PLIC/CLIC)', link: '/drivers/intc/' },
            { label: 'MMC / SD / SDHCI 存储驱动', link: '/drivers/mmc/' },
            { label: 'MTD 闪存驱动 (SPI-NOR/NAND)', link: '/drivers/mtd/' },
            { label: 'PCIe 控制器驱动 (RC/EP/PHY)', link: '/drivers/pcie/' },
            { label: 'PMU 电源管理驱动 (AXP 系列)', link: '/drivers/pmu/' },
            { label: 'PSRAM 伪静态内存驱动', link: '/drivers/psram/' },
            { label: 'PWM 脉宽调制驱动', link: '/drivers/pwm/' },
            { label: 'RemoteProc 异构多核驱动', link: '/drivers/remoteproc/' },
            { label: 'RTC 实时时钟与启动模式驱动', link: '/drivers/rtc/' },
            { label: 'Serial / UART 串口驱动', link: '/drivers/serial/' },
            { label: 'SID 安全 ID / eFuse 驱动', link: '/drivers/sid/' },
            { label: 'SoC 平台识别驱动', link: '/drivers/soc/' },
            { label: 'SPI 总线控制器驱动', link: '/drivers/spi/' },
            { label: 'SPIF 专用闪存控制器驱动', link: '/drivers/spif/' },
            { label: 'UFS / SCSI 高速存储驱动', link: '/drivers/ufs/' },
            { label: 'USB 设备与 FEL 协议驱动', link: '/drivers/usb/' },
          ],
        },
      ],
    }),
  ],
});

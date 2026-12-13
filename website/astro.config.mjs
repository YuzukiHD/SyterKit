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
      title: {
        en: 'SyterKit Docs',
        'zh-CN': 'SyterKit 文档',
      },
      description: 'Lightweight static bare-metal firmware framework and bootloader toolkit',
      defaultLocale: 'root',
      locales: {
        root: {
          label: 'English',
          lang: 'en',
        },
        'zh-cn': {
          label: '简体中文',
          lang: 'zh-CN',
        },
      },
      logo: {
        light: './src/assets/logo-light.png',
        dark: './src/assets/logo-dark.png',
        alt: 'SyterKit Logo',
        replacesTitle: true,
      },
      favicon: '/favicon.svg',
      head: [
        {
          tag: 'link',
          attrs: { rel: 'icon', type: 'image/png', sizes: '256x256', href: `${base}/favicon.png` },
        },
        {
          tag: 'link',
          attrs: { rel: 'apple-touch-icon', sizes: '256x256', href: `${base}/favicon.png` },
        },
      ],
      social: {
        github: 'https://github.com/YuzukiHD/SyterKit',
      },
      customCss: ['./src/styles/custom.css'],
      components: {
        Footer: './src/components/CustomFooter.astro',
      },
      sidebar: [
        {
          label: 'Getting Started',
          translations: { 'zh-CN': '入门指南' },
          items: [
            { label: 'Overview', translations: { 'zh-CN': '项目概述' }, link: '/getting-started/overview/' },
            { label: 'Environment & Build', translations: { 'zh-CN': '环境搭建与编译' }, link: '/getting-started/build/' },
            { label: 'Flashing & Booting', translations: { 'zh-CN': '镜像烧录与启动' }, link: '/getting-started/flashing/' },
            { label: 'Supported Boards & SoCs', translations: { 'zh-CN': '开发板与 SoC 支持' }, link: '/getting-started/boards/' },
          ],
        },
        {
          label: 'Architecture',
          translations: { 'zh-CN': '系统架构' },
          items: [
            { label: 'Overview & Boot Flow', translations: { 'zh-CN': '总体架构与启动流程' }, link: '/architecture/overview/' },
            { label: 'Build System (Make & Kconfig)', translations: { 'zh-CN': '构建系统 (Make & Kconfig)' }, link: '/architecture/build-system/' },
            { label: 'Driver Model', translations: { 'zh-CN': '驱动模型 (Driver Model)' }, link: '/architecture/driver-model/' },
            { label: 'Compile-Time Device Tree (dt2c)', translations: { 'zh-CN': '编译期设备树 (dt2c)' }, link: '/architecture/devicetree/' },
            { label: 'CPU Architectures (ARM & RISC-V)', translations: { 'zh-CN': 'CPU 架构层 (ARM & RISC-V)' }, link: '/architecture/arch/' },
            { label: 'Core & Libraries', translations: { 'zh-CN': '核心子系统 (Core & Lib)' }, link: '/architecture/core-and-lib/' },
            { label: 'eFEX Runtime Parameters', translations: { 'zh-CN': 'eFEX 运行时参数区' }, link: '/architecture/efex-param/' },
            { label: 'Bare-Metal Rust FFI', translations: { 'zh-CN': '裸机 Rust FFI' }, link: '/architecture/rust-ffi/' },
          ],
        },
        {
          label: 'Components',
          translations: { 'zh-CN': '组件文档' },
          items: [
            { label: 'Components Overview', translations: { 'zh-CN': '组件总览' }, link: '/components/' },
            { label: 'CoreMark Benchmark', translations: { 'zh-CN': 'CoreMark 性能基准组件' }, link: '/components/coremark/' },
            { label: 'Memtester', translations: { 'zh-CN': 'Memtester 内存测试组件' }, link: '/components/memtester/' },
            { label: 'Interactive CLI Shell', translations: { 'zh-CN': 'CLI 交互式 Shell 组件' }, link: '/components/cli/' },
            { label: 'Logging (Log)', translations: { 'zh-CN': '日志与格式化组件 (Log)' }, link: '/components/log/' },
            { label: 'Exception Backtrace', translations: { 'zh-CN': '异常调用栈回溯 (Backtrace)' }, link: '/components/backtrace/' },
            { label: 'Image Loader', translations: { 'zh-CN': '内核镜像加载器 (Image Loader)' }, link: '/components/image-loader/' },
            { label: 'Virtual Terminal (VT)', translations: { 'zh-CN': '虚拟文本终端 (VT)' }, link: '/components/vt/' },
            { label: 'Base Libraries (ELF / FatFS / FDT / Malloc)', translations: { 'zh-CN': '基础库 (ELF / FatFS / FDT / Malloc)' }, link: '/components/lib/' },
          ],
        },
        {
          label: 'Drivers Reference',
          translations: { 'zh-CN': '驱动接口文档' },
          items: [
            { label: 'Drivers Overview', translations: { 'zh-CN': '驱动总览与通用接口' }, link: '/drivers/' },
            { label: 'CLK (Clock & Reset)', translations: { 'zh-CN': 'CLK 时钟与复位驱动' }, link: '/drivers/clk/' },
            { label: 'Display & Adding a Panel', translations: { 'zh-CN': 'Display 显示驱动与新增屏幕' }, link: '/drivers/display/' },
            { label: 'DMA Controller', translations: { 'zh-CN': 'DMA 直接内存访问驱动' }, link: '/drivers/dma/' },
            { label: 'DRAM Controller', translations: { 'zh-CN': 'DRAM 内存控制器驱动' }, link: '/drivers/dram/' },
            { label: 'GPIO & Pinctrl', translations: { 'zh-CN': 'GPIO / Pinctrl 引脚驱动' }, link: '/drivers/gpio/' },
            { label: 'I2C / TWI Bus', translations: { 'zh-CN': 'I2C / TWI 总线驱动' }, link: '/drivers/i2c/' },
            { label: 'INTC (GIC / PLIC / CLIC)', translations: { 'zh-CN': 'INTC 中断控制器 (GIC/PLIC/CLIC)' }, link: '/drivers/intc/' },
            { label: 'MMC / SD / SDHCI', translations: { 'zh-CN': 'MMC / SD / SDHCI 存储驱动' }, link: '/drivers/mmc/' },
            { label: 'MTD Flash (SPI-NOR / NAND)', translations: { 'zh-CN': 'MTD 闪存驱动 (SPI-NOR/NAND)' }, link: '/drivers/mtd/' },
            { label: 'PCIe (RC / EP / PHY)', translations: { 'zh-CN': 'PCIe 控制器驱动 (RC/EP/PHY)' }, link: '/drivers/pcie/' },
            { label: 'PMU (AXP Series)', translations: { 'zh-CN': 'PMU 电源管理驱动 (AXP 系列)' }, link: '/drivers/pmu/' },
            { label: 'PSRAM Controller', translations: { 'zh-CN': 'PSRAM 伪静态内存驱动' }, link: '/drivers/psram/' },
            { label: 'PWM Controller', translations: { 'zh-CN': 'PWM 脉宽调制驱动' }, link: '/drivers/pwm/' },
            { label: 'RemoteProc (Coprocessors)', translations: { 'zh-CN': 'RemoteProc 异构多核驱动' }, link: '/drivers/remoteproc/' },
            { label: 'RTC & Boot Mode', translations: { 'zh-CN': 'RTC 实时时钟与启动模式驱动' }, link: '/drivers/rtc/' },
            { label: 'Serial / UART', translations: { 'zh-CN': 'Serial / UART 串口驱动' }, link: '/drivers/serial/' },
            { label: 'SID / eFuse', translations: { 'zh-CN': 'SID 安全 ID / eFuse 驱动' }, link: '/drivers/sid/' },
            { label: 'SoC Identification', translations: { 'zh-CN': 'SoC 平台识别驱动' }, link: '/drivers/soc/' },
            { label: 'SPI Bus Controller', translations: { 'zh-CN': 'SPI 总线控制器驱动' }, link: '/drivers/spi/' },
            { label: 'SPIF Flash Controller', translations: { 'zh-CN': 'SPIF 专用闪存控制器驱动' }, link: '/drivers/spif/' },
            { label: 'UFS / SCSI Storage', translations: { 'zh-CN': 'UFS / SCSI 高速存储驱动' }, link: '/drivers/ufs/' },
            { label: 'USB Device & FEL', translations: { 'zh-CN': 'USB 设备与 FEL 协议驱动' }, link: '/drivers/usb/' },
          ],
        },
      ],
    }),
  ],
});

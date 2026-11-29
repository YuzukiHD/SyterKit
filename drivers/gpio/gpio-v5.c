/* SPDX-License-Identifier: GPL-2.0+ */
#define pr_fmt(fmt) "gpio-v5: " fmt

/**
 * @file gpio-v5.c
 * @brief GPIO controller driver for the Allwinner A735 pin controller.
 *
 * Each bank occupies a 0x100-byte window starting at offset 0x100: mux
 * registers at +0x00, data at +0x10, drive strength at +0x20 and pull
 * configuration at +0x30.  The same layout applies to the main PIO and the
 * R_PIO controller.
 */

#include <io.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <types.h>

#include <log.h>

#include <driver.h>
#include <drivers/gpio/gpio.h>
#include <dt2c/driver.h>

enum {
	GPIO_CFG0 = 0x00,
	GPIO_CFG1 = 0x04,
	GPIO_CFG2 = 0x08,
	GPIO_CFG3 = 0x0c,
	GPIO_DAT = 0x10,
	GPIO_DRV0 = 0x20,
	GPIO_DRV1 = 0x24,
	GPIO_DRV2 = 0x28,
	GPIO_DRV3 = 0x2c,
	GPIO_PUL0 = 0x30,
	GPIO_PUL1 = 0x34,
	/* First bank starts at 0x100; every bank occupies a 0x100-byte window. */
	GPIO_INITIAL_OFFSET = 0x100,
	GPIO_OFFSET = 0x100,
	GPIO_CFG_MASK = 0xf,
	GPIO_DRV_MASK = 0xf,
};

/**
 * @brief Extract the pin number within a port from a GPIO pin.
 *
 * @param pin The GPIO pin number.
 * @return The pin number within the port.
 */
static inline uint32_t _pin_num(gpio_t pin)
{
	return (pin & ((1 << PIO_NUM_IO_BITS) - 1));
}

/**
 * @brief Get the register base address of the bank containing a GPIO pin.
 *
 * @param gpio GPIO pin and controller configuration.
 * @return The base address of the bank register window.
 */
static uintptr_t _port_base_get(const gpio_mux_t *gpio)
{
	return gpio->base + GPIO_INITIAL_OFFSET + gpio->bank * GPIO_OFFSET;
}

/**
 * @brief Initialize a Sunxi GPIO pin with the specified configuration.
 *
 * @param gpio GPIO pin and controller configuration.
 */
void sunxi_gpio_init(const gpio_mux_t *gpio)
{
	gpio_t pin;
	uintptr_t port_addr;
	uint32_t pin_num;
	uintptr_t addr;
	uint32_t val;
	int cfg;

	if (gpio == NULL)
		return;
	pin = gpio->pin;
	cfg = gpio->mux;
	port_addr = _port_base_get(gpio);
	pin_num = _pin_num(pin);

	addr = port_addr + GPIO_CFG0 + ((pin_num >> 3) << 2);
	val = read32(addr);
	val &= ~(GPIO_CFG_MASK << ((pin_num & 0x7) << 2));
	val |= ((cfg & GPIO_CFG_MASK) << ((pin_num & 0x7) << 2));
	write32(addr, val);

	pr_trace("MUX pin = %d, num in bank = %d, addr = 0x%08x, val = 0x%08x, set cfg = %d\n", pin, pin_num, addr,
		read32(addr), cfg);
}

/**
 * @brief Set the value of a Sunxi GPIO pin.
 *
 * @param gpio GPIO pin and controller configuration.
 * @param value The value to set (0 or 1).
 */
void sunxi_gpio_set_value(const gpio_mux_t *gpio, int value)
{
	uintptr_t port_addr;
	uint32_t pin_num;
	uint32_t val;

	if (gpio == NULL)
		return;
	port_addr = _port_base_get(gpio);
	pin_num = _pin_num(gpio->pin);

	val = read32(port_addr + GPIO_DAT);
	val &= ~(1U << pin_num);
	val |= (!!value) << pin_num;
	write32(port_addr + GPIO_DAT, val);
}

/**
 * @brief Read the value of a Sunxi GPIO pin.
 *
 * @param gpio GPIO pin and controller configuration.
 * @return The value of the GPIO pin (0 or 1), or -1 for an invalid pin.
 */
int sunxi_gpio_read(const gpio_mux_t *gpio)
{
	uintptr_t port_addr;
	uint32_t pin_num;

	if (gpio == NULL)
		return -1;
	port_addr = _port_base_get(gpio);
	pin_num = _pin_num(gpio->pin);

	return !!(read32(port_addr + GPIO_DAT) & (1U << pin_num));
}

/**
 * @brief Set the pull configuration of a Sunxi GPIO pin.
 *
 * @param gpio GPIO pin and controller configuration.
 * @param pull The pull configuration to set.
 */
void sunxi_gpio_set_pull(const gpio_mux_t *gpio, enum gpio_pull_t pull)
{
	uintptr_t port_addr;
	uint32_t pin_num;
	uintptr_t addr;
	uint32_t val, v;

	if (gpio == NULL)
		return;
	port_addr = _port_base_get(gpio);
	pin_num = _pin_num(gpio->pin);

	switch (pull) {
	case GPIO_PULL_UP:
		v = 0x1;
		break;

	case GPIO_PULL_DOWN:
		v = 0x2;
		break;

	case GPIO_PULL_NONE:
		v = 0x0;
		break;

	default:
		v = 0x0;
		break;
	}

	addr = port_addr + GPIO_PUL0 + ((pin_num >> 4) << 2);
	val = read32(addr);
	val &= ~(0x3 << ((pin_num & 0xf) << 1));
	val |= (v << ((pin_num & 0xf) << 1));
	write32(addr, val);

	pr_trace("PULL pin = %d, addr = 0x%08x, val = 0x%08x, set pull = %d\n", gpio->pin, (uint32_t)addr, read32(addr),
		v);
}

/**
 * @brief Set the drive strength of a Sunxi GPIO pin.
 *
 * @param gpio GPIO pin and controller configuration.
 * @param drv The 4-bit drive strength value.
 */
void sunxi_gpio_set_drv(const gpio_mux_t *gpio, gpio_drv_t drv)
{
	uintptr_t port_addr;
	uint32_t pin_num;
	uintptr_t addr;
	uint32_t val;

	if (gpio == NULL)
		return;
	port_addr = _port_base_get(gpio);
	pin_num = _pin_num(gpio->pin);

	addr = port_addr + GPIO_DRV0 + ((pin_num >> 3) << 2);
	val = read32(addr);
	val &= ~(GPIO_DRV_MASK << ((pin_num & 0x7) << 2));
	val |= ((drv & GPIO_DRV_MASK) << ((pin_num & 0x7) << 2));
	write32(addr, val);

	pr_trace("DRV pin = %d, addr = 0x%08x, val = 0x%08x, set drv = %d\n", gpio->pin, (uint32_t)addr, read32(addr),
		drv);
}

DT2C_DRIVER_COMPAT("allwinner,sunxi-pinctrl");

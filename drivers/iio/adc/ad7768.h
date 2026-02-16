/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Analog Devices AD7768 shared definitions
 *
 * Copyright 2026 Analog Devices Inc.
 */

#ifndef __IIO_ADC_AD7768_H__
#define __IIO_ADC_AD7768_H__

#include <linux/bitops.h>

struct device;
struct mutex;
struct regmap;

#define AD7768_AUX_DEV_GPIO_NAME	"gpio"
#define AD7768_NUM_GPIOS		5

#define AD7768_REG_GPIO_CONTROL		0x0E
#define AD7768_REG_GPIO_WRITE		0x0F
#define AD7768_REG_GPIO_READ		0x10

#define AD7768_GPIO_UGPIO_ENABLE	BIT(7)
#define AD7768_GPIO_INPUT		0x00
#define AD7768_GPIO_OUTPUT(x)		BIT(x)

struct ad7768_gpio_data {
	struct device *dev;
	struct regmap *regmap;
	struct mutex *lock; /* protects register access */
	const char *label;
};

#endif /* __IIO_ADC_AD7768_H__ */

// SPDX-License-Identifier: GPL-2.0
/*
 * Analog Devices AD7768 GPIO auxiliary driver
 *
 * Copyright 2026 Analog Devices Inc.
 */

#include <linux/auxiliary_bus.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/gpio/driver.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm_runtime.h>
#include <linux/regmap.h>

#include "ad7768.h"

struct ad7768_gpio_state {
	struct ad7768_gpio_data *data;
	struct gpio_chip gc;
};

static int ad7768_gpio_runtime_get(struct ad7768_gpio_state *st)
{
	return pm_runtime_resume_and_get(st->data->dev);
}

static void ad7768_gpio_runtime_put(struct ad7768_gpio_state *st)
{
	pm_runtime_mark_last_busy(st->data->dev);
	pm_runtime_put_autosuspend(st->data->dev);
}

static int ad7768_gpio_direction_input(struct gpio_chip *chip,
				       unsigned int offset)
{
	struct ad7768_gpio_state *st = gpiochip_get_data(chip);
	int ret;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);
	ret = regmap_update_bits(st->data->regmap, AD7768_REG_GPIO_CONTROL,
				 BIT(offset), AD7768_GPIO_INPUT);
	mutex_unlock(st->data->lock);

	ad7768_gpio_runtime_put(st);

	return ret;
}

static int ad7768_gpio_get_direction(struct gpio_chip *chip,
				     unsigned int offset)
{
	struct ad7768_gpio_state *st = gpiochip_get_data(chip);
	unsigned int val;
	int ret;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);
	ret = regmap_read(st->data->regmap, AD7768_REG_GPIO_CONTROL, &val);
	mutex_unlock(st->data->lock);

	ad7768_gpio_runtime_put(st);

	if (ret < 0)
		return ret;

	return !!(val & BIT(offset)) ? GPIO_LINE_DIRECTION_OUT :
				       GPIO_LINE_DIRECTION_IN;
}

static int ad7768_gpio_direction_output(struct gpio_chip *chip,
					unsigned int offset, int value)
{
	struct ad7768_gpio_state *st = gpiochip_get_data(chip);
	int ret;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);

	ret = regmap_update_bits(st->data->regmap, AD7768_REG_GPIO_CONTROL,
				 BIT(offset), AD7768_GPIO_OUTPUT(offset));
	if (ret < 0)
		goto out_unlock;

	ret = regmap_update_bits(st->data->regmap, AD7768_REG_GPIO_WRITE,
				 BIT(offset), value << offset);

out_unlock:
	mutex_unlock(st->data->lock);
	ad7768_gpio_runtime_put(st);

	return ret;
}

static int ad7768_gpio_get(struct gpio_chip *chip, unsigned int offset)
{
	struct ad7768_gpio_state *st = gpiochip_get_data(chip);
	unsigned int val;
	int ret;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);

	ret = regmap_read(st->data->regmap, AD7768_REG_GPIO_CONTROL, &val);
	if (ret < 0)
		goto out_unlock;

	if (val & BIT(offset))
		ret = regmap_read(st->data->regmap, AD7768_REG_GPIO_WRITE, &val);
	else
		ret = regmap_read(st->data->regmap, AD7768_REG_GPIO_READ, &val);
	if (ret < 0)
		goto out_unlock;

	ret = !!(val & BIT(offset));

out_unlock:
	mutex_unlock(st->data->lock);
	ad7768_gpio_runtime_put(st);

	return ret;
}

static int ad7768_gpio_set(struct gpio_chip *chip, unsigned int offset,
			   int value)
{
	struct ad7768_gpio_state *st = gpiochip_get_data(chip);
	unsigned int val;
	int ret;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);

	ret = regmap_read(st->data->regmap, AD7768_REG_GPIO_CONTROL, &val);
	if (ret)
		goto out_unlock;

	if (val & BIT(offset))
		ret = regmap_update_bits(st->data->regmap, AD7768_REG_GPIO_WRITE,
					 BIT(offset), value << offset);

out_unlock:
	mutex_unlock(st->data->lock);
	ad7768_gpio_runtime_put(st);

	if (ret < 0)
		return ret;

	return 0;
}

static int ad7768_gpio_probe(struct auxiliary_device *adev,
			     const struct auxiliary_device_id *id)
{
	struct device *dev = &adev->dev;
	struct ad7768_gpio_data *data = dev_get_platdata(dev);
	struct ad7768_gpio_state *st;
	int ret;

	if (!data)
		return -ENODATA;

	st = devm_kzalloc(dev, sizeof(*st), GFP_KERNEL);
	if (!st)
		return -ENOMEM;

	st->data = data;

	ret = ad7768_gpio_runtime_get(st);
	if (ret < 0)
		return ret;

	mutex_lock(st->data->lock);
	ret = regmap_update_bits(st->data->regmap, AD7768_REG_GPIO_CONTROL,
				 AD7768_GPIO_UGPIO_ENABLE,
				 AD7768_GPIO_UGPIO_ENABLE);
	mutex_unlock(st->data->lock);

	ad7768_gpio_runtime_put(st);

	if (ret < 0)
		return ret;

	st->gc.label = st->data->label;
	st->gc.base = -1;
	st->gc.ngpio = AD7768_NUM_GPIOS;
	st->gc.parent = dev;
	st->gc.can_sleep = true;
	st->gc.get_direction = ad7768_gpio_get_direction;
	st->gc.direction_input = ad7768_gpio_direction_input;
	st->gc.direction_output = ad7768_gpio_direction_output;
	st->gc.get = ad7768_gpio_get;
	st->gc.set = ad7768_gpio_set;

	return devm_gpiochip_add_data(dev, &st->gc, st);
}

static const struct auxiliary_device_id ad7768_gpio_ids[] = {
	{ .name = "ad7768." AD7768_AUX_DEV_GPIO_NAME },
	{ }
};
MODULE_DEVICE_TABLE(auxiliary, ad7768_gpio_ids);

static struct auxiliary_driver ad7768_gpio_driver = {
	.probe = ad7768_gpio_probe,
	.id_table = ad7768_gpio_ids,
};
module_auxiliary_driver(ad7768_gpio_driver);

MODULE_AUTHOR("Janani Sunil <janani.sunil@analog.com>");
MODULE_DESCRIPTION("Analog Devices AD7768 GPIO auxiliary driver");
MODULE_LICENSE("GPL");

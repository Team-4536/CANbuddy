/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>

#define LOG_LEVEL LOG_LEVEL_DBG
LOG_MODULE_REGISTER(main);

/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS   200

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)
#define LED1_NODE DT_ALIAS(led1)
#define LED2_NODE DT_ALIAS(led2)

#define WATCHDOG_NODE DT_ALIAS(watchdog)
const struct device *watchdog = DEVICE_DT_GET(WATCHDOG_NODE);

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
static const struct gpio_dt_spec led1 = GPIO_DT_SPEC_GET(LED1_NODE, gpios);
static const struct gpio_dt_spec led2 = GPIO_DT_SPEC_GET(LED2_NODE, gpios);

int main(void)
{
	int ret;

	if (!gpio_is_ready_dt(&led)) {
		return 0;
	}

        const struct wdt_timeout_cfg wdt_conf = {
          .flags = WDT_FLAG_RESET_SOC,
          .window.max = 300
        };

        int wdt_chan = -ENODEV;
        if (!device_is_ready(watchdog)) {
          LOG_ERR("watchdog not ready");
        } else {
          wdt_chan = wdt_install_timeout(watchdog, &wdt_conf);
          if (wdt_chan < 0) {
            LOG_ERR("failed to install watchdog timeout: %d", wdt_chan);
          } else {
            ret = wdt_setup(watchdog, 0);
            if (ret < 0) {
              LOG_ERR("failed to start watchdog: %d", ret);
              wdt_chan = ret;
            } else {
              LOG_INF("watchdog running on channel %d", wdt_chan);
            }
          }
        }

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
          LOG_ERR("failed to confiure status LED");
	}
	ret = gpio_pin_configure_dt(&led1, GPIO_OUTPUT_INACTIVE);
	ret = gpio_pin_configure_dt(&led2, GPIO_OUTPUT_INACTIVE);

	while (true) {
          if (wdt_chan >= 0) {
            wdt_feed(watchdog, wdt_chan);
          }
		ret = gpio_pin_toggle_dt(&led);
		if (ret < 0) {
                  LOG_ERR("failed to toggle status LED");
		}

		k_msleep(SLEEP_TIME_MS);
	}
	return 0;
}

/*
 * SPDX-License-Identifier: MIT
 *
 * A LED strip driver which draws on another LED strip. rgb_underglow.c owns the strip it is given and
 * offers no hook to draw on top of it, so it is given this one instead.
 *
 * Both rgb_underglow.c and this file only write pixels from the low priority work queue, so nothing
 * here needs a lock.
 */

#define DT_DRV_COMPAT zmk_rgb_status_strip

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/logging/log.h>
#include <drivers/ext_power.h>

#include <zmk/rgb_underglow.h>
#include <zmk/workqueue.h>

#include <zmk_rgb_status/rgb_status.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define STRIP_NODE DT_INST_PHANDLE(0, led_strip)
#define NUM_PIXELS DT_INST_PROP(0, chain_length)

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1, "Only one rgb-status-strip is supported");
BUILD_ASSERT(DT_SAME_NODE(DT_CHOSEN(zmk_underglow), DT_DRV_INST(0)),
             "The zmk,underglow chosen node must be the rgb-status-strip");
BUILD_ASSERT(NUM_PIXELS <= DT_PROP(STRIP_NODE, chain_length),
             "The chain-length of rgb-status-strip exceeds the one of its led-strip");

#define FADE_IN_END CONFIG_ZMK_RGB_STATUS_FADE_IN_MS
#define HOLD_END (FADE_IN_END + CONFIG_ZMK_RGB_STATUS_HOLD_MS)
#define FADE_OUT_END (HOLD_END + CONFIG_ZMK_RGB_STATUS_FADE_OUT_MS)

#define BLEND_MAX 256

static const struct device *const led_strip = DEVICE_DT_GET(STRIP_NODE);

static struct led_rgb underglow_pixels[NUM_PIXELS];
static struct led_rgb status_pixels[NUM_PIXELS];
// Drivers may overwrite the pixels they are given, so never pass them the buffers above.
static struct led_rgb output_pixels[NUM_PIXELS];

static bool active;
static int64_t started_at;

static bool underglow_is_on(void) {
    bool on = false;

    return zmk_rgb_underglow_get_state(&on) == 0 && on;
}

#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW_EXT_POWER)

static const struct device *const ext_power = DEVICE_DT_GET(DT_INST(0, zmk_ext_power_generic));
static bool power_borrowed;

// Runs on every frame, since turning off the underglow while the status is shown cuts the power.
static void borrow_power(void) {
    if (ext_power_get(ext_power) == 0) {
        power_borrowed = true;
        ext_power_enable(ext_power);
    }
}

static void return_power(void) {
    // Keep the underglow from being turned on between the check and cutting the power
    k_sched_lock();
    if (power_borrowed && !underglow_is_on()) {
        ext_power_disable(ext_power);
    }
    k_sched_unlock();
    power_borrowed = false;
}

#else

static void borrow_power(void) {}
static void return_power(void) {}

#endif // IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW_EXT_POWER)

static uint16_t blend_at(int64_t elapsed) {
    if (elapsed < FADE_IN_END) {
        return elapsed * BLEND_MAX / FADE_IN_END;
    }
    if (elapsed < HOLD_END) {
        return BLEND_MAX;
    }
    if (elapsed < FADE_OUT_END) {
        return (FADE_OUT_END - elapsed) * BLEND_MAX / CONFIG_ZMK_RGB_STATUS_FADE_OUT_MS;
    }
    return 0;
}

static uint8_t mix(uint8_t underglow, uint8_t status, uint16_t blend) {
    return (status * blend + underglow * (BLEND_MAX - blend)) / BLEND_MAX;
}

static void write_frame(uint16_t blend) {
    if (!underglow_is_on()) {
        memset(underglow_pixels, 0, sizeof(underglow_pixels));
    }

    for (size_t i = 0; i < NUM_PIXELS; i++) {
        output_pixels[i] = (struct led_rgb){
            .r = mix(underglow_pixels[i].r, status_pixels[i].r, blend),
            .g = mix(underglow_pixels[i].g, status_pixels[i].g, blend),
            .b = mix(underglow_pixels[i].b, status_pixels[i].b, blend),
        };
    }

    int err = led_strip_update_rgb(led_strip, output_pixels, NUM_PIXELS);
    if (err < 0) {
        LOG_ERR("Failed to update the RGB strip (%d)", err);
    }
}

static void frame_work_handler(struct k_work *work) {
    int64_t elapsed = k_uptime_get() - started_at;

    if (elapsed >= FADE_OUT_END) {
        write_frame(0);
        return_power();
        active = false;
        return;
    }

    zmk_rgb_status_sync_modifiers();

    borrow_power();
    memset(status_pixels, 0, sizeof(status_pixels));
    zmk_rgb_status_draw(status_pixels);
    write_frame(blend_at(elapsed));

    k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), k_work_delayable_from_work(work),
                              K_MSEC(CONFIG_ZMK_RGB_STATUS_FRAME_MS));
}

static K_WORK_DELAYABLE_DEFINE(frame_work, frame_work_handler);

static void show_work_handler(struct k_work *work) {
    int64_t now = k_uptime_get();

    if (!active) {
        started_at = now;
    } else if (now - started_at > FADE_IN_END) {
        // already faded in, so start over without fading in again
        started_at = now - FADE_IN_END;
    }
    active = true;

    k_work_reschedule_for_queue(zmk_workqueue_lowprio_work_q(), &frame_work, K_NO_WAIT);
}

static K_WORK_DEFINE(show_work, show_work_handler);

int zmk_rgb_status_show(void) {
    if (!device_is_ready(led_strip)) {
        return -ENODEV;
    }

    int ret = k_work_submit_to_queue(zmk_workqueue_lowprio_work_q(), &show_work);
    return MIN(ret, 0);
}

static int status_strip_update_rgb(const struct device *dev, struct led_rgb *pixels,
                                   size_t num_pixels) {
    if (num_pixels > NUM_PIXELS) {
        return -ERANGE;
    }

    memcpy(underglow_pixels, pixels, num_pixels * sizeof(struct led_rgb));

    if (active) {
        // drawn by the next frame
        return 0;
    }

    return led_strip_update_rgb(led_strip, pixels, num_pixels);
}

static int status_strip_update_channels(const struct device *dev, uint8_t *channels,
                                        size_t num_channels) {
    return -ENOTSUP;
}

static int status_strip_init(const struct device *dev) {
    return device_is_ready(led_strip) ? 0 : -ENODEV;
}

static const struct led_strip_driver_api status_strip_api = {
    .update_rgb = status_strip_update_rgb,
    .update_channels = status_strip_update_channels,
};

DEVICE_DT_INST_DEFINE(0, status_strip_init, NULL, NULL, NULL, POST_KERNEL,
                      CONFIG_ZMK_RGB_STATUS_INIT_PRIORITY, &status_strip_api);

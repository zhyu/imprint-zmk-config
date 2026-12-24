/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stddef.h>

#include <zephyr/drivers/led_strip.h>
#include <zmk/endpoints_types.h>

/** Shows the status on this half, or extends the time it is shown if it is already visible. */
int zmk_rgb_status_show(void);

/** Draws the current status of this half. `pixels` must be cleared by the caller. */
void zmk_rgb_status_draw(struct led_rgb *pixels);

/** Gets the output chosen by the user, which may differ from the one in use if it is unavailable. */
enum zmk_transport zmk_rgb_status_preferred_transport(void);

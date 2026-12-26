/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stddef.h>

#include <zephyr/drivers/led_strip.h>
#include <zmk/endpoints_types.h>
#include <zmk/keys.h>

/** What the behavior does, sent as its second parameter. The first one is the held modifiers. */
enum zmk_rgb_status_cmd {
    ZMK_RGB_STATUS_CMD_SHOW,
    ZMK_RGB_STATUS_CMD_SET_MODIFIERS,
};

/** Shows the status on this half, or extends the time it is shown if it is already visible. */
int zmk_rgb_status_show(void);

/** Draws the current status of this half. `pixels` must be cleared by the caller. */
void zmk_rgb_status_draw(struct led_rgb *pixels);

/** Gets the output chosen by the user, which may differ from the one in use if it is unavailable. */
enum zmk_transport zmk_rgb_status_preferred_transport(void);

/** Gets the held modifiers. On a peripheral, these are the last ones sent by the central. */
zmk_mod_flags_t zmk_rgb_status_modifiers(void);

/** Sends the held modifiers to the peripherals if they changed. Does nothing on a peripheral. */
void zmk_rgb_status_sync_modifiers(void);

/** Central only: notes that the peripherals have been sent these modifiers. */
void zmk_rgb_status_modifiers_sent(zmk_mod_flags_t modifiers);

/** Peripheral only: stores the modifiers sent by the central. */
void zmk_rgb_status_set_modifiers(zmk_mod_flags_t modifiers);

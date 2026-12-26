/*
 * SPDX-License-Identifier: MIT
 *
 * Tracks which modifiers are held. Only the central half knows them, so it sends them to the
 * peripherals: together with the command to show the status, then whenever they change while the
 * status is shown.
 */

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>

#include <zmk_rgb_status/rgb_status.h>

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

#include <zmk/hid.h>

// Explicit modifiers are the ones held by a key, including locked ones (&kt). The modifiers of e.g.
// &kp LC(A) are implicit, and a lazy sticky key only holds its modifier while the next key is pressed.
zmk_mod_flags_t zmk_rgb_status_modifiers(void) { return zmk_hid_get_explicit_mods(); }

#if IS_ENABLED(CONFIG_ZMK_SPLIT) &&                                                                \
    DT_NODE_HAS_PROP(DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_rgb_status_indicators),                     \
                     peripheral_held_modifiers)

#include <zmk/behavior.h>
#include <zmk/split/central.h>

static zmk_mod_flags_t sent;

void zmk_rgb_status_modifiers_sent(zmk_mod_flags_t modifiers) { sent = modifiers; }

void zmk_rgb_status_sync_modifiers(void) {
    zmk_mod_flags_t modifiers = zmk_rgb_status_modifiers();

    if (modifiers == sent) {
        return;
    }
    sent = modifiers;

    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_behavior_rgb_status)),
        .param1 = modifiers,
        .param2 = ZMK_RGB_STATUS_CMD_SET_MODIFIERS,
    };
    struct zmk_behavior_binding_event event = {.timestamp = k_uptime_get()};

    for (int i = 0; i < ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT; i++) {
        zmk_split_central_invoke_behavior(i, &binding, event, true);
    }
}

#else

void zmk_rgb_status_modifiers_sent(zmk_mod_flags_t modifiers) {}
void zmk_rgb_status_sync_modifiers(void) {}

#endif

#else // peripheral

static zmk_mod_flags_t received;

zmk_mod_flags_t zmk_rgb_status_modifiers(void) { return received; }

void zmk_rgb_status_set_modifiers(zmk_mod_flags_t modifiers) { received = modifiers; }

void zmk_rgb_status_sync_modifiers(void) {}

#endif

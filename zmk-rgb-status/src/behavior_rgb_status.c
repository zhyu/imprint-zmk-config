/*
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_rgb_status

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include <zmk_rgb_status/rgb_status.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#define IS_CENTRAL (!IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL))

#if IS_CENTRAL
// Runs on the central before the binding is sent to the peripherals
static int on_keymap_binding_convert_central_state_dependent_params(
    struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    binding->param1 = zmk_rgb_status_modifiers();
    binding->param2 = ZMK_RGB_STATUS_CMD_SHOW;
    zmk_rgb_status_modifiers_sent(binding->param1);
    return 0;
}
#endif

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
#if !IS_CENTRAL
    zmk_rgb_status_set_modifiers(binding->param1);
    if (binding->param2 == ZMK_RGB_STATUS_CMD_SET_MODIFIERS) {
        // drawn by the next frame, if the status is shown
        return ZMK_BEHAVIOR_OPAQUE;
    }
#endif

    return zmk_rgb_status_show();
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_rgb_status_driver_api = {
#if IS_CENTRAL
    .binding_convert_central_state_dependent_params =
        on_keymap_binding_convert_central_state_dependent_params,
#endif
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    // every half draws its own LEDs
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &behavior_rgb_status_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */

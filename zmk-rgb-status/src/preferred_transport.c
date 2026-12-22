/*
 * SPDX-License-Identifier: MIT
 *
 * ZMK v0.3 keeps the preferred transport private to endpoints.c. Read the value it restores on boot
 * from the settings, then follow the changes by wrapping its setters (see --wrap in CMakeLists.txt).
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>

#include <zmk/endpoints.h>

#include <zmk_rgb_status/rgb_status.h>

// same default as endpoints.c
static enum zmk_transport preferred = ZMK_TRANSPORT_USB;

#if IS_ENABLED(CONFIG_SETTINGS)
static int load_cb(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg,
                   void *param) {
    enum zmk_transport stored;

    if (settings_name_steq(key, "preferred", NULL) && len == sizeof(stored) &&
        read_cb(cb_arg, &stored, sizeof(stored)) == sizeof(stored)) {
        preferred = stored;
    }

    return 0;
}
#endif

// Load on boot like ZMK does, reading the settings needs more stack than the work queues may have.
static int preferred_transport_init(void) {
#if IS_ENABLED(CONFIG_SETTINGS)
    int err = settings_subsys_init();
    if (err) {
        return err;
    }

    return settings_load_subtree_direct("endpoints", load_cb, NULL);
#else
    return 0;
#endif
}

SYS_INIT(preferred_transport_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

// Using the types of the wrapped functions breaks the build if ZMK renames or changes them. Otherwise
// the linker would just ignore the wrappers.
__typeof__(zmk_endpoints_select_transport) __real_zmk_endpoints_select_transport;
__typeof__(zmk_endpoints_toggle_transport) __real_zmk_endpoints_toggle_transport;
__typeof__(zmk_endpoints_select_transport) __wrap_zmk_endpoints_select_transport;
__typeof__(zmk_endpoints_toggle_transport) __wrap_zmk_endpoints_toggle_transport;

int __wrap_zmk_endpoints_select_transport(enum zmk_transport transport) {
    preferred = transport;
    return __real_zmk_endpoints_select_transport(transport);
}

int __wrap_zmk_endpoints_toggle_transport(void) {
    preferred = preferred == ZMK_TRANSPORT_USB ? ZMK_TRANSPORT_BLE : ZMK_TRANSPORT_USB;
    return __real_zmk_endpoints_toggle_transport();
}

enum zmk_transport zmk_rgb_status_preferred_transport(void) {
    return preferred;
}

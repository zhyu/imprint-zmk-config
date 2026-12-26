/*
 * Copyright (c) 2020 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 *
 * Collects the keyboard status and maps it to LED colors. The indicators and their colors are the
 * ones of the MoErgo Glove80 firmware (https://github.com/moergo-sc/zmk).
 */

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>

#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/hid_indicators.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>

#include <zmk_rgb_status/rgb_status.h>

#define IS_CENTRAL (!IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL))
#define FETCH_PERIPHERAL_BATTERY                                                                   \
    (IS_CENTRAL && IS_ENABLED(CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING))

#if FETCH_PERIPHERAL_BATTERY
#include <zmk/split/central.h>
#include <zmk/split/transport/central.h>
#endif

#define NODE DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_rgb_status_indicators)
#define NUM_PIXELS DT_PROP(DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_rgb_status_strip), chain_length)

#define HAS(prop) DT_NODE_HAS_PROP(NODE, prop)

#define CHECK_LED(node, prop, idx)                                                                 \
    BUILD_ASSERT(DT_PROP_BY_IDX(node, prop, idx) < NUM_PIXELS,                                     \
                 "rgb-status-indicators: LED index in " #prop " exceeds the chain-length");
#define CHECK_LEDS(prop) COND_CODE_1(HAS(prop), (DT_FOREACH_PROP_ELEM(NODE, prop, CHECK_LED)), ())
// <modifier LED> pairs: the LEDs are at the odd indices
#define CHECK_MODIFIER(node, prop, idx)                                                            \
    BUILD_ASSERT(idx % 2 == 0 || DT_PROP_BY_IDX(node, prop, idx) < NUM_PIXELS,                     \
                 "rgb-status-indicators: LED index in " #prop " exceeds the chain-length");
#define CHECK_MODIFIERS(prop)                                                                      \
    COND_CODE_1(HAS(prop), (DT_FOREACH_PROP_ELEM(NODE, prop, CHECK_MODIFIER)), ())                 \
    BUILD_ASSERT(DT_PROP_LEN_OR(NODE, prop, 0) % 2 == 0,                                           \
                 "rgb-status-indicators: " #prop " must be pairs of a modifier and a LED index");
#define CHECK_SINGLE_LED(prop)                                                                     \
    BUILD_ASSERT(DT_PROP_OR(NODE, prop, 0) < NUM_PIXELS,                                           \
                 "rgb-status-indicators: LED index in " #prop " exceeds the chain-length")

CHECK_LEDS(battery)
CHECK_LEDS(peripheral_battery)
CHECK_LEDS(layer_state)
CHECK_LEDS(ble_state)
CHECK_MODIFIERS(held_modifiers)
CHECK_MODIFIERS(peripheral_held_modifiers)
CHECK_SINGLE_LED(usb_state);
CHECK_SINGLE_LED(output_fallback);
CHECK_SINGLE_LED(capslock);
CHECK_SINGLE_LED(numlock);
CHECK_SINGLE_LED(scrolllock);

#define BRIGHTNESS MIN(CONFIG_ZMK_RGB_STATUS_BRIGHTNESS, CONFIG_ZMK_RGB_UNDERGLOW_BRT_MAX)
#define RGB(_r, _g, _b)                                                                            \
    ((struct led_rgb){                                                                             \
        .r = (_r) * BRIGHTNESS / 100,                                                              \
        .g = (_g) * BRIGHTNESS / 100,                                                              \
        .b = (_b) * BRIGHTNESS / 100,                                                              \
    })

#define RED RGB(0xff, 0x00, 0x00)
#define YELLOW RGB(0xff, 0xff, 0x00)
#define GREEN RGB(0x00, 0xff, 0x00)
#define DULL_GREEN RGB(0x00, 0xff, 0x68)
#define MAGENTA RGB(0xff, 0x00, 0xff)
#define WHITE RGB(0xff, 0xff, 0xff)
#define LILAC RGB(0x6b, 0x1f, 0xce)

static inline void draw_gauge(struct led_rgb *pixels, uint8_t level, const uint8_t *leds,
                              size_t len) {
    struct led_rgb color = level >= 40 ? GREEN : level >= 20 ? YELLOW : RED;

    // The first LED is always on, the last one only at 100%
    for (size_t i = 0; i < len; i++) {
        if (i == 0 || level >= i * 100 / (len - 1)) {
            pixels[leds[i]] = color;
        }
    }
}

static void draw_own_battery(struct led_rgb *pixels) {
#if HAS(battery) && IS_ENABLED(CONFIG_ZMK_BATTERY_REPORTING)
    static const uint8_t leds[] = DT_PROP(NODE, battery);

    draw_gauge(pixels, zmk_battery_state_of_charge(), leds, ARRAY_SIZE(leds));
#endif
}

#if IS_CENTRAL
#define HELD_MODIFIERS held_modifiers
#else
#define HELD_MODIFIERS peripheral_held_modifiers
#endif

static void draw_held_modifiers(struct led_rgb *pixels) {
#if HAS(HELD_MODIFIERS)
    static const uint8_t pairs[] = DT_PROP(NODE, HELD_MODIFIERS);
    zmk_mod_flags_t held = zmk_rgb_status_modifiers();

    for (size_t i = 0; i < ARRAY_SIZE(pairs); i += 2) {
        if (held & pairs[i]) {
            pixels[pairs[i + 1]] = RED;
        }
    }
#endif
}

#if IS_CENTRAL

#if HAS(peripheral_battery) && FETCH_PERIPHERAL_BATTERY
static bool peripheral_connected(void) {
    STRUCT_SECTION_FOREACH(zmk_split_transport_central, transport) {
        // same assumption as ZMK: transports which can't tell their status are always connected
        if (!transport->api->get_status) {
            return true;
        }

        struct zmk_split_transport_status status = transport->api->get_status();
        if (status.enabled &&
            status.connections != ZMK_SPLIT_TRANSPORT_CONNECTIONS_STATUS_DISCONNECTED) {
            return true;
        }
    }

    return false;
}
#endif

static void draw_peripheral_battery(struct led_rgb *pixels) {
#if HAS(peripheral_battery) && FETCH_PERIPHERAL_BATTERY
    static const uint8_t leds[] = DT_PROP(NODE, peripheral_battery);
    uint8_t level = 0;

    if (!peripheral_connected()) {
        for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
            pixels[leds[i]] = RED;
        }
    } else if (zmk_split_central_get_peripheral_battery_level(0, &level) == 0) {
        draw_gauge(pixels, level, leds, ARRAY_SIZE(leds));
    }
#endif
}

static void draw_locks(struct led_rgb *pixels) {
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
    // bits of the HID LED usage page report
    __maybe_unused zmk_hid_indicators_t locks = zmk_hid_indicators_get_current_profile();

#if HAS(numlock)
    if (locks & BIT(0)) {
        pixels[DT_PROP(NODE, numlock)] = RED;
    }
#endif
#if HAS(capslock)
    if (locks & BIT(1)) {
        pixels[DT_PROP(NODE, capslock)] = RED;
    }
#endif
#if HAS(scrolllock)
    if (locks & BIT(2)) {
        pixels[DT_PROP(NODE, scrolllock)] = RED;
    }
#endif
#endif // IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
}

static void draw_layers(struct led_rgb *pixels) {
#if HAS(layer_state)
    static const uint8_t leds[] = DT_PROP(NODE, layer_state);

    for (size_t i = 0; i < MIN(ARRAY_SIZE(leds), ZMK_KEYMAP_LAYERS_LEN); i++) {
        zmk_keymap_layer_id_t layer = zmk_keymap_layer_index_to_id(i);

        if (layer != ZMK_KEYMAP_LAYER_ID_INVAL && zmk_keymap_layer_active(layer)) {
            pixels[leds[i]] = MAGENTA;
        }
    }
#endif
}

static void draw_outputs(struct led_rgb *pixels) {
    __maybe_unused struct zmk_endpoint_instance selected = zmk_endpoints_selected();

#if HAS(output_fallback) && IS_ENABLED(CONFIG_ZMK_RGB_STATUS_OUTPUT_FALLBACK)
    if (selected.transport != zmk_rgb_status_preferred_transport()) {
        pixels[DT_PROP(NODE, output_fallback)] = RED;
    }
#endif

#if HAS(ble_state) && IS_ENABLED(CONFIG_ZMK_BLE)
    static const uint8_t ble_leds[] = DT_PROP(NODE, ble_state);

    for (size_t i = 0; i < MIN(ARRAY_SIZE(ble_leds), ZMK_BLE_PROFILE_COUNT); i++) {
        struct led_rgb color;

        if (zmk_ble_profile_is_open(i)) {
            color = LILAC;
        } else if (!zmk_ble_profile_is_connected(i)) {
            color = RED;
        } else if (selected.transport == ZMK_TRANSPORT_BLE && selected.ble.profile_index == i) {
            color = WHITE;
        } else {
            color = DULL_GREEN;
        }
        pixels[ble_leds[i]] = color;
    }
#endif

#if HAS(usb_state) && IS_ENABLED(CONFIG_ZMK_USB)
    struct led_rgb color;

    switch (zmk_usb_get_conn_state()) {
    case ZMK_USB_CONN_HID:
        color = selected.transport == ZMK_TRANSPORT_USB ? WHITE : DULL_GREEN;
        break;
    case ZMK_USB_CONN_POWERED:
        color = RED;
        break;
    default:
        color = LILAC;
        break;
    }
    pixels[DT_PROP(NODE, usb_state)] = color;
#endif
}

#endif // IS_CENTRAL

void zmk_rgb_status_draw(struct led_rgb *pixels) {
    draw_own_battery(pixels);
    draw_held_modifiers(pixels);
#if IS_CENTRAL
    draw_peripheral_battery(pixels);
    draw_locks(pixels);
    draw_layers(pixels);
    draw_outputs(pixels);
#endif
}

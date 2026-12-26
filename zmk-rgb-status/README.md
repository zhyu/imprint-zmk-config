# zmk-rgb-status

A ZMK module which shows the keyboard status on the RGB underglow LEDs for a few seconds when a key
is pressed, like the magic key of the MoErgo Glove80. It needs no changes to ZMK. Written for ZMK v0.3.

## Usage

This directory is a complete ZMK module. Load it from `west.yml` if it has its own repository, or, like
this repository does, from the `zephyr/module.yml` of the config repository.

The keyboard has to support `CONFIG_ZMK_RGB_UNDERGLOW`. Then add to the keymap:

```dts
#include <behaviors/rgb_status.dtsi>

/ {
    chosen {
        zmk,underglow = &status_strip;
    };

    status_strip: status_strip {
        compatible = "zmk,rgb-status-strip";
        led-strip = <&led_strip>; // the LED strip of the keyboard
        chain-length = <10>;      // same as the LED strip of the keyboard
    };

    status_indicators {
        compatible = "zmk,rgb-status-indicators";
        battery = <0 1 2>;
        ble-state = <3 4 5>;
        usb-state = <6>;
    };
};
```

and bind `&rgb_status` to a key. All indicators are listed in
[zmk,rgb-status-indicators.yaml](dts/bindings/zmk,rgb-status-indicators.yaml), they are all optional.
Brightness and durations are set by the `CONFIG_ZMK_RGB_STATUS_*` options in [Kconfig](Kconfig).

## Colors

| Indicator                       | Color                                                                              |
| ------------------------------- | ---------------------------------------------------------------------------------- |
| `battery`, `peripheral-battery` | green: 40% or more, yellow: 20% or more, red: less, all red: peripheral not connected |
| `layer-state`                   | magenta: active                                                                    |
| `ble-state`                     | white: in use, green: connected, red: paired but not connected, purple: not paired |
| `usb-state`                     | white: in use, green: connected, red: power only, purple: not connected            |
| `output-fallback`               | red: the preferred output is unavailable, so the other one is in use               |
| `held-modifiers`, `peripheral-held-modifiers` | red: held or locked, e.g. by `&kt` |
| `capslock`, `numlock`, `scrolllock` | red: on (needs `CONFIG_ZMK_HID_INDICATORS=y`)                                  |

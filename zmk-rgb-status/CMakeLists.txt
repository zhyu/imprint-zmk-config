# SPDX-License-Identifier: MIT

if(CONFIG_ZMK_RGB_STATUS)
  zephyr_library()
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include include)
  zephyr_library_sources(
    src/status_strip.c
    src/indicators.c
    src/modifiers.c
    src/behavior_rgb_status.c
  )

  if(CONFIG_ZMK_RGB_STATUS_OUTPUT_FALLBACK)
    zephyr_library_sources(src/preferred_transport.c)
    # ZMK v0.3 has no getter for the preferred output, so observe its two setters instead.
    zephyr_ld_options(
      -Wl,--wrap=zmk_endpoints_select_transport
      -Wl,--wrap=zmk_endpoints_toggle_transport
    )
  endif()
endif()

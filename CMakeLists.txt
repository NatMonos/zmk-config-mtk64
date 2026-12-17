zephyr_include_directories(include)

target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_MOUSE_JIGGLER app PRIVATE
    src/behaviors/behavior_mouse_jiggler.c
    src/events/mouse_jiggler_state_changed.c
)
target_sources_ifdef(CONFIG_ZMK_MOUSE_JIGGLER_DISPLAY_INDICATOR app PRIVATE
    src/display/mouse_jiggler_indicator.c
)

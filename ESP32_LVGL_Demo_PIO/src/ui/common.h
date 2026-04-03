#pragma once
#include <lvgl.h>

class PageNavigator;
extern PageNavigator *g_nav;

// Global LVGL resources - set by main.cpp
extern lv_indev_t *g_encoder_indev;
extern lv_indev_t *g_touch_indev;
extern lv_group_t *g_old_group;

// Clear screen, set bg, create new group
lv_group_t *setup_screen();

// Top navigation bar with back button
lv_obj_t *make_header(const char *title, lv_group_t *group);

// Standard menu button
lv_obj_t *make_menu_btn(const char *text, lv_event_cb_t cb, int y, lv_group_t *group);

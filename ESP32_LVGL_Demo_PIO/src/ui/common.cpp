#include "common.h"
#include "navigator.h"
#include <Arduino.h>

lv_indev_t *g_encoder_indev = nullptr;
lv_indev_t *g_touch_indev = nullptr;
lv_group_t *g_old_group = nullptr;

lv_group_t *setup_screen() {
    if (g_old_group) { lv_group_delete(g_old_group); g_old_group = NULL; }
    lv_group_t *g = lv_group_create();
    g_old_group = g;
    lv_indev_set_group(g_encoder_indev, g);

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x1A1A2E), 0);
    return g;
}

lv_obj_t *make_header(const char *title, lv_group_t *group) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_t *header = lv_obj_create(scr);
    lv_obj_set_size(header, 320, 30);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);

    lv_obj_t *btn_back = lv_button_create(header);
    lv_obj_set_size(btn_back, 60, 26);
    lv_obj_align(btn_back, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_radius(btn_back, 6, 0);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x3A3A4E), 0);
    lv_obj_add_event_cb(btn_back, [](lv_event_t *e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED && g_nav) g_nav->back();
    }, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(group, btn_back);

    lv_obj_t *back_lbl = lv_label_create(btn_back);
    lv_label_set_text(back_lbl, "< Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(back_lbl);

    lv_obj_t *title_lbl = lv_label_create(header);
    lv_label_set_text(title_lbl, title);
    lv_obj_set_style_text_color(title_lbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(title_lbl, LV_ALIGN_CENTER, 0, 0);

    return header;
}

lv_obj_t *make_menu_btn(const char *text, lv_event_cb_t cb, int y, lv_group_t *group) {
    lv_obj_t *btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn, 280, 28);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A2A3E), 0);
    lv_obj_set_style_bg_color(btn, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(group, btn);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 15, 0);
    return btn;
}

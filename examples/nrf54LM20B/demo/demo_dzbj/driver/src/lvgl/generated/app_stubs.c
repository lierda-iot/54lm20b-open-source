#include "app_menu.h"
#include "app_time.h"

static void app_menu_test_bar(lv_obj_t *parent, lv_coord_t y,
                              lv_color_t color)
{
    lv_obj_t *bar = lv_obj_create(parent);

    lv_obj_set_pos(bar, 0, y);
    lv_obj_set_size(bar, 360, 60);
    lv_obj_set_style_radius(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(bar, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void app_menu_init(void) {}
void app_menu_setup(lv_ui *ui)
{
    init_scr_del_flag(ui);
    setup_scr_time(ui);
    lv_obj_clean(ui->time);
    lv_obj_set_style_bg_color(ui->time, lv_color_hex(0x000000),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui->time, LV_OPA_COVER,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(ui->time, NULL,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    app_menu_test_bar(ui->time, 0,  lv_color_hex(0xFF0000));
    app_menu_test_bar(ui->time, 60, lv_color_hex(0x00FF00));
    app_menu_test_bar(ui->time, 120, lv_color_hex(0x0000FF));
    app_menu_test_bar(ui->time, 180, lv_color_hex(0xFFFFFF));
    app_menu_test_bar(ui->time, 240, lv_color_hex(0xFFFF00));
    app_menu_test_bar(ui->time, 300, lv_color_hex(0x000000));

    ui->time_del = false;
    lv_scr_load(ui->time);
}
void app_menu_bind_time(lv_ui *ui) { (void)ui; }
void app_menu_bind_baji(lv_ui *ui) { (void)ui; }
void app_menu_bind_attuition(lv_ui *ui) { (void)ui; }
void app_menu_bind_attfun(lv_ui *ui) { (void)ui; }
void app_menu_bind_salary(lv_ui *ui) { (void)ui; }
void app_menu_bind_positioning(lv_ui *ui) { (void)ui; }
void app_menu_bind_mp3(lv_ui *ui) { (void)ui; }

bool app_time_get_rtc_display(liot_rtc_time_s *tm)
{
    if (tm) {
        tm->tm_hour = 12;
        tm->tm_min = 0;
        tm->tm_sec = 0;
    }
    return true;
}

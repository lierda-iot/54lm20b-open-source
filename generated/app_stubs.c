#include "app_menu.h"
#include "app_time.h"

void app_menu_init(void) {}
void app_menu_setup(lv_ui *ui)
{
    init_scr_del_flag(ui);
    setup_scr_time(ui);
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

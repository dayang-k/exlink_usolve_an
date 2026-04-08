#include <Arduino.h>
#include "ui.h"
#include "event.h"

extern int mcp4107_target_value;

static int32_t touch_start_x;
static int32_t touch_start_y;
static uint32_t last_back_navigation_time = 0;

int i = 0;
static bool servo_control_syncing = false;

// 声明一个静态变量来存储上一次点击的时间
static uint32_t last_click_time = 0;
// 设置双击的时间阈值（单位为毫秒）
#define DOUBLE_CLICK_TIME_THRESHOLD 100

static void capture_menu_state_before_navigation(int index)
{
    menu_selected_index = index;
    save_menu_state();
}

static int read_textarea_int(lv_obj_t *textarea, int fallback, int min_value, int max_value)
{
    if (textarea == NULL)
    {
        return fallback;
    }

    const char *text = lv_textarea_get_text(textarea);
    if (text == NULL || text[0] == '\0')
    {
        return fallback;
    }

    return constrain(atoi(text), min_value, max_value);
}

static float read_textarea_float(lv_obj_t *textarea, float fallback, float min_value, float max_value)
{
    if (textarea == NULL)
    {
        return fallback;
    }

    const char *text = lv_textarea_get_text(textarea);
    if (text == NULL || text[0] == '\0')
    {
        return fallback;
    }

    float value = atof(text);
    if (value < min_value)
    {
        value = min_value;
    }
    if (value > max_value)
    {
        value = max_value;
    }
    return value;
}

static long read_dropdown_baud(lv_obj_t *dropdown, long fallback)
{
    if (dropdown == NULL)
    {
        return fallback;
    }

    char buf[16];
    lv_dropdown_get_selected_str(dropdown, buf, sizeof(buf));
    long baud = atol(buf);
    return baud > 0 ? baud : fallback;
}

static void servo_set_angle_internal(int angle, bool normalize_text)
{
    servo_angle = constrain(angle, 0, 180);

    servo_control_syncing = true;

    if (servo_slider)
    {
        lv_slider_set_value(servo_slider, servo_angle, LV_ANIM_OFF);
    }

    if (servo_angle_text && normalize_text)
    {
        char angle_str[8];
        snprintf(angle_str, sizeof(angle_str), "%d", servo_angle);
        lv_textarea_set_text(servo_angle_text, angle_str);
    }

    servo_control_syncing = false;
}

static void sync_persistent_inputs_from_ui(void)
{
    if (fre && lv_obj_is_valid(fre))
    {
        pwm_Freq = read_textarea_int(fre, pwm_Freq, 0, 100000);
    }

    if (duty && lv_obj_is_valid(duty))
    {
        pwm_Duty = read_textarea_int(duty, pwm_Duty, 0, 100);
    }

    if (servo_angle_text && lv_obj_is_valid(servo_angle_text))
    {
        servo_angle = read_textarea_int(servo_angle_text, servo_angle, 0, 180);
    }

    if (buzzer_volume && lv_obj_is_valid(buzzer_volume))
    {
        buzzer_volume_percent = read_textarea_float(buzzer_volume, buzzer_volume_percent, 0.0f, 100.0f);
    }

    if (uart_list && lv_obj_is_valid(uart_list))
    {
        currentBaudRate = read_dropdown_baud(uart_list, currentBaudRate);
    }

    if (wireless_uart_list && lv_obj_is_valid(wireless_uart_list))
    {
        currentBaudRate = read_dropdown_baud(wireless_uart_list, currentBaudRate);
    }
}

static bool can_process_back_navigation(void)
{
    uint32_t now = millis();
    if (now - last_back_navigation_time < 150)
    {
        return false;
    }

    last_back_navigation_time = now;
    return true;
}

void anim_cb1(void *obj, int32_t v)
{
    // 更新文本对象的位置
    lv_obj_set_x(obj, v);
}

void anim_cb2(void *obj, int32_t v)
{
    // 更新文本对象的位置
    lv_obj_set_y(obj, v);
}

void anim_end_callback()
{

    ui_Screen1_screen_init();
}

void btn1_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(1);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        pinmap_init();
    }
}

void btn2_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(2);
        lv_obj_clean(lv_scr_act());
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        power_init();
    }
}

void btn3_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (slider_update_timer)
    {
        lv_timer_del(slider_update_timer); // 删除定时器1
        slider_update_timer = NULL;        // 清空指针以避免悬空指针
    }
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(3);
        pwm_init();
    }
}

void btn4_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (slider_update_timer)
    {
        lv_timer_del(slider_update_timer); // 删除定时器1
        slider_update_timer = NULL;        // 清空指针以避免悬空指针
    }
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(4);
        servo_init();
    }
}

void btn5_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(5);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        uarthelper_init();
    }
}

void btn6_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(6);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        i2c_init();
    }
}

void btn7_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(7);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        spi_init();
    }
}

void btn8_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(8);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        voltmeter_init();
    }
}

void btn9_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(9);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        DSO_init();
    }
}

void btn10_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(10);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 删除定时器1
            slider_update_timer = NULL;        // 清空指针以避免悬空指针
        }
        wirelessuart_init();
    }
}

void btn11_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(11);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 鍒犻櫎瀹氭椂鍣?
            slider_update_timer = NULL;        // 娓呯┖鎸囬拡浠ラ伩鍏嶆偓绌烘寚閽?
        }
        FREcount_init();
    }
}

void btn12_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(12);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer); // 閸掔娀娅庣€规碍妞傞崳?
            slider_update_timer = NULL;        // 濞撳懐鈹栭幐鍥嫛娴犮儵浼╅崗宥嗗亾缁岀儤瀵氶柦?
        }
        game2048_init();
    }
}

void btn13_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(13);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer);
            slider_update_timer = NULL;
        }
        settings_init();
    }
}

void btn14_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        capture_menu_state_before_navigation(14);
        if (slider_update_timer)
        {
            lv_timer_del(slider_update_timer);
            slider_update_timer = NULL;
        }
        readme_init();
    }
}

void poweronbtn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        i++;
        if (i % 2 == 1)
        {
            digitalWrite(1, HIGH);
            lv_obj_set_style_text_color(poweron_label, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            digitalWrite(1, LOW);
            lv_obj_set_style_text_color(poweron_label, lv_color_hex(0xFF0000), 0);
        }
    }
}

void pwm_btn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        pwm_Freq = read_textarea_int(fre, pwm_Freq, 0, 100000);
        pwm_Duty = read_textarea_int(duty, pwm_Duty, 0, 100);
        i++;
        if (i % 2 == 1)
        {
            pwm_flag = 1;
            lv_obj_set_style_bg_color(pwm_btn, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            pwm_flag = 0;
            lv_obj_set_style_bg_color(pwm_btn, lv_color_hex(0xFF0000), 0);
        }
        save_persistent_settings();
    }
}

void i2conbtn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        if (i2cscan_flag == 0)
        {
            i2cscan_flag = 1;
            lv_obj_set_style_bg_color(i2con, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            i2cscan_flag = 0;
            lv_obj_set_style_bg_color(i2con, lv_color_hex(0xFF0000), 0);
        }
    }
}

void uart_btn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        if (uart_helper_flag == 0)
        {
            uart_helper_flag = 1;
            lv_obj_set_style_bg_color(uart_btn, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            uart_helper_flag = 0;
            lv_obj_set_style_bg_color(uart_btn, lv_color_hex(0xFF0000), 0);
        }
    }
}

void wireless_uart_btn_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        i++;
        if (i % 2 == 1)
        {
            BluetoothSerial_flag = 1;
            lv_obj_set_style_bg_color(wireless_uart_btn, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            BluetoothSerial_flag = 0;
            lv_obj_set_style_bg_color(wireless_uart_btn, lv_color_hex(0xFF0000), 0);
        }
    }
}

void VUPbtn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        mcp4107_flag = 2;
    }
}

void VDOWNbtn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        mcp4107_flag = 3;
    }
}

void V11btn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        mcp4107_target_value = power_preset_11v;
        mcp4107_flag = 1;
    }
}

void V5btn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        mcp4107_target_value = power_preset_5v;
        mcp4107_flag = 1;
    }
}

void V3btn_event_cb(lv_event_t *e)
{

    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        mcp4107_target_value = power_preset_3v3;
        mcp4107_flag = 1;
    }
}

void spiconbtn_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        if (spi_bridge_flag == 0)
        {
            spi_bridge_flag = 1;
            lv_obj_set_style_bg_color(spicon, lv_color_hex(0x00FF7F), 0);
        }
        else
        {
            spi_bridge_flag = 0;
            lv_obj_set_style_bg_color(spicon, lv_color_hex(0xFF0000), 0);
        }
    }
}

void save_11v_preset_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        int old_value = power_preset_11v;
        power_preset_11v = read_textarea_int(power_value_11v, power_preset_11v, 1, 126);

        char value_str[8];
        snprintf(value_str, sizeof(value_str), "%d", power_preset_11v);
        lv_textarea_set_text(power_value_11v, value_str);

        if (mcp4107_target_value == old_value)
        {
            mcp4107_target_value = power_preset_11v;
        }
        save_persistent_settings();
    }
}

void save_5v_preset_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        int old_value = power_preset_5v;
        power_preset_5v = read_textarea_int(power_value_5v, power_preset_5v, 1, 126);

        char value_str[8];
        snprintf(value_str, sizeof(value_str), "%d", power_preset_5v);
        lv_textarea_set_text(power_value_5v, value_str);

        if (mcp4107_target_value == old_value)
        {
            mcp4107_target_value = power_preset_5v;
        }
        save_persistent_settings();
    }
}

void save_3v3_preset_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        int old_value = power_preset_3v3;
        power_preset_3v3 = read_textarea_int(power_value_3v3, power_preset_3v3, 1, 126);

        char value_str[8];
        snprintf(value_str, sizeof(value_str), "%d", power_preset_3v3);
        lv_textarea_set_text(power_value_3v3, value_str);

        if (mcp4107_target_value == old_value)
        {
            mcp4107_target_value = power_preset_3v3;
        }
        save_persistent_settings();
    }
}

void save_default_preset_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        power_boot_preset = read_textarea_int(power_value_default, power_boot_preset, 1, 126);

        char value_str[8];
        snprintf(value_str, sizeof(value_str), "%d", power_boot_preset);
        lv_textarea_set_text(power_value_default, value_str);
        save_persistent_settings();
    }
}

void buzzer_apply_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        buzzer_volume_percent = read_textarea_float(buzzer_volume, buzzer_volume_percent, 0.0f, 100.0f);
        save_persistent_settings();
    }
}

void settings_open_event_cb(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    if (event_code == LV_EVENT_CLICKED)
    {
        settings_init();
    }
}

void keyboard_event_handler(lv_event_t *e)
{

    lv_event_code_t code = lv_event_get_code(e); /* 获取事件类型 */
    lv_obj_t *target = lv_event_get_target(e);   /* 获取触发源 */
}

void fretext_event_handler(lv_event_t *e)
{

    // 显示键盘
    lv_obj_clear_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
    if (buzzer_keyboard)
    {
        lv_obj_add_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (power_keyboard)
    {
        lv_obj_add_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (servo_keyboard)
    {
        lv_obj_add_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

void dutytext_event_handler(lv_event_t *e)
{

    // 显示键盘
    lv_obj_clear_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
    if (buzzer_keyboard)
    {
        lv_obj_add_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (power_keyboard)
    {
        lv_obj_add_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (servo_keyboard)
    {
        lv_obj_add_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

void buzzertext_event_handler(lv_event_t *e)
{
    if (buzzer_keyboard)
    {
        lv_keyboard_set_textarea(buzzer_keyboard, buzzer_volume);
        lv_obj_clear_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (fre_keyboard)
    {
        lv_obj_add_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (duty_keyboard)
    {
        lv_obj_add_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (power_keyboard)
    {
        lv_obj_add_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (servo_keyboard)
    {
        lv_obj_add_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

void power_value_text_event_handler(lv_event_t *e)
{
    lv_obj_t *target = lv_event_get_target(e);
    if (power_keyboard)
    {
        lv_keyboard_set_textarea(power_keyboard, target);
        lv_obj_clear_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (fre_keyboard)
    {
        lv_obj_add_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (duty_keyboard)
    {
        lv_obj_add_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (buzzer_keyboard)
    {
        lv_obj_add_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (servo_keyboard)
    {
        lv_obj_add_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

void servo_angle_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_CLICKED)
    {
        if (servo_keyboard)
        {
            lv_keyboard_set_textarea(servo_keyboard, servo_angle_text);
            lv_obj_clear_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
        }
        if (fre_keyboard)
        {
            lv_obj_add_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
        }
        if (duty_keyboard)
        {
            lv_obj_add_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
        }
        if (buzzer_keyboard)
        {
            lv_obj_add_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
        }
        if (power_keyboard)
        {
            lv_obj_add_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (servo_control_syncing || servo_angle_text == NULL)
    {
        return;
    }

    if (code == LV_EVENT_VALUE_CHANGED)
    {
        const char *text = lv_textarea_get_text(servo_angle_text);
        if (text && text[0] != '\0')
        {
            servo_angle = constrain(atoi(text), 0, 180);
            servo_control_syncing = true;
            if (servo_slider)
            {
                lv_slider_set_value(servo_slider, servo_angle, LV_ANIM_OFF);
            }
            servo_control_syncing = false;
        }
    }

    if (code == LV_EVENT_READY || code == LV_EVENT_DEFOCUSED)
    {
        servo_set_angle_internal(read_textarea_int(servo_angle_text, servo_angle, 0, 180), true);
    }
}

void servo_slider_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && !servo_control_syncing)
    {
        servo_set_angle_internal(lv_slider_get_value(servo_slider), true);
    }
}

void servo_minus_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        servo_set_angle_internal(servo_angle - 1, true);
    }
}

void servo_plus_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        servo_set_angle_internal(servo_angle + 1, true);
    }
}

void servo_preset_0_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        servo_set_angle_internal(0, true);
    }
}

void servo_preset_center_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        servo_set_angle_internal(90, true);
    }
}

void servo_preset_180_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        servo_set_angle_internal(180, true);
    }
}

void clear_keyboard_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e); /* 获取事件类型 */
    lv_obj_t *target = lv_event_get_target(e);   /* 获取触发源 */
    if (code == LV_EVENT_VALUE_CHANGED)
    {
        /* 获取键盘按钮索引 */
        uint16_t id = lv_btnmatrix_get_selected_btn(target);
        /* 获取按钮文本 */
        const char *txt = lv_btnmatrix_get_btn_text(target, id);
        if (strcmp(txt, LV_SYMBOL_KEYBOARD) == 0) /* 判断是不是键盘图标被按下 */
        {
            if (fre_keyboard)
            {
                lv_obj_add_flag(fre_keyboard, LV_OBJ_FLAG_HIDDEN);
            }
            if (duty_keyboard)
            {
                lv_obj_add_flag(duty_keyboard, LV_OBJ_FLAG_HIDDEN);
            }
            if (buzzer_keyboard)
            {
                lv_obj_add_flag(buzzer_keyboard, LV_OBJ_FLAG_HIDDEN);
            }
            if (power_keyboard)
            {
                lv_obj_add_flag(power_keyboard, LV_OBJ_FLAG_HIDDEN);
            }
            if (servo_keyboard)
            {
                lv_obj_add_flag(servo_keyboard, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

// 滑动条的事件回调
void slider_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_VALUE_CHANGED || menu_slider_syncing)
    {
        return;
    }

    int value = lv_slider_get_value(slider); // 获取滑动条的值
    switch (14 - value)
    {
    case 1:
        lv_group_focus_obj(btn1);
        break;
    case 2:
        lv_group_focus_obj(btn2);
        break;
    case 3:
        lv_group_focus_obj(btn3);
        break;
    case 4:
        lv_group_focus_obj(btn4);
        break;
    case 5:
        lv_group_focus_obj(btn5);
        break;
    case 6:
        lv_group_focus_obj(btn6);
        break;
    case 7:
        lv_group_focus_obj(btn7);
        break;
    case 8:
        lv_group_focus_obj(btn8);
        break;
    case 9:
        lv_group_focus_obj(btn9);
        break;
    case 10:
        lv_group_focus_obj(btn10);
        break;
    case 11:
        lv_group_focus_obj(btn11);
        break;
    case 12:
        lv_group_focus_obj(btn12);
        break;
    case 13:
        lv_group_focus_obj(btn13);
        break;
    case 14:
        lv_group_focus_obj(btn14);
        break;
    default:
        break;
    }
}

void event_handler_back(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_get_act(); // 获取当前激活的输入设备
    if (indev)
    {
        lv_point_t touch_point;
        lv_indev_get_point(indev, &touch_point); // 获取触摸点
        if (code == LV_EVENT_PRESSED)
        {
            touch_start_x = touch_point.x;
        }
        else if (code == LV_EVENT_RELEASED)
        {
            int32_t delta_x = touch_point.x - touch_start_x; // 检测向左滑动
            if (abs(delta_x) > SWIPE_THRESHOLD && delta_x > 0)
            {
                if (!can_process_back_navigation())
                {
                    return;
                }
                ina266_flag = 0;
                mcp4107_flag = 0;
                pwm_flag = 0;
                servo_flag = 0;
                i2cscan_flag = 0;
                spi_bridge_flag = 0;
                uart_helper_flag = 0;
                DSO_flag = 0;
                BluetoothSerial_flag = 0;
                FREcount_flag = 0;
                digitalWrite(1, LOW);
                if (updatelabel_timer1)
                {
                    lv_timer_del(updatelabel_timer1); // 删除定时器1
                    updatelabel_timer1 = NULL;        // 清空指针以避免悬空指针
                }
                if (updatelabel_timer2)
                {
                    lv_timer_del(updatelabel_timer2); // 删除定时器1
                    updatelabel_timer2 = NULL;        // 清空指针以避免悬空指针
                }
                if (updatelabel_timer3)
                {
                    lv_timer_del(updatelabel_timer3); // 删除定时器1
                    updatelabel_timer3 = NULL;        // 清空指针以避免悬空指针
                }
                if (adddata_timer)
                {
                    lv_timer_del(adddata_timer); // 删除定时器2
                    adddata_timer = NULL;        // 清空指针以避免悬空指针
                }
                if (adddata_timer2)
                {
                    lv_timer_del(adddata_timer2); // 删除定时器2
                    adddata_timer2 = NULL;        // 清空指针以避免悬空指针
                }

                if (DSO_update_timer1)
                {
                    lv_timer_del(DSO_update_timer1); // 删除定时器2
                    DSO_update_timer1 = NULL;        // 清空指针以避免悬空指针
                }

                if (DSO_update_timer2)
                {
                    lv_timer_del(DSO_update_timer2); // 删除定时器2
                    DSO_update_timer2 = NULL;        // 清空指针以避免悬空指针
                }

                if (DSO_update_timer3)
                {
                    lv_timer_del(DSO_update_timer3); // 删除定时器2
                    DSO_update_timer3 = NULL;        // 清空指针以避免悬空指针
                }
                if (slider_update_timer)
                {
                    lv_timer_del(slider_update_timer); // 删除定时器1
                    slider_update_timer = NULL;        // 清空指针以避免悬空指针
                }
                if (FRE_label_update_timer)
                {
                    lv_timer_del(FRE_label_update_timer); // 删除定时器1
                    FRE_label_update_timer = NULL;        // 清空指针以避免悬空指针
                }
                sync_persistent_inputs_from_ui();
                save_persistent_settings();
                ui_Screen1_screen_init();
            }
        }
    }
}

void longpress_event_handler_back(lv_event_t *e)
{
    if (!can_process_back_navigation())
    {
        return;
    }
    ina266_flag = 0;
    mcp4107_flag = 0;
    pwm_flag = 0;
    servo_flag = 0;
    i2cscan_flag = 0;
    spi_bridge_flag = 0;
    uart_helper_flag = 0;
    DSO_flag = 0;
    BluetoothSerial_flag = 0;
    FREcount_flag = 0;
    digitalWrite(1, LOW);
    if (updatelabel_timer1)
    {
        lv_timer_del(updatelabel_timer1); // 删除定时器1
        updatelabel_timer1 = NULL;        // 清空指针以避免悬空指针
    }
    if (updatelabel_timer2)
    {
        lv_timer_del(updatelabel_timer2); // 删除定时器1
        updatelabel_timer2 = NULL;        // 清空指针以避免悬空指针
    }
    if (updatelabel_timer3)
    {
        lv_timer_del(updatelabel_timer3); // 删除定时器1
        updatelabel_timer3 = NULL;        // 清空指针以避免悬空指针
    }
    if (adddata_timer)
    {
        lv_timer_del(adddata_timer); // 删除定时器2
        adddata_timer = NULL;        // 清空指针以避免悬空指针
    }
    if (adddata_timer2)
    {
        lv_timer_del(adddata_timer2); // 删除定时器2
        adddata_timer2 = NULL;        // 清空指针以避免悬空指针
    }

    if (DSO_update_timer1)
    {
        lv_timer_del(DSO_update_timer1); // 删除定时器2
        DSO_update_timer1 = NULL;        // 清空指针以避免悬空指针
    }
    if (DSO_update_timer2)
    {
        lv_timer_del(DSO_update_timer2); // 删除定时器2
        DSO_update_timer2 = NULL;        // 清空指针以避免悬空指针
    }
    if (DSO_update_timer3)
    {
        lv_timer_del(DSO_update_timer3); // 删除定时器2
        DSO_update_timer3 = NULL;        // 清空指针以避免悬空指针
    }
    if (slider_update_timer)
    {
        lv_timer_del(slider_update_timer); // 删除定时器1
        slider_update_timer = NULL;        // 清空指针以避免悬空指针
    }
    if (FRE_label_update_timer)
    {
        lv_timer_del(FRE_label_update_timer); // 删除定时器1
        FRE_label_update_timer = NULL;        // 清空指针以避免悬空指针
    }
    sync_persistent_inputs_from_ui();
    save_persistent_settings();
    ui_Screen1_screen_init();
}

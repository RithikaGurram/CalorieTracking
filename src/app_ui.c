/**
 * @file app_ui.c
 * @brief LVGL UI implementation for calorie tracker
 */

#include "app_ui.h"
#include "tal_api.h"
#include "tal_log.h"
#include "lvgl.h"
#include "lv_vendor.h"
#include "lv_port_disp.h"

/***********************************************************
 * Variables
 ***********************************************************/
static THREAD_HANDLE sg_ui_thread = NULL;
static lv_obj_t *sg_title_label = NULL;
static lv_obj_t *sg_status_label = NULL;
static lv_obj_t *sg_food_label = NULL;
static lv_obj_t *sg_calories_label = NULL;
static lv_obj_t *sg_protein_label = NULL;
static lv_obj_t *sg_carbs_label = NULL;
static lv_obj_t *sg_fats_label = NULL;
static lv_obj_t *sg_fiber_label = NULL;

/***********************************************************
 * UI Thread
 ***********************************************************/
static void __ui_thread_cb(void *arg)
{
    (void)arg;

    // Initialize LVGL with display
    lv_vendor_init(DISPLAY_NAME);
    lv_vendor_start(THREAD_PRIO_0, 1024 * 8);

    // Create UI elements
    lv_vendor_disp_lock();
    
    // Create main screen
    lv_obj_t *screen = lv_obj_create(lv_scr_act());
    lv_obj_set_size(screen, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x1a1a1a), LV_PART_MAIN);

    // Title
    sg_title_label = lv_label_create(screen);
    lv_label_set_text(sg_title_label, "CALORIE TRACKER");
    lv_obj_set_style_text_color(sg_title_label, lv_color_hex(0x00ff00), LV_PART_MAIN);
    lv_obj_set_style_text_font(sg_title_label, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(sg_title_label, LV_ALIGN_TOP_MID, 0, 10);

    // Status label
    sg_status_label = lv_label_create(screen);
    lv_label_set_text(sg_status_label, "Ready - Press button");
    lv_obj_set_style_text_color(sg_status_label, lv_color_hex(0xffff00), LV_PART_MAIN);
    lv_obj_align(sg_status_label, LV_ALIGN_TOP_MID, 0, 40);

    // Results area
    int y_offset = 80;
    
    sg_food_label = lv_label_create(screen);
    lv_label_set_text(sg_food_label, "");
    lv_obj_set_style_text_color(sg_food_label, lv_color_hex(0xffffff), LV_PART_MAIN);
    lv_obj_set_style_text_font(sg_food_label, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_align(sg_food_label, LV_ALIGN_TOP_LEFT, 20, y_offset);

    sg_calories_label = lv_label_create(screen);
    lv_label_set_text(sg_calories_label, "");
    lv_obj_set_style_text_color(sg_calories_label, lv_color_hex(0x00ffff), LV_PART_MAIN);
    lv_obj_align(sg_calories_label, LV_ALIGN_TOP_LEFT, 20, y_offset + 40);

    sg_protein_label = lv_label_create(screen);
    lv_label_set_text(sg_protein_label, "");
    lv_obj_set_style_text_color(sg_protein_label, lv_color_hex(0xff8800), LV_PART_MAIN);
    lv_obj_align(sg_protein_label, LV_ALIGN_TOP_LEFT, 20, y_offset + 70);

    sg_carbs_label = lv_label_create(screen);
    lv_label_set_text(sg_carbs_label, "");
    lv_obj_set_style_text_color(sg_carbs_label, lv_color_hex(0xff8800), LV_PART_MAIN);
    lv_obj_align(sg_carbs_label, LV_ALIGN_TOP_LEFT, 20, y_offset + 100);

    sg_fats_label = lv_label_create(screen);
    lv_label_set_text(sg_fats_label, "");
    lv_obj_set_style_text_color(sg_fats_label, lv_color_hex(0xff8800), LV_PART_MAIN);
    lv_obj_align(sg_fats_label, LV_ALIGN_TOP_LEFT, 20, y_offset + 130);

    sg_fiber_label = lv_label_create(screen);
    lv_label_set_text(sg_fiber_label, "");
    lv_obj_set_style_text_color(sg_fiber_label, lv_color_hex(0xff8800), LV_PART_MAIN);
    lv_obj_align(sg_fiber_label, LV_ALIGN_TOP_LEFT, 20, y_offset + 160);

    lv_vendor_disp_unlock();

    PR_NOTICE("LVGL UI initialized");

    // Keep thread alive
    while (1) {
        tal_system_sleep(1000);
    }
}

/**
 * @brief Initialize UI module
 */
OPERATE_RET app_ui_init(void)
{
    PR_NOTICE("===========================================");
    PR_NOTICE("     CALORIE TRACKER - Initializing UI");
    PR_NOTICE("===========================================");

    THREAD_CFG_T thread_cfg = {0};
    thread_cfg.stackDepth = 1024 * 4;
    thread_cfg.priority = THREAD_PRIO_0;
    thread_cfg.thrdname = "app_ui";

    tal_thread_create_and_start(&sg_ui_thread, NULL, NULL, __ui_thread_cb, NULL, &thread_cfg);

    return OPRT_OK;
}

/**
 * @brief Display nutrition results
 */
void app_ui_show_results(nutrition_info_t *nutrition)
{
    if (!nutrition) {
        return;
    }

    PR_NOTICE("=========== NUTRITION ANALYSIS ===========");
    PR_NOTICE(" Food:    %s", nutrition->food_name);
    PR_NOTICE(" Calories: %d kcal", nutrition->calories);
    PR_NOTICE(" Protein:  %d g", nutrition->protein);
    PR_NOTICE(" Carbs:    %d g", nutrition->carbs);
    PR_NOTICE(" Fats:     %d g", nutrition->fats);
    PR_NOTICE(" Fiber:    %d g", nutrition->fiber);
    PR_NOTICE("==========================================");

    // Update LVGL labels
    if (sg_food_label) {
        lv_vendor_disp_lock();
        lv_label_set_text_fmt(sg_food_label, "Food: %s", nutrition->food_name);
        lv_label_set_text_fmt(sg_calories_label, "Calories: %d kcal", nutrition->calories);
        lv_label_set_text_fmt(sg_protein_label, "Protein: %d g", nutrition->protein);
        lv_label_set_text_fmt(sg_carbs_label, "Carbs: %d g", nutrition->carbs);
        lv_label_set_text_fmt(sg_fats_label, "Fats: %d g", nutrition->fats);
        lv_label_set_text_fmt(sg_fiber_label, "Fiber: %d g", nutrition->fiber);
        lv_vendor_disp_unlock();
    }
}

/**
 * @brief Show status message
 */
void app_ui_show_status(const char *message)
{
    if (!message) {
        return;
    }
    
    PR_NOTICE("STATUS: %s", message);

    // Update status label
    if (sg_status_label) {
        lv_vendor_disp_lock();
        lv_label_set_text(sg_status_label, message);
        lv_vendor_disp_unlock();
    }
}

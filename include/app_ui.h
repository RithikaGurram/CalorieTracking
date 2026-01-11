/**
 * @file app_ui.h
 * @brief UI module with LVGL display for calorie tracker
 */

#ifndef __APP_UI_H__
#define __APP_UI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_cloud_types.h"
#include "app_http.h"

/**
 * @brief Initialize UI module with LVGL
 * @return OPRT_OK on success
 */
OPERATE_RET app_ui_init(void);

/**
 * @brief Display nutrition results on LCD
 * @param nutrition Nutrition information to display
 */
void app_ui_show_results(nutrition_info_t *nutrition);

/**
 * @brief Show status message on LCD
 * @param message Status message to display
 */
void app_ui_show_status(const char *message);

#ifdef __cplusplus
}
#endif

#endif // __APP_UI_H__

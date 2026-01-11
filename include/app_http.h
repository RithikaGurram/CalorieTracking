/**
 * @file app_http.h
 * @brief HTTP/Gemini API module interface
 */

#ifndef __APP_HTTP_H__
#define __APP_HTTP_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_cloud_types.h"

/**
 * @brief Nutrition information structure
 */
typedef struct {
    int calories;
    int protein;   // grams
    int carbs;     // grams
    int fats;      // grams
    int fiber;     // grams
    char food_name[128];
} nutrition_info_t;

/**
 * @brief Gemini API response callback
 * @param success True if API call succeeded
 * @param nutrition Nutrition data (only valid if success==true)
 */
typedef void (*gemini_response_cb_t)(bool success, nutrition_info_t *nutrition);

/**
 * @brief Initialize HTTP module
 * @return OPRT_OK on success
 */
OPERATE_RET app_http_init(void);

/**
 * @brief Analyze food image using Gemini Vision API
 * @param jpeg_data JPEG image data
 * @param jpeg_size Size of JPEG data
 * @param callback Callback for API response
 * @return OPRT_OK if request initiated successfully
 */
OPERATE_RET app_http_analyze_food(uint8_t *jpeg_data, uint32_t jpeg_size, gemini_response_cb_t callback);

#ifdef __cplusplus
}
#endif

#endif // __APP_HTTP_H__

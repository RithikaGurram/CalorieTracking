/**
 * @file app_config.h
 * @brief Application configuration for calorie tracker
 */

#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************
 * WiFi Configuration
 ***********************************************************/
#define WIFI_SSID     "JJ Lake"
#define WIFI_PASSWORD "20220315"

/***********************************************************
 * Gemini API Configuration
 ***********************************************************/
#define GEMINI_API_KEY "AIzaSyAQ_pwVBUXJJwXi2PWCAC74Du1ijD86bFE"
#define GEMINI_API_HOST "generativelanguage.googleapis.com"
#define GEMINI_API_PORT 443
#define GEMINI_API_PATH "/v1beta/models/gemini-2.0-flash:generateContent"

/***********************************************************
 * Camera Configuration
 ***********************************************************/
// Note: CAMERA_NAME is defined by Kconfig system
#define CAMERA_WIDTH  480
#define CAMERA_HEIGHT 480
#define CAMERA_FPS    20

/***********************************************************
 * Display Configuration (from Kconfig)
 ***********************************************************/
// Note: DISPLAY_NAME is defined by Kconfig as "display"
// Don't redefine it here to avoid conflicts
#define LCD_WIDTH  480
#define LCD_HEIGHT 320

/***********************************************************
 * HTTP Configuration
 ***********************************************************/
#define HTTP_TIMEOUT_MS (30 * 1000)  // 30 seconds for Gemini API
#define MAX_RESPONSE_SIZE 2048

#ifdef __cplusplus
}
#endif

#endif // __APP_CONFIG_H__

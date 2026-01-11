/**
 * @file tuya_main.c
 * @brief Calorie tracker main application - complete implementation
 * @copyright Copyright (c) 2021-2025 Tuya Inc. All Rights Reserved.
 */

#include "tuya_cloud_types.h"
#include "tal_api.h"
#include "tal_log.h"
#include "tkl_output.h"
#include "netmgr.h"
#include "netconn_wifi.h"
#include "board_com_api.h"
#include "tdl_button_manage.h"
#include "tuya_register_center.h"
#include "tuya_tls.h"

#include "app_config.h"
#include "app_camera.h"
#include "app_http.h"
#include "app_ui.h"

/***********************************************************
 * Macros
 ***********************************************************/
// BUTTON_NAME is defined by Kconfig

/***********************************************************
 * Variables
 ***********************************************************/
static THREAD_HANDLE sg_main_thread = NULL;
static bool sg_wifi_connected = false;
static TDL_BUTTON_HANDLE sg_button_hdl = NULL;

/***********************************************************
 * Gemini API Response Handler
 ***********************************************************/
static void __gemini_response_handler(bool success, nutrition_info_t *nutrition)
{
    if (success && nutrition) {
        app_ui_show_results(nutrition);
    } else {
        app_ui_show_status("Failed to analyze food image");
    }
    
    app_ui_show_status("Ready for next capture");
}

/***********************************************************
 * Camera Capture Handler
 ***********************************************************/
static void __camera_capture_handler(uint8_t *jpeg_data, uint32_t jpeg_size)
{
    PR_NOTICE("Image captured (%u bytes), sending to Gemini API...", jpeg_size);
    app_ui_show_status("Analyzing food...");
    
    // Send to Gemini API
    OPERATE_RET rt = app_http_analyze_food(jpeg_data, jpeg_size, __gemini_response_handler);
    if (rt != OPRT_OK) {
        app_ui_show_status("Failed to send image to API");
    }
}

/***********************************************************
 * Button Click Callback
 ***********************************************************/
static void __button_callback(char *name, TDL_BUTTON_TOUCH_EVENT_E event, void *arg)
{
    (void)name;
    (void)arg;
    
    if (event != TDL_BUTTON_PRESS_SINGLE_CLICK) {
        return;  // Only handle single click
    }
    
    if (!sg_wifi_connected) {
        app_ui_show_status("Error: WiFi not connected");
        PR_WARN("Button pressed but WiFi not connected");
        return;
    }
    
    PR_NOTICE("Button pressed - capturing image...");
    app_ui_show_status("Capturing image...");
    
    OPERATE_RET rt = app_camera_capture_jpeg(__camera_capture_handler);
    if (rt != OPRT_OK) {
        app_ui_show_status("Failed to capture image");
        PR_ERR("Failed to trigger capture: %d", rt);
    }
}

/***********************************************************
 * WiFi Status Callback
 ***********************************************************/
static OPERATE_RET __wifi_status_callback(void *data)
{
    netmgr_status_e status = *(netmgr_status_e *)data;
    
    if (status == NETMGR_LINK_UP) {
        PR_NOTICE("✓ WiFi connected!");
        sg_wifi_connected = true;
        app_ui_show_status("WiFi connected - Ready!");
    } else {
        PR_NOTICE("✗ WiFi disconnected");
        sg_wifi_connected = false;
        app_ui_show_status("WiFi disconnected");
    }
    
    return OPRT_OK;
}

/***********************************************************
 * Main Application Thread
 ***********************************************************/
static void __main_thread(void *arg)
{
    (void)arg;
    
    PR_NOTICE("Initializing calorie tracker components...");
    
    // Register board hardware first (required for camera/button/display)
    board_register_hardware();
    PR_NOTICE("Board hardware registered");
    
    // Initialize camera
    OPERATE_RET rt = app_camera_init();
    if (rt != OPRT_OK) {
        PR_ERR("Failed to initialize camera: %d", rt);
        return;
    }
    
    // Initialize HTTP/Gemini API
    app_http_init();
    
    // Initialize UI
    app_ui_init();
    
    // Initialize button
    TDL_BUTTON_CFG_T button_cfg = {0};
    button_cfg.long_start_valid_time = 3000;
    button_cfg.long_keep_timer = 1000;
    button_cfg.button_debounce_time = 50;
    
    rt = tdl_button_create(BUTTON_NAME, &button_cfg, &sg_button_hdl);
    if (rt == OPRT_OK) {
        tdl_button_event_register(sg_button_hdl, TDL_BUTTON_PRESS_SINGLE_CLICK, __button_callback);
        PR_NOTICE("Button initialized - press to capture");
    } else {
        PR_WARN("Button init failed (%d) - app will run without button", rt);
        sg_button_hdl = NULL;
    }
    
    PR_NOTICE("All components initialized successfully");
    app_ui_show_status("Ready - Press button to capture");
    
    // Main loop - just keep thread alive
    while (1) {
        tal_system_sleep(5000);
        
        // Periodic status check
        int sram_free = tal_system_get_free_heap_size();
        PR_DEBUG("Free SRAM: %d bytes, WiFi: %s", sram_free, sg_wifi_connected ? "Connected" : "Disconnected");
    }
}

/***********************************************************
 * User Main
 ***********************************************************/
void user_main(void)
{
    // Initialize logging
    tal_log_init(TAL_LOG_LEVEL_DEBUG, 1024, (TAL_LOG_OUTPUT_CB)tkl_log_output);
    
    PR_NOTICE("===========================================");
    PR_NOTICE("  CALORIE TRACKER - Food Analysis System  ");
    PR_NOTICE("===========================================");
    PR_NOTICE("Project:         %s v%s", PROJECT_NAME, PROJECT_VERSION);
    PR_NOTICE("TuyaOpen:        %s", OPEN_VERSION);
    PR_NOTICE("Platform:        %s / %s", PLATFORM_CHIP, PLATFORM_BOARD);
    PR_NOTICE("Gemini API:      %s", GEMINI_API_HOST);
    PR_NOTICE("===========================================");
    
    // Initialize system services
    tal_kv_init(&(tal_kv_cfg_t){
        .seed = "calorie_tracker1",
        .key = "ct_secure_key_01",
    });
    tal_sw_timer_init();
    tal_workq_init();
    
    // Initialize TLS for HTTPS support
    tuya_tls_init();
    tuya_register_center_init();
    
    // Subscribe to WiFi status events
    tal_event_subscribe(EVENT_LINK_STATUS_CHG, "calorie_tracker", __wifi_status_callback, SUBSCRIBE_TYPE_NORMAL);
    
    // Initialize network
    netmgr_init(NETCONN_WIFI);
    
    // Connect to WiFi
    netconn_wifi_info_t wifi_info = {0};
    strncpy(wifi_info.ssid, WIFI_SSID, sizeof(wifi_info.ssid) - 1);
    strncpy(wifi_info.pswd, WIFI_PASSWORD, sizeof(wifi_info.pswd) - 1);
    netmgr_conn_set(NETCONN_WIFI, NETCONN_CMD_SSID_PSWD, &wifi_info);
    PR_NOTICE("Connecting to WiFi: %s...", WIFI_SSID);
    
    // Create main thread
    THREAD_CFG_T thread_cfg = {0};
    thread_cfg.stackDepth = 1024 * 8;  // 8KB stack for HTTP operations
    thread_cfg.priority = THREAD_PRIO_2;
    thread_cfg.thrdname = "calorie_tracker";
    tal_thread_create_and_start(&sg_main_thread, NULL, NULL, __main_thread, NULL, &thread_cfg);
}

/***********************************************************
 * Platform Entry Points
 ***********************************************************/
#if OPERATING_SYSTEM == SYSTEM_LINUX
void main(int argc, char *argv[])
{
    user_main();
    while (1) {
        tal_system_sleep(1000);
    }
}
#else

static THREAD_HANDLE ty_app_thread = NULL;

static void tuya_app_thread(void *arg)
{
    user_main();
    tal_thread_delete(ty_app_thread);
    ty_app_thread = NULL;
}

void tuya_app_main(void)
{
    THREAD_CFG_T thrd_param = {1024 * 4, 4, "tuya_app_main", 0};
    tal_thread_create_and_start(&ty_app_thread, NULL, NULL, tuya_app_thread, NULL, &thrd_param);
}
#endif

/**
 * @file app_camera.c
 * @brief Camera module for JPEG image capture
 */

#include "app_camera.h"
#include "app_config.h"
#include "tal_api.h"
#include "tal_log.h"
#include "tdl_camera_manage.h"
#include <string.h>

/***********************************************************
 * Macros
 ***********************************************************/
#define MAX_JPEG_SIZE (100 * 1024)  // 100KB max JPEG size

/***********************************************************
 * Variables
 ***********************************************************/
static TDL_CAMERA_HANDLE_T sg_camera_hdl = NULL;
static app_camera_capture_cb_t sg_capture_callback = NULL;
static uint8_t *sg_jpeg_buffer = NULL;
static uint32_t sg_jpeg_size = 0;
static MUTEX_HANDLE sg_capture_mutex = NULL;
static bool sg_capture_pending = false;

/***********************************************************
 * JPEG Frame Callback
 ***********************************************************/
static OPERATE_RET __jpeg_frame_callback(TDL_CAMERA_HANDLE_T hdl, TDL_CAMERA_FRAME_T *frame)
{
    if (!frame || !sg_capture_pending) {
        return OPRT_OK;
    }

    // Lock mutex
    tal_mutex_lock(sg_capture_mutex);

    if (sg_jpeg_buffer && frame->data && frame->data_len > 0) {
        // Copy JPEG data
        sg_jpeg_size = frame->data_len < MAX_JPEG_SIZE ? frame->data_len : MAX_JPEG_SIZE;
        memcpy(sg_jpeg_buffer, frame->data, sg_jpeg_size);
        
        PR_NOTICE("JPEG captured: %u bytes", sg_jpeg_size);
        
        // Call user callback
        if (sg_capture_callback) {
            sg_capture_callback(sg_jpeg_buffer, sg_jpeg_size);
        }
        
        sg_capture_pending = false;
    }

    tal_mutex_unlock(sg_capture_mutex);
    return OPRT_OK;
}

/***********************************************************
 * YUV Frame Callback (unused for calorie tracker)
 ***********************************************************/
static OPERATE_RET __yuv_frame_callback(TDL_CAMERA_HANDLE_T hdl, TDL_CAMERA_FRAME_T *frame)
{
    // Not used - we only need JPEG
    return OPRT_OK;
}

/**
 * @brief Initialize camera module
 */
OPERATE_RET app_camera_init(void)
{
    OPERATE_RET rt;

    PR_NOTICE("Initializing camera for JPEG capture...");

    // Create mutex
    rt = tal_mutex_create_init(&sg_capture_mutex);
    if (OPRT_OK != rt) {
        PR_ERR("Failed to create mutex: %d", rt);
        return rt;
    }

    // Allocate JPEG buffer
    sg_jpeg_buffer = tal_malloc(MAX_JPEG_SIZE);
    if (!sg_jpeg_buffer) {
        PR_ERR("Failed to allocate JPEG buffer");
        tal_mutex_release(sg_capture_mutex);
        return OPRT_MALLOC_FAILED;
    }

    // Find camera device
    sg_camera_hdl = tdl_camera_find_dev(CAMERA_NAME);
    if (!sg_camera_hdl) {
        PR_ERR("Camera device not found");
        tal_free(sg_jpeg_buffer);
        tal_mutex_release(sg_capture_mutex);
        return OPRT_NOT_FOUND;
    }

    // Configure camera for JPEG output
    TDL_CAMERA_CFG_T cfg = {
        .fps = CAMERA_FPS,
        .width = CAMERA_WIDTH,
        .height = CAMERA_HEIGHT,
        .out_fmt = TDL_CAMERA_FMT_JPEG_YUV422_BOTH,
        .encoded_quality.jpeg_cfg = {
            .enable = 1,
            .max_size = 50,  // JPEG quality
            .min_size = 20
        },
        .get_frame_cb = __yuv_frame_callback,
        .get_encoded_frame_cb = __jpeg_frame_callback
    };

    rt = tdl_camera_dev_open(sg_camera_hdl, &cfg);
    if (OPRT_OK != rt) {
        PR_ERR("Failed to open camera: %d", rt);
        tal_free(sg_jpeg_buffer);
        tal_mutex_release(sg_capture_mutex);
        return rt;
    }

    PR_NOTICE("Camera initialized successfully");
    return OPRT_OK;
}

/**
 * @brief Deinitialize camera module
 */
OPERATE_RET app_camera_deinit(void)
{
    if (sg_camera_hdl) {
        tdl_camera_dev_close(sg_camera_hdl);
        sg_camera_hdl = NULL;
    }

    if (sg_jpeg_buffer) {
        tal_free(sg_jpeg_buffer);
        sg_jpeg_buffer = NULL;
    }

    if (sg_capture_mutex) {
        tal_mutex_release(sg_capture_mutex);
        sg_capture_mutex = NULL;
    }

    PR_NOTICE("Camera deinitialized");
    return OPRT_OK;
}

/**
 * @brief Capture a JPEG image
 */
OPERATE_RET app_camera_capture_jpeg(app_camera_capture_cb_t callback)
{
    if (!sg_camera_hdl || !callback) {
        return OPRT_INVALID_PARM;
    }

    tal_mutex_lock(sg_capture_mutex);
    
    if (sg_capture_pending) {
        tal_mutex_unlock(sg_capture_mutex);
        PR_WARN("Capture already in progress");
        return OPRT_COM_ERROR;
    }

    sg_capture_callback = callback;
    sg_capture_pending = true;
    
    tal_mutex_unlock(sg_capture_mutex);
    
    PR_NOTICE("JPEG capture triggered");
    return OPRT_OK;
}

/**
 * @file app_camera.h
 * @brief Camera module for JPEG capture
 */

#ifndef __APP_CAMERA_H__
#define __APP_CAMERA_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "tuya_cloud_types.h"

/**
 * @brief Captured JPEG image callback
 * @param jpeg_data Pointer to JPEG data
 * @param jpeg_size Size of JPEG data in bytes
 */
typedef void (*app_camera_capture_cb_t)(uint8_t *jpeg_data, uint32_t jpeg_size);

/**
 * @brief Initialize camera module
 * @return OPRT_OK on success
 */
OPERATE_RET app_camera_init(void);

/**
 * @brief Deinitialize camera module
 * @return OPRT_OK on success
 */
OPERATE_RET app_camera_deinit(void);

/**
 * @brief Capture a JPEG image
 * @param callback Function to call when capture completes
 * @return OPRT_OK on success
 */
OPERATE_RET app_camera_capture_jpeg(app_camera_capture_cb_t callback);

#ifdef __cplusplus
}
#endif

#endif // __APP_CAMERA_H__

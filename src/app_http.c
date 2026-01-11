/**
 * @file app_http.c
 * @brief Gemini Vision API integration for food analysis
 */

#include "app_http.h"
#include "app_config.h"
#include "tal_api.h"
#include "tal_log.h"
#include "http_client_interface.h"
#include "cJSON.h"
#include "iotdns.h"
#include <string.h>
#include <stdio.h>

/***********************************************************
 * Base64 Encoding
 ***********************************************************/
static const char base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static char* base64_encode(const uint8_t *data, size_t input_length, size_t *output_length)
{
    *output_length = 4 * ((input_length + 2) / 3);
    char *encoded = tal_malloc(*output_length + 1);
    if (!encoded) return NULL;

    size_t i, j;
    for (i = 0, j = 0; i < input_length;) {
        uint32_t octet_a = i < input_length ? data[i++] : 0;
        uint32_t octet_b = i < input_length ? data[i++] : 0;
        uint32_t octet_c = i < input_length ? data[i++] : 0;
        uint32_t triple = (octet_a << 16) + (octet_b << 8) + octet_c;

        encoded[j++] = base64_chars[(triple >> 18) & 0x3F];
        encoded[j++] = base64_chars[(triple >> 12) & 0x3F];
        encoded[j++] = base64_chars[(triple >> 6) & 0x3F];
        encoded[j++] = base64_chars[triple & 0x3F];
    }

    for (i = 0; i < (3 - input_length % 3) % 3; i++)
        encoded[*output_length - 1 - i] = '=';

    encoded[*output_length] = '\0';
    return encoded;
}

/***********************************************************
 * JSON Request Builder
 ***********************************************************/
static char* build_gemini_request(const char *base64_image)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *contents = cJSON_CreateArray();
    cJSON *content = cJSON_CreateObject();
    cJSON *parts = cJSON_CreateArray();
    
    // Text prompt
    cJSON *text_part = cJSON_CreateObject();
    cJSON_AddStringToObject(text_part, "text", 
        "Analyze this food image and provide: 1) Food name, 2) Estimated calories, "
        "3) Protein in grams, 4) Carbohydrates in grams, 5) Fats in grams, 6) Fiber in grams. "
        "Respond in JSON format: {\"food_name\": \"...\", \"calories\": 0, "
        "\"protein\": 0, \"carbs\": 0, \"fats\": 0, \"fiber\": 0}");
    cJSON_AddItemToArray(parts, text_part);
    
    // Image data
    cJSON *image_part = cJSON_CreateObject();
    cJSON *inline_data = cJSON_CreateObject();
    cJSON_AddStringToObject(inline_data, "mime_type", "image/jpeg");
    cJSON_AddStringToObject(inline_data, "data", base64_image);
    cJSON_AddItemToObject(image_part, "inline_data", inline_data);
    cJSON_AddItemToArray(parts, image_part);
    
    cJSON_AddItemToObject(content, "parts", parts);
    cJSON_AddItemToArray(contents, content);
    cJSON_AddItemToObject(root, "contents", contents);
    
    char *request_body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    
    return request_body;
}

/***********************************************************
 * JSON Response Parser
 ***********************************************************/
static bool parse_gemini_response(const char *response_body, nutrition_info_t *nutrition)
{
    cJSON *root = cJSON_Parse(response_body);
    if (!root) {
        PR_ERR("Failed to parse JSON response");
        return false;
    }

    // Navigate through Gemini response structure
    cJSON *candidates = cJSON_GetObjectItem(root, "candidates");
    if (!candidates || !cJSON_IsArray(candidates)) {
        cJSON_Delete(root);
        return false;
    }

    cJSON *candidate = cJSON_GetArrayItem(candidates, 0);
    cJSON *content = cJSON_GetObjectItem(candidate, "content");
    cJSON *parts = cJSON_GetObjectItem(content, "parts");
    cJSON *part = cJSON_GetArrayItem(parts, 0);
    cJSON *text = cJSON_GetObjectItem(part, "text");
    
    if (!text || !cJSON_IsString(text)) {
        cJSON_Delete(root);
        return false;
    }

    // Strip markdown code blocks if present
    const char *json_start = text->valuestring;
    const char *json_end = json_start + strlen(json_start);
    
    // Look for ```json or ``` at start
    if (strncmp(json_start, "```json", 7) == 0) {
        json_start += 7;
        // Skip to newline
        while (*json_start && (*json_start == '\n' || *json_start == '\r' || *json_start == ' ')) {
            json_start++;
        }
    } else if (strncmp(json_start, "```", 3) == 0) {
        json_start += 3;
        while (*json_start && (*json_start == '\n' || *json_start == '\r' || *json_start == ' ')) {
            json_start++;
        }
    }
    
    // Look for ``` at end
    const char *end_marker = strstr(json_start, "```");
    if (end_marker) {
        json_end = end_marker;
    }
    
    // Create a clean JSON string
    size_t json_len = json_end - json_start;
    char *clean_json = tal_malloc(json_len + 1);
    if (!clean_json) {
        cJSON_Delete(root);
        return false;
    }
    memcpy(clean_json, json_start, json_len);
    clean_json[json_len] = '\0';

    // Parse the embedded JSON in the text response
    cJSON *nutrition_data = cJSON_Parse(clean_json);
    tal_free(clean_json);
    
    if (!nutrition_data) {
        cJSON_Delete(root);
        return false;
    }

    // Extract nutrition values
    cJSON *food_name = cJSON_GetObjectItem(nutrition_data, "food_name");
    cJSON *calories = cJSON_GetObjectItem(nutrition_data, "calories");
    cJSON *protein = cJSON_GetObjectItem(nutrition_data, "protein");
    cJSON *carbs = cJSON_GetObjectItem(nutrition_data, "carbs");
    cJSON *fats = cJSON_GetObjectItem(nutrition_data, "fats");
    cJSON *fiber = cJSON_GetObjectItem(nutrition_data, "fiber");

    if (food_name && cJSON_IsString(food_name)) {
        strncpy(nutrition->food_name, food_name->valuestring, sizeof(nutrition->food_name) - 1);
    }
    nutrition->calories = calories && cJSON_IsNumber(calories) ? calories->valueint : 0;
    nutrition->protein = protein && cJSON_IsNumber(protein) ? protein->valueint : 0;
    nutrition->carbs = carbs && cJSON_IsNumber(carbs) ? carbs->valueint : 0;
    nutrition->fats = fats && cJSON_IsNumber(fats) ? fats->valueint : 0;
    nutrition->fiber = fiber && cJSON_IsNumber(fiber) ? fiber->valueint : 0;

    cJSON_Delete(nutrition_data);
    cJSON_Delete(root);
    
    return true;
}

/***********************************************************
 * Public API
 ***********************************************************/
OPERATE_RET app_http_init(void)
{
    PR_NOTICE("HTTP module initialized");
    PR_NOTICE("Gemini API: %s", GEMINI_API_HOST);
    return OPRT_OK;
}

OPERATE_RET app_http_analyze_food(uint8_t *jpeg_data, uint32_t jpeg_size, gemini_response_cb_t callback)
{
    if (!jpeg_data || jpeg_size == 0 || !callback) {
        return OPRT_INVALID_PARM;
    }

    PR_NOTICE("Analyzing food image (%u bytes)...", jpeg_size);

    // Query TLS certificates for Gemini API domain
    uint8_t *cacert = NULL;
    uint16_t cacert_len = 0;
    OPERATE_RET rt = tuya_iotdns_query_domain_certs(GEMINI_API_HOST, &cacert, &cacert_len);
    if (rt != OPRT_OK) {
        PR_ERR("Failed to query TLS certificates: %d", rt);
        callback(false, NULL);
        return rt;
    }

    // Base64 encode the JPEG
    size_t base64_length;
    char *base64_image = base64_encode(jpeg_data, jpeg_size, &base64_length);
    if (!base64_image) {
        PR_ERR("Failed to base64 encode image");
        callback(false, NULL);
        return OPRT_MALLOC_FAILED;
    }

    // Build JSON request
    char *request_body = build_gemini_request(base64_image);
    tal_free(base64_image);
    
    if (!request_body) {
        PR_ERR("Failed to build request");
        callback(false, NULL);
        return OPRT_MALLOC_FAILED;
    }

    // Prepare HTTP request with TLS
    http_client_response_t http_response = {0};
    http_client_header_t headers[] = {
        {.key = "Content-Type", .value = "application/json"},
        {.key = "X-goog-api-key", .value = GEMINI_API_KEY}
    };

    http_client_status_t status = http_client_request(
        &(const http_client_request_t){
            .cacert = cacert,
            .cacert_len = cacert_len,
            .host = GEMINI_API_HOST,
            .port = GEMINI_API_PORT,
            .method = "POST",
            .path = GEMINI_API_PATH,
            .headers = headers,
            .headers_count = 2,
            .body = (const uint8_t *)request_body,
            .body_length = strlen(request_body),
            .timeout_ms = HTTP_TIMEOUT_MS
        },
        &http_response
    );

    tal_free(request_body);

    // Check response
    if (status != HTTP_CLIENT_SUCCESS || http_response.status_code != 200) {
        PR_ERR("HTTP request failed: status=%d, code=%d", status, http_response.status_code);
        http_client_free(&http_response);
        callback(false, NULL);
        return OPRT_COM_ERROR;
    }

    // Parse response
    nutrition_info_t nutrition = {0};
    bool parse_ok = parse_gemini_response((char *)http_response.body, &nutrition);
    
    http_client_free(&http_response);

    if (parse_ok) {
        PR_NOTICE("Analysis complete: %s, %d calories", nutrition.food_name, nutrition.calories);
        callback(true, &nutrition);
    } else {
        PR_ERR("Failed to parse nutrition data");
        callback(false, NULL);
    }

    return OPRT_OK;
}

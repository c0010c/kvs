/*
 * Common public include compatibility header.
 */
#ifndef __KINESIS_VIDEO_COMMON_INCLUDE__
#define __KINESIS_VIDEO_COMMON_INCLUDE__

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <com/amazonaws/kinesis/video/common/CommonDefs.h>
#include <com/amazonaws/kinesis/video/common/PlatformUtils.h>

#define STATUS_COMMON_PRODUCER_BASE         0x15000000
#define STATUS_INVALID_API_CALL_RETURN_JSON STATUS_COMMON_PRODUCER_BASE + 0x0000000c
#define STATUS_HMAC_GENERATION_ERROR        STATUS_COMMON_PRODUCER_BASE + 0x00000010

#define DEFAULT_REGION_ENV_VAR ((PCHAR) "AWS_DEFAULT_REGION")
#define CACERT_PATH_ENV_VAR    ((PCHAR) "AWS_KVS_CACERT_PATH")
#define DEBUG_LOG_LEVEL_ENV_VAR ((PCHAR) "AWS_KVS_LOG_LEVEL")

#ifdef CMAKE_DETECTED_CACERT_PATH
#define DEFAULT_KVS_CACERT_PATH KVS_CA_CERT_PATH
#else
#define DEFAULT_KVS_CACERT_PATH EMPTY_STRING
#endif

#define DEFAULT_AWS_REGION "us-west-2"

#define AWS_ISO_B_REGION_PREFIX     "us-isob-"
#define AWS_ISO_REGION_PREFIX       "us-iso-"
#define AWS_GOV_CLOUD_REGION_PREFIX "us-gov-"

#define MAX_REGION_NAME_LEN 128
#define MAX_JSON_TOKEN_COUNT 100

#ifdef __cplusplus
}
#endif

#endif /* __KINESIS_VIDEO_COMMON_INCLUDE__ */

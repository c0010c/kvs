#include <com/amazonaws/kinesis/video/webrtcclient/Include.h>
#include <libwebsockets.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define DEFAULT_SIGNALING_URL "ws://127.0.0.1:8080/ws"
#define DEFAULT_VIDEO_DIR     "h264SampleFrames"
#define DEFAULT_AUDIO_DIR     "opusSampleFrames"
#define VIDEO_FRAME_COUNT     1500
#define AUDIO_SAMPLE_COUNT    619
#define VIDEO_FRAME_DURATION  (40 * HUNDREDS_OF_NANOS_IN_A_MILLISECOND)
#define AUDIO_FRAME_DURATION  (20 * HUNDREDS_OF_NANOS_IN_A_MILLISECOND)
#define LOCAL_VIEWER_VIDEO_ROLLING_BUFFER_DURATION_SEC 0.2
#define LOCAL_VIEWER_VIDEO_ROLLING_BUFFER_BITRATE_BPS  (512 * 1024)
#define LOCAL_VIEWER_AUDIO_ROLLING_BUFFER_DURATION_SEC 0.2
#define LOCAL_VIEWER_AUDIO_ROLLING_BUFFER_BITRATE_BPS  (128 * 1024)
#define LOCAL_VIEWER_MEDIA_THREAD_STACK_SIZE_BYTES     (256 * 1024)
#define LOCAL_VIEWER_LWS_FD_LIMIT_PER_THREAD          16
#define MAX_EXAMPLE_DIR       768
#define MAX_EXAMPLE_PATH      1024
#define MAX_EXAMPLE_URL       1024
#define MAX_EXAMPLE_HOST      256

typedef struct PendingMessage {
    PCHAR payload;
    struct PendingMessage* next;
} PendingMessage, *PPendingMessage;

typedef struct {
    struct lws_context* wsContext;
    struct lws* wsi;
    PRtcPeerConnection peerConnection;
    PRtcRtpTransceiver videoTransceiver;
    PRtcRtpTransceiver audioTransceiver;
    pthread_mutex_t queueLock;
    pthread_t mediaThread;
    PPendingMessage messageHead;
    PPendingMessage messageTail;
    CHAR signalingUrl[MAX_EXAMPLE_URL];
    CHAR parsedUrl[MAX_EXAMPLE_URL];
    CHAR host[MAX_EXAMPLE_HOST];
    CHAR path[MAX_EXAMPLE_PATH];
    CHAR videoDir[MAX_EXAMPLE_DIR];
    CHAR audioDir[MAX_EXAMPLE_DIR];
    INT32 port;
    BOOL connected;
    volatile BOOL peerReady;
    volatile BOOL shutdown;
    BOOL mediaThreadStarted;
    UINT32 videoIndex;
    UINT32 audioIndex;
    UINT64 nextVideoSendTime;
    UINT64 nextAudioSendTime;
    UINT64 videoTimestamp;
    UINT64 audioTimestamp;
    UINT32 videoFramesSent;
    UINT32 audioFramesSent;
} ExampleContext, *PExampleContext;

static VOID usage(PCHAR programName)
{
    printf("Usage: %s [--signaling ws://127.0.0.1:8080/ws] [--video-dir h264SampleFrames] [--audio-dir opusSampleFrames]\n", programName);
}

static STATUS copyString(PCHAR dest, UINT32 destLen, PCHAR src)
{
    if (dest == NULL || src == NULL || STRLEN(src) >= destLen) {
        return STATUS_INVALID_ARG;
    }
    STRCPY(dest, src);
    return STATUS_SUCCESS;
}

static STATUS setDefaults(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;

    CHK_STATUS(copyString(context->signalingUrl, ARRAY_SIZE(context->signalingUrl), DEFAULT_SIGNALING_URL));
    CHK_STATUS(copyString(context->videoDir, ARRAY_SIZE(context->videoDir), DEFAULT_VIDEO_DIR));
    CHK_STATUS(copyString(context->audioDir, ARRAY_SIZE(context->audioDir), DEFAULT_AUDIO_DIR));
    context->videoIndex = 1;
    context->audioIndex = 0;

CleanUp:
    return retStatus;
}

static STATUS parseArgs(PExampleContext context, INT32 argc, PCHAR argv[])
{
    STATUS retStatus = STATUS_SUCCESS;
    INT32 i;

    for (i = 1; i < argc; i++) {
        if (STRCMP(argv[i], "--signaling") == 0 && i + 1 < argc) {
            CHK_STATUS(copyString(context->signalingUrl, ARRAY_SIZE(context->signalingUrl), argv[++i]));
        } else if (STRCMP(argv[i], "--video-dir") == 0 && i + 1 < argc) {
            CHK_STATUS(copyString(context->videoDir, ARRAY_SIZE(context->videoDir), argv[++i]));
        } else if (STRCMP(argv[i], "--audio-dir") == 0 && i + 1 < argc) {
            CHK_STATUS(copyString(context->audioDir, ARRAY_SIZE(context->audioDir), argv[++i]));
        } else if (STRCMP(argv[i], "--help") == 0) {
            usage(argv[0]);
            context->shutdown = TRUE;
        } else {
            usage(argv[0]);
            CHK(FALSE, STATUS_INVALID_ARG);
        }
    }

CleanUp:
    return retStatus;
}

static STATUS appendDeviceRole(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;
    UINT32 urlLen = (UINT32) STRLEN(context->signalingUrl);

    CHK(urlLen + 13 < ARRAY_SIZE(context->parsedUrl), STATUS_BUFFER_TOO_SMALL);
    STRCPY(context->parsedUrl, context->signalingUrl);

    if (STRSTR(context->parsedUrl, "role=") == NULL) {
        STRCAT(context->parsedUrl, STRCHR(context->parsedUrl, '?') == NULL ? "?role=device" : "&role=device");
    }

CleanUp:
    return retStatus;
}

static STATUS parseSignalingUrl(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;
    const CHAR* protocol = NULL;
    const CHAR* address = NULL;
    const CHAR* path = NULL;

    CHK_STATUS(appendDeviceRole(context));
    CHK(lws_parse_uri(context->parsedUrl, &protocol, &address, &context->port, &path) == 0, STATUS_INVALID_ARG);
    CHK(protocol != NULL && STRCMP((PCHAR) protocol, "ws") == 0, STATUS_INVALID_ARG);
    CHK(address != NULL && path != NULL, STATUS_INVALID_ARG);
    CHK_STATUS(copyString(context->host, ARRAY_SIZE(context->host), (PCHAR) address));
    CHK(SNPRINTF(context->path, ARRAY_SIZE(context->path), "/%s", path) > 0, STATUS_INTERNAL_ERROR);

CleanUp:
    return retStatus;
}

static PCHAR duplicateCString(PCHAR text)
{
    UINT32 len;
    PCHAR copy = NULL;

    if (text == NULL) {
        return NULL;
    }

    len = (UINT32) STRLEN(text) + 1;
    copy = (PCHAR) MEMALLOC(len);
    if (copy != NULL) {
        MEMCPY(copy, text, len);
    }
    return copy;
}

static STATUS enqueueMessage(PExampleContext context, PCHAR payload)
{
    STATUS retStatus = STATUS_SUCCESS;
    PPendingMessage message = NULL;

    CHK(context != NULL && payload != NULL, STATUS_NULL_ARG);
    message = (PPendingMessage) MEMCALLOC(1, SIZEOF(PendingMessage));
    CHK(message != NULL, STATUS_NOT_ENOUGH_MEMORY);
    message->payload = duplicateCString(payload);
    CHK(message->payload != NULL, STATUS_NOT_ENOUGH_MEMORY);

    pthread_mutex_lock(&context->queueLock);
    if (context->messageTail == NULL) {
        context->messageHead = message;
        context->messageTail = message;
    } else {
        context->messageTail->next = message;
        context->messageTail = message;
    }
    pthread_mutex_unlock(&context->queueLock);

    if (context->wsi != NULL) {
        lws_callback_on_writable(context->wsi);
    }

CleanUp:
    if (STATUS_FAILED(retStatus) && message != NULL) {
        SAFE_MEMFREE(message->payload);
        MEMFREE(message);
    }
    return retStatus;
}

static PPendingMessage dequeueMessage(PExampleContext context)
{
    PPendingMessage message;

    pthread_mutex_lock(&context->queueLock);
    message = context->messageHead;
    if (message != NULL) {
        context->messageHead = message->next;
        if (context->messageHead == NULL) {
            context->messageTail = NULL;
        }
    }
    pthread_mutex_unlock(&context->queueLock);

    return message;
}

static VOID clearMessages(PExampleContext context)
{
    PPendingMessage message;

    while ((message = dequeueMessage(context)) != NULL) {
        SAFE_MEMFREE(message->payload);
        MEMFREE(message);
    }
}

static VOID onIceCandidate(UINT64 customData, PCHAR candidateJson)
{
    PExampleContext context = (PExampleContext) customData;

    if (candidateJson != NULL) {
        CHK_LOG_ERR(enqueueMessage(context, candidateJson));
    }
}

static VOID onConnectionStateChange(UINT64 customData, RTC_PEER_CONNECTION_STATE state)
{
    PExampleContext context = (PExampleContext) customData;
    printf("peer connection state: %u\n", state);

    if (state == RTC_PEER_CONNECTION_STATE_CONNECTED) {
        context->peerReady = TRUE;
        context->nextVideoSendTime = GETTIME();
        context->nextAudioSendTime = context->nextVideoSendTime;
        context->videoTimestamp = 0;
        context->audioTimestamp = 0;
        context->videoFramesSent = 0;
        context->audioFramesSent = 0;
    } else if (state == RTC_PEER_CONNECTION_STATE_FAILED || state == RTC_PEER_CONNECTION_STATE_CLOSED ||
               state == RTC_PEER_CONNECTION_STATE_DISCONNECTED) {
        context->peerReady = FALSE;
    }
}

static STATUS setupPeerConnection(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;
    RtcConfiguration configuration;
    RtcMediaStreamTrack videoTrack;
    RtcMediaStreamTrack audioTrack;
    RtcRtpTransceiverInit transceiverInit;

    MEMSET(&configuration, 0x00, SIZEOF(configuration));
    MEMSET(&videoTrack, 0x00, SIZEOF(videoTrack));
    MEMSET(&audioTrack, 0x00, SIZEOF(audioTrack));
    MEMSET(&transceiverInit, 0x00, SIZEOF(transceiverInit));

    CHK_STATUS(createPeerConnection(&configuration, &context->peerConnection));
    CHK_STATUS(peerConnectionOnIceCandidate(context->peerConnection, (UINT64) context, onIceCandidate));
    CHK_STATUS(peerConnectionOnConnectionStateChange(context->peerConnection, (UINT64) context, onConnectionStateChange));
    CHK_STATUS(addSupportedCodec(context->peerConnection, RTC_CODEC_H264_PROFILE_42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE));
    CHK_STATUS(addSupportedCodec(context->peerConnection, RTC_CODEC_OPUS));

    videoTrack.codec = RTC_CODEC_H264_PROFILE_42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE;
    videoTrack.kind = MEDIA_STREAM_TRACK_KIND_VIDEO;
    STRCPY(videoTrack.trackId, "local-video");
    STRCPY(videoTrack.streamId, "local-stream");

    audioTrack.codec = RTC_CODEC_OPUS;
    audioTrack.kind = MEDIA_STREAM_TRACK_KIND_AUDIO;
    STRCPY(audioTrack.trackId, "local-audio");
    STRCPY(audioTrack.streamId, "local-stream");

    transceiverInit.direction = RTC_RTP_TRANSCEIVER_DIRECTION_SENDONLY;
    CHK_STATUS(addTransceiver(context->peerConnection, &videoTrack, &transceiverInit, &context->videoTransceiver));
    CHK_STATUS(configureTransceiverRollingBuffer(context->videoTransceiver, &videoTrack, LOCAL_VIEWER_VIDEO_ROLLING_BUFFER_DURATION_SEC,
                                                 LOCAL_VIEWER_VIDEO_ROLLING_BUFFER_BITRATE_BPS));
    CHK_STATUS(addTransceiver(context->peerConnection, &audioTrack, &transceiverInit, &context->audioTransceiver));
    CHK_STATUS(configureTransceiverRollingBuffer(context->audioTransceiver, &audioTrack, LOCAL_VIEWER_AUDIO_ROLLING_BUFFER_DURATION_SEC,
                                                 LOCAL_VIEWER_AUDIO_ROLLING_BUFFER_BITRATE_BPS));

CleanUp:
    return retStatus;
}

static STATUS handleOffer(PExampleContext context, PCHAR message, UINT32 messageLen)
{
    STATUS retStatus = STATUS_SUCCESS;
    RtcSessionDescriptionInit offer;
    RtcSessionDescriptionInit answer;
    UINT32 answerJsonLen = 0;
    PCHAR answerJson = NULL;

    MEMSET(&offer, 0x00, SIZEOF(offer));
    MEMSET(&answer, 0x00, SIZEOF(answer));

    if (context->peerConnection != NULL) {
        freePeerConnection(&context->peerConnection);
        context->peerConnection = NULL;
        context->videoTransceiver = NULL;
        context->audioTransceiver = NULL;
        context->peerReady = FALSE;
    }

    CHK_STATUS(setupPeerConnection(context));
    CHK_STATUS(deserializeSessionDescriptionInit(message, messageLen, &offer));
    CHK_STATUS(setRemoteDescription(context->peerConnection, &offer));
    CHK_STATUS(createAnswer(context->peerConnection, &answer));
    CHK_STATUS(setLocalDescription(context->peerConnection, &answer));

    CHK_STATUS(serializeSessionDescriptionInit(&answer, NULL, &answerJsonLen));
    answerJson = (PCHAR) MEMCALLOC(answerJsonLen, SIZEOF(CHAR));
    CHK(answerJson != NULL, STATUS_NOT_ENOUGH_MEMORY);
    CHK_STATUS(serializeSessionDescriptionInit(&answer, answerJson, &answerJsonLen));
    CHK_STATUS(enqueueMessage(context, answerJson));
    printf("sent SDP answer\n");

CleanUp:
    SAFE_MEMFREE(answerJson);
    CHK_LOG_ERR(retStatus);
    return retStatus;
}

static STATUS handleCandidate(PExampleContext context, PCHAR message, UINT32 messageLen)
{
    STATUS retStatus = STATUS_SUCCESS;
    RtcIceCandidateInit candidate;

    MEMSET(&candidate, 0x00, SIZEOF(candidate));
    CHK(context->peerConnection != NULL, STATUS_INVALID_OPERATION);
    CHK_STATUS(deserializeRtcIceCandidateInit(message, messageLen, &candidate));
    CHK_STATUS(addIceCandidate(context->peerConnection, candidate.candidate));

CleanUp:
    CHK_LOG_ERR(retStatus);
    return retStatus;
}

static STATUS readFileFrame(PCHAR path, PBYTE* ppBuffer, PUINT32 pSize)
{
    STATUS retStatus = STATUS_SUCCESS;
    FILE* fp = NULL;
    long fileSize;
    PBYTE buffer = NULL;

    fp = FOPEN(path, "rb");
    CHK(fp != NULL, STATUS_OPEN_FILE_FAILED);
    CHK(FSEEK(fp, 0, SEEK_END) == 0, STATUS_INTERNAL_ERROR);
    fileSize = FTELL(fp);
    CHK(fileSize > 0, STATUS_INTERNAL_ERROR);
    CHK(FSEEK(fp, 0, SEEK_SET) == 0, STATUS_INTERNAL_ERROR);
    buffer = (PBYTE) MEMALLOC((UINT32) fileSize);
    CHK(buffer != NULL, STATUS_NOT_ENOUGH_MEMORY);
    CHK(FREAD(buffer, 1, (UINT32) fileSize, fp) == (UINT32) fileSize, STATUS_INTERNAL_ERROR);

    *ppBuffer = buffer;
    *pSize = (UINT32) fileSize;
    buffer = NULL;

CleanUp:
    if (fp != NULL) {
        FCLOSE(fp);
    }
    SAFE_MEMFREE(buffer);
    return retStatus;
}

static BOOL h264FrameIsKeyFrame(PBYTE buffer, UINT32 size)
{
    UINT32 i;

    for (i = 0; i + 5 < size; i++) {
        if (buffer[i] == 0x00 && buffer[i + 1] == 0x00 &&
            ((buffer[i + 2] == 0x01 && (buffer[i + 3] & 0x1F) == 5) ||
             (buffer[i + 2] == 0x00 && buffer[i + 3] == 0x01 && (buffer[i + 4] & 0x1F) == 5))) {
            return TRUE;
        }
    }

    return FALSE;
}

static STATUS sendSampleFrame(PRtcRtpTransceiver transceiver, PCHAR path, BOOL video, UINT64 timestamp)
{
    STATUS retStatus = STATUS_SUCCESS;
    PBYTE buffer = NULL;
    UINT32 size = 0;
    Frame frame;

    CHK_STATUS(readFileFrame(path, &buffer, &size));
    MEMSET(&frame, 0x00, SIZEOF(frame));
    frame.version = FRAME_CURRENT_VERSION;
    frame.flags = video && h264FrameIsKeyFrame(buffer, size) ? FRAME_FLAG_KEY_FRAME : FRAME_FLAG_NONE;
    frame.decodingTs = timestamp;
    frame.presentationTs = timestamp;
    frame.duration = video ? VIDEO_FRAME_DURATION : AUDIO_FRAME_DURATION;
    frame.size = size;
    frame.frameData = buffer;

    retStatus = writeFrame(transceiver, &frame);
    if (retStatus == STATUS_SRTP_NOT_READY_YET) {
        retStatus = STATUS_SUCCESS;
    }

CleanUp:
    SAFE_MEMFREE(buffer);
    return retStatus;
}

static STATUS pumpMedia(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;
    UINT64 now = GETTIME();
    CHAR framePath[MAX_EXAMPLE_PATH];

    if (!context->peerReady || context->videoTransceiver == NULL || context->audioTransceiver == NULL) {
        return STATUS_SUCCESS;
    }

    if (now >= context->nextAudioSendTime) {
        SNPRINTF(framePath, ARRAY_SIZE(framePath), "%s/sample-%03u.opus", context->audioDir, context->audioIndex);
        CHK_STATUS(sendSampleFrame(context->audioTransceiver, framePath, FALSE, context->audioTimestamp));
        context->audioFramesSent++;
        context->audioIndex = (context->audioIndex + 1) % AUDIO_SAMPLE_COUNT;
        context->nextAudioSendTime = now + AUDIO_FRAME_DURATION;
        context->audioTimestamp += AUDIO_FRAME_DURATION;
    }

    if (now >= context->nextVideoSendTime) {
        SNPRINTF(framePath, ARRAY_SIZE(framePath), "%s/frame-%04u.h264", context->videoDir, context->videoIndex);
        CHK_STATUS(sendSampleFrame(context->videoTransceiver, framePath, TRUE, context->videoTimestamp));
        context->videoFramesSent++;
        if (context->videoFramesSent % 25 == 0) {
            printf("sent media: video=%u audio=%u videoTsMs=%" PRIu64 "\n", context->videoFramesSent, context->audioFramesSent,
                   context->videoTimestamp / HUNDREDS_OF_NANOS_IN_A_MILLISECOND);
        }
        context->videoIndex++;
        if (context->videoIndex > VIDEO_FRAME_COUNT) {
            context->videoIndex = 1;
        }
        context->nextVideoSendTime = now + VIDEO_FRAME_DURATION;
        context->videoTimestamp += VIDEO_FRAME_DURATION;
    }

CleanUp:
    CHK_LOG_ERR(retStatus);
    return retStatus;
}

static PVOID mediaThreadRoutine(PVOID args)
{
    PExampleContext context = (PExampleContext) args;

    while (!context->shutdown) {
        CHK_LOG_ERR(pumpMedia(context));
        THREAD_SLEEP(5 * HUNDREDS_OF_NANOS_IN_A_MILLISECOND);
    }

    return NULL;
}

static STATUS startMediaThread(PExampleContext context)
{
    STATUS retStatus = STATUS_SUCCESS;
    pthread_attr_t attr;
    BOOL attrInitialized = FALSE;

    CHK(pthread_attr_init(&attr) == 0, STATUS_INTERNAL_ERROR);
    attrInitialized = TRUE;
    CHK(pthread_attr_setstacksize(&attr, LOCAL_VIEWER_MEDIA_THREAD_STACK_SIZE_BYTES) == 0, STATUS_INTERNAL_ERROR);
    CHK(pthread_create(&context->mediaThread, &attr, mediaThreadRoutine, context) == 0, STATUS_INTERNAL_ERROR);
    context->mediaThreadStarted = TRUE;

CleanUp:
    if (attrInitialized) {
        pthread_attr_destroy(&attr);
    }
    return retStatus;
}

static int wsCallback(struct lws* wsi, enum lws_callback_reasons reason, void* user, void* in, size_t len)
{
    PExampleContext context = (PExampleContext) lws_context_user(lws_get_context(wsi));
    PPendingMessage message;
    UINT32 payloadLen;
    PBYTE writeBuffer;

    UNUSED_PARAM(user);

    switch (reason) {
        case LWS_CALLBACK_CLIENT_ESTABLISHED:
            context->wsi = wsi;
            context->connected = TRUE;
            printf("connected to local signaling server\n");
            break;

        case LWS_CALLBACK_CLIENT_RECEIVE:
            if (in != NULL && len > 0) {
                PCHAR payload = (PCHAR) MEMCALLOC(len + 1, SIZEOF(CHAR));
                if (payload != NULL) {
                    MEMCPY(payload, in, len);
                    if (STRSTR(payload, "\"sdp\"") != NULL) {
                        CHK_LOG_ERR(handleOffer(context, payload, (UINT32) len));
                    } else if (STRSTR(payload, "\"candidate\"") != NULL) {
                        CHK_LOG_ERR(handleCandidate(context, payload, (UINT32) len));
                    }
                    MEMFREE(payload);
                }
            }
            break;

        case LWS_CALLBACK_CLIENT_WRITEABLE:
            message = dequeueMessage(context);
            if (message != NULL) {
                payloadLen = (UINT32) STRLEN(message->payload);
                writeBuffer = (PBYTE) MEMALLOC(LWS_PRE + payloadLen);
                if (writeBuffer != NULL) {
                    MEMCPY(writeBuffer + LWS_PRE, message->payload, payloadLen);
                    if (lws_write(wsi, writeBuffer + LWS_PRE, payloadLen, LWS_WRITE_TEXT) < (INT32) payloadLen) {
                        fprintf(stderr, "failed to write signaling message\n");
                    }
                    MEMFREE(writeBuffer);
                }
                SAFE_MEMFREE(message->payload);
                MEMFREE(message);
                if (context->messageHead != NULL) {
                    lws_callback_on_writable(wsi);
                }
            }
            break;

        case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
            fprintf(stderr, "signaling connection error: %s\n", in == NULL ? "(unknown)" : (PCHAR) in);
            context->shutdown = TRUE;
            break;

        case LWS_CALLBACK_CLIENT_CLOSED:
            context->connected = FALSE;
            context->shutdown = TRUE;
            break;

        default:
            break;
    }

    return 0;
}

static struct lws_protocols protocols[] = {
    {"local-viewer-device", wsCallback, 0, 65536},
    {NULL, NULL, 0, 0},
};

int main(INT32 argc, PCHAR argv[])
{
    STATUS retStatus = STATUS_SUCCESS;
    ExampleContext context;
    struct lws_context_creation_info info;
    struct lws_client_connect_info connectInfo;

    MEMSET(&context, 0x00, SIZEOF(context));
    MEMSET(&info, 0x00, SIZEOF(info));
    MEMSET(&connectInfo, 0x00, SIZEOF(connectInfo));

    CHK_STATUS(setDefaults(&context));
    CHK_STATUS(parseArgs(&context, argc, argv));
    CHK(!context.shutdown, STATUS_SUCCESS);
    CHK_STATUS(parseSignalingUrl(&context));
    CHK(pthread_mutex_init(&context.queueLock, NULL) == 0, STATUS_INTERNAL_ERROR);
    CHK_STATUS(initKvsWebRtc());
    CHK_STATUS(startMediaThread(&context));

    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    info.user = &context;
    info.fd_limit_per_thread = LOCAL_VIEWER_LWS_FD_LIMIT_PER_THREAD;
    context.wsContext = lws_create_context(&info);
    CHK(context.wsContext != NULL, STATUS_INTERNAL_ERROR);

    connectInfo.context = context.wsContext;
    connectInfo.address = context.host;
    connectInfo.port = context.port;
    connectInfo.path = context.path;
    connectInfo.host = context.host;
    connectInfo.origin = context.host;
    connectInfo.protocol = protocols[0].name;

    printf("connecting device to ws://%s:%d%s\n", context.host, context.port, context.path);
    context.wsi = lws_client_connect_via_info(&connectInfo);
    CHK(context.wsi != NULL, STATUS_INTERNAL_ERROR);

    while (!context.shutdown) {
        lws_service(context.wsContext, 50);
    }

CleanUp:
    context.shutdown = TRUE;
    if (context.mediaThreadStarted) {
        pthread_join(context.mediaThread, NULL);
    }
    if (context.peerConnection != NULL) {
        closePeerConnection(context.peerConnection);
        freePeerConnection(&context.peerConnection);
    }
    deinitKvsWebRtc();
    clearMessages(&context);
    if (context.wsContext != NULL) {
        lws_context_destroy(context.wsContext);
    }
    pthread_mutex_destroy(&context.queueLock);

    return STATUS_FAILED(retStatus) ? 1 : 0;
}

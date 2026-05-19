#include <com/amazonaws/kinesis/video/webrtcclient/Include.h>
#include <libwebsockets.h>

typedef struct {
    PRtcPeerConnection peerConnection;
    struct lws_context* wsContext;
} ExampleContext;

static VOID onIceCandidate(UINT64 customData, PCHAR candidateJson)
{
    UNUSED_PARAM(customData);

    if (candidateJson != NULL) {
        /*
         * Application code should send this candidate JSON over its own
         * signaling protocol. This example owns the WebSocket transport only;
         * the SDK does not provide signaling.
         */
        printf("local ICE candidate: %s\n", candidateJson);
    }
}

static STATUS getEncodedFrameFromApplication(PFrame pFrame)
{
    UNUSED_PARAM(pFrame);

    /*
     * Replace this callback with a camera/audio pipeline that returns already
     * encoded H264/H265/VP8/Opus/G711 frames. Encoding and decoding are outside
     * the SDK.
     */
    return STATUS_NOT_IMPLEMENTED;
}

static int wsCallback(struct lws* wsi, enum lws_callback_reasons reason, void* user, void* in, size_t len)
{
    UNUSED_PARAM(wsi);
    UNUSED_PARAM(user);

    switch (reason) {
        case LWS_CALLBACK_CLIENT_RECEIVE:
            /*
             * A real application would parse messages here and call
             * setRemoteDescription() or addIceCandidate().
             */
            printf("received signaling message: %.*s\n", (int) len, (const char*) in);
            break;
        default:
            break;
    }

    return 0;
}

static struct lws_protocols protocols[] = {
    {
        "transport-signaling",
        wsCallback,
        0,
        4096,
    },
    {NULL, NULL, 0, 0},
};

int main(INT32 argc, PCHAR argv[])
{
    STATUS retStatus = STATUS_SUCCESS;
    ExampleContext context;
    RtcConfiguration configuration;
    RtcSessionDescriptionInit offer;
    struct lws_context_creation_info info;

    UNUSED_PARAM(argc);
    UNUSED_PARAM(argv);
    MEMSET(&context, 0x00, SIZEOF(context));
    MEMSET(&configuration, 0x00, SIZEOF(configuration));
    MEMSET(&offer, 0x00, SIZEOF(offer));
    MEMSET(&info, 0x00, SIZEOF(info));

    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    context.wsContext = lws_create_context(&info);
    CHK(context.wsContext != NULL, STATUS_INTERNAL_ERROR);

    CHK_STATUS(initKvsWebRtc());
    CHK_STATUS(createPeerConnection(&configuration, &context.peerConnection));
    CHK_STATUS(peerConnectionOnIceCandidate(context.peerConnection, (UINT64) &context, onIceCandidate));
    CHK_STATUS(addSupportedCodec(context.peerConnection, RTC_CODEC_H264_PROFILE_42E01F_LEVEL_ASYMMETRY_ALLOWED_PACKETIZATION_MODE));
    CHK_STATUS(createOffer(context.peerConnection, &offer));
    CHK_STATUS(setLocalDescription(context.peerConnection, &offer));

    printf("local SDP offer:\n%s\n", offer.sdp);
    printf("send the SDP and ICE candidates over your WebSocket signaling service, then feed the remote answer back with setRemoteDescription().\n");
    printf("media callback placeholder status: 0x%08x\n", getEncodedFrameFromApplication(NULL));

CleanUp:
    if (context.peerConnection != NULL) {
        freePeerConnection(&context.peerConnection);
    }
    deinitKvsWebRtc();
    if (context.wsContext != NULL) {
        lws_context_destroy(context.wsContext);
    }

    return STATUS_FAILED(retStatus) ? 1 : 0;
}

# Embedded WebRTC Transport SDK

This repository builds a compact C WebRTC transport library for embedded products.
The core library is `kvsWebrtcClient`; it does not provide an encoder, decoder, media capture/playback pipeline, or built-in signaling client.

Applications are responsible for:

- Exchanging SDP offers/answers and ICE candidates over their own signaling channel.
- Providing already-encoded media frames, such as H264, H265, VP8, Opus, or G.711.
- Decoding, rendering, recording, or otherwise consuming received media frames.
- Supplying STUN/TURN server configuration through `RtcConfiguration`.

The SDK is responsible for:

- PeerConnection, SDP, ICE/STUN/TURN, DTLS, SRTP, RTP, RTCP, and optional DataChannel/SCTP.
- RTP payload/depayload support for the codecs listed above.
- Metrics and transport callbacks needed by an application-owned media pipeline.

## Build

本 SDK 仅支持 POSIX 平台，包括 Linux、macOS 以及具备 POSIX 网络和线程接口的类 Unix/嵌入式环境。Windows 平台已不再支持；在 Windows 上运行 CMake 配置会直接失败。

Default configuration builds only the transport library:

```sh
mkdir -p build
cd build
cmake ..
cmake --build .
```

Useful CMake options:

- `-DBUILD_EXAMPLES=ON`: build optional examples. Examples may use dependencies, such as `libwebsockets`, that are not linked by the core library.
- `-DBUILD_TEST=ON`: build unit tests for the transport stack.
- `-DENABLE_DATA_CHANNEL=ON`: include DataChannel/SCTP support. This is on by default.
- `-DBUILD_STATIC_LIBS=ON`: build static libraries.
- `-DBUILD_DEPENDENCIES=OFF`: use system dependencies instead of building supported dependencies locally.
- `-DUSE_OPENSSL=ON` or `-DUSE_MBEDTLS=ON`: select the crypto backend.

Core dependency set:

- OpenSSL or MbedTLS
- libsrtp2
- usrsctp
- POSIX threads and socket APIs, including `getifaddrs`, `poll`, and `socketpair`
- Built-in PIC compatibility utilities vendored in this repository

`libwebsockets` is not a core dependency. It is only used by the optional WebSocket signaling example.

The SDK no longer downloads or builds Producer-C/PIC as external dependencies. A vendored PIC compatibility layer remains in the repository to preserve source compatibility while the transport stack is migrated to SDK-owned utilities.

## Examples

Enable examples with:

```sh
cmake .. -DBUILD_EXAMPLES=ON
cmake --build .
```

`examples/websocket_signaling_example.c` shows how an application can own a lightweight WebSocket signaling transport while using the SDK only for PeerConnection, SDP, ICE, and RTP transport behavior.

The example prints a local SDP offer and local ICE candidates. A production application should send those messages over its own signaling service, receive the remote answer/candidates, and call `setRemoteDescription()` / `addIceCandidate()`.

The media path in the example is intentionally a callback placeholder. It demonstrates where already-encoded frames enter the application; it does not capture, encode, decode, or play media.

## API Boundary

The public WebRTC API remains centered on:

- `createPeerConnection()` / `freePeerConnection()`
- `createOffer()` / `createAnswer()`
- `setLocalDescription()` / `setRemoteDescription()`
- `addIceCandidate()`
- `peerConnectionOnIceCandidate()`
- transceiver and frame callbacks
- DataChannel APIs when enabled

The repository no longer builds, installs, or exposes the former AWS KVS signaling client target or APIs.

## Verification

Run the repository boundary check:

```sh
bash scripts/verify-transport-only.sh
```

Build and test with:

```sh
cmake -S . -B build -DBUILD_TEST=ON
cmake --build build
./build/tst/webrtc_client_test
```

## License

See [LICENSE](LICENSE).

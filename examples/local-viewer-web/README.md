# 本地 WebRTC 拉流示例

这个目录提供一个本地临时信令服务和浏览器 Viewer 页面。C 设备端示例连接到同一个信令服务，并把仓库中的 `h264SampleFrames` 与 `opusSampleFrames` 通过 WebRTC 推给浏览器。

## 构建 C 设备端

```sh
cmake -S . -B build -DBUILD_EXAMPLES=ON
cmake --build build --target transportLocalViewerDeviceExample
```

## 启动信令服务和页面

```sh
npm --prefix examples/local-viewer-web install
npm --prefix examples/local-viewer-web start
```

默认地址：

- 页面：`http://127.0.0.1:8080/`
- Viewer WebSocket：`ws://127.0.0.1:8080/ws?role=viewer`
- Device WebSocket：`ws://127.0.0.1:8080/ws?role=device`

## 启动 C 设备端

```sh
./build/examples/transportLocalViewerDeviceExample \
  --signaling ws://127.0.0.1:8080/ws \
  --video-dir h264SampleFrames \
  --audio-dir opusSampleFrames
```

然后用 Chrome 或 Chromium 打开 `http://127.0.0.1:8080/`，点击“开始拉流”。

## 说明

- 这个示例只面向本地回环测试，不使用 AWS KVS 云端信令。
- 信令服务只支持一个 Viewer 和一个 Device；新连接会替换旧连接。
- H264 样本按 25fps 推送，Opus 样本按 20ms packet 推送。

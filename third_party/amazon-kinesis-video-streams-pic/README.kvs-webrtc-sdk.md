# Amazon Kinesis Video Streams PIC Vendor

本目录 vendored 自：

- Repository: https://github.com/awslabs/amazon-kinesis-video-streams-pic
- Tag: v1.3.1
- Commit: a9ec1d202750d41188922590a779c9b9d213ba14
- License: Apache-2.0

本仓库第一阶段仅使用 PIC 的兼容头、`kvspicUtils` 和 `kvspicState`。
Producer-C 不再作为外部依赖参与构建；后续阶段会逐步用本仓库自有实现替换这些 vendored PIC 能力。

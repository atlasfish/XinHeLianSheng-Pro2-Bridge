# V5.9.18 BLE 反复重连问题与补丁总结

## 现象

- Manager 等待连接时每隔约四秒再次发送 `ble reconnect`，日志持续出现重复请求。
- `ble auto off` 后，`ble disconnect`、`ble scan` 可能不再返回完整回包。
- 扫描能发现 NS2 Pro 候选，但连接停留在 `canceling_scan` 或 `connecting`。
- 严重时出现 `Guru Meditation Error: StoreProhibited` 和 `RTC_SW_CPU_RST`。
- 串口在 HID 高流量日志中偶尔收到残缺 JSON，Manager 可能误判命令成功或超时。

## 根因

1. Manager 的等待循环会重复触发重连，与固件自动重连同时启动扫描、取消和连接。
2. 旧自动重连实现会跨任务调用 `vTaskDelete()`，GAP 回调与任务销毁并发时可能访问失效状态。
3. ESP-IDF 5.4 NimBLE 的显式 `ble_gap_disc_cancel()` 会同步结束扫描，但不会发送原方案等待的 `DISC_COMPLETE`，导致待定连接永久卡住。
4. 串口按任意 chunk 搜索 JSON 关键字，无法可靠处理跨 chunk、普通日志夹杂、错误 JSON 和其他命令回包。
5. 串口与 USB 控制入口可能同时格式化或输出状态 JSON；大状态缓冲区和 TinyUSB 逐包日志进一步放大栈与输出竞争。

## 上游版本审查

- 正确的上游基线是发布标签 `v5.9.17`，而不是内容较旧的 `upstream/main`。
- V5.9.16 增加首次运行向导；V5.9.17 改为跟随真实 BLE 通知节奏，只发送最新输入状态。
- 上游已经用一次性 `ble_selected` 辅助任务绕过“取消扫描后没有 `DISC_COMPLETE`”的问题，但其 BLE 生命周期仍是旧实现。
- 合并时保留上游源节奏和向导，移除一次性辅助任务，避免与本补丁的常驻 worker 重复。

## 最终解决方案

- BLE 使用明确的 `IDLE / SCANNING / CANCELING_SCAN / CONNECTING / CONNECTED / DISCONNECTING` 状态。
- 自动重连 worker 常驻；`auto off` 只取消待执行重试，不删除任务。
- 同步扫描取消成功后立即回到可连接状态，并通知常驻 worker 执行唯一的待定连接。
- `ble reconnect`、`ble scan` 和重复连接请求幂等去重，不再取消后重新启动同一操作。
- 使用递增 operation generation 忽略迟到的扫描或连接回调，并暴露 pending、generation、dedupe 和 transition error 诊断字段。
- Manager 等待函数改为纯状态轮询；首次配对和已配对重连只触发一次自动重连流程。
- 串口增加完整行缓冲，只接受能解析且 `cmd` 与当前请求匹配的 JSON 行。
- 控制协议只生成 JSON，由串口入口负责打印；USB HID/Bulk 调用不再污染 CH343P 控制台。
- 状态缓冲区移出较小任务栈，并对并发协议格式化加互斥；关闭 TinyUSB 逐包调试日志。

## 主要修改位置

- `firmware/esp32s3_switch2_bridge/main/ble/ble_central.c`：常驻重连 worker、同步取消、去重与 generation。
- `firmware/esp32s3_switch2_bridge/main/ble/ble_lifecycle.*`：生命周期模型与回归测试接口。
- 两套固件的 `control_protocol.c` / `v55_control_protocol.c`：协议输出与并发保护。
- `windows/v55_manager_app/MainViewModel.cs`：单次触发、纯轮询和等待 idle。
- `windows/v55_manager_app/SerialCommandClient.cs` / `SerialResponseFramer.cs`：完整 JSON 行及命令匹配。
- `tools/package_v5_9_manager.ps1`：V5.9.18 六 profile、manifest、AIO 与 SHA256。

## 验证结果

- Manager Release 构建通过，0 警告、0 错误。
- BLE 状态解析和串口跨 chunk/错误 JSON/其他命令回包测试通过。
- ESP-IDF 5.4.2 下六个固件 profile 全部编译、链接成功。
- AIO 自检通过：六个 profile、18 个固件资产及工具均与 manifest 校验一致。
- 本轮按要求未执行长时间压力测试；GitHub Release 上传保持暂停。

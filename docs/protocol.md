
---

# 3. PROTOCOL.md (协议说明)

保存为 `PROTOCOL.md`：

```markdown
# RaySource CAF 服务协议说明

使用 CAF 0.19 typed actor 接口进行客户端<->服务端通信。所有消息均通过 CAF 的 binary inspection 序列化。

## 消息类型（概念）
- `SetVoltage { kv, deviceId }` -- 设置电压（单位 kV，例如 120.0）
- `SetCurrent { ma, deviceId }` -- 设置电流（单位 mA，例如 1.5）
- `SetEnable { on, deviceId }` -- 打开/关闭射线
- `ClearFault { deviceId }` -- 清除故障
- `QueryStatus { deviceId }` -- 请求立即查询并返回 `StatusInfo`
- `Subscribe { deviceId }` -- 订阅该设备的状态推送
- `Unsubscribe { deviceId }` -- 取消订阅

## 推送（Server -> Client）
- `StatusUpdate { deviceId, StatusInfo }` -- 周期性或状态变化时推送
- `ErrorReport { deviceId, ErrorEvent }` -- 出错事件（超时、掉线、校验失败等）

## StatusInfo
struct StatusInfo {
double kV; // 单位 kV
double mA; // 单位 mA
double tempC; // 温度
bool xrayOn;
int faultCode;
}


## 控制流程（示例）
1. 客户端通过 `io::remote_actor` 连接到服务端 actor。
2. 客户端 spawn 自己的 client actor（typed actor 能 `reacts_to` StatusUpdate & ErrorReport）。
3. 客户端从 client actor 使用 `request(server, timeout, Subscribe{deviceId})` 发起订阅（注意 sender 为 client actor）。
4. 客户端按需 `request(server, timeout, SetVoltage{...})` 等发送命令，server 在后台执行并通过 `typed_response_promise` 返回结果。
5. 服务端会周期性执行全字段查询（VMON/IMON/TMON/STAT/FLT），将解析后的 `StatusInfo` 存入 cache，并与上一次状态对比，若变化或每轮都推送（可配置）则广播 `StatusUpdate` 给订阅者。

## 错误处理与重连
- 任何 I/O 或协议异常会生成 `ErrorReport` 推送给所有订阅者。
- 服务端可配置自动重连（`ReconnectFn`），在重连成功时也会发送一个信息性 `ErrorReport`（例如 severity=Warning, message="Reconnected"）。
- 客户端应对 `ErrorReport` 做 UI/报警处理。

## 序列化与兼容
协议使用 CAF 的 `inspect`（binary）自动序列化。若需要跨语言互通，需定义兼容的消息编码（例如 JSON over TCP）。

4. config/example_devices.json

保存为 config/example_devices.json：
{
  "dev0": "/dev/ttyUSB0",
  "dev1": "/dev/ttyUSB1"
}

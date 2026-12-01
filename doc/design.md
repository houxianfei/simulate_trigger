# 设计与开发交接

## 数据流

```mermaid
flowchart LR
    PC["Windows 上位机 / D2XX"] <-->|USB| FT["FT232H 同步 245 FIFO"]
    FT <--> FIFO["ftdi_245fifo_top<br/>60 MHz 与 50 MHz 跨域"]
    FIFO --> ASM["usb_command_assembler<br/>按 tkeep 收集八字节"]
    ASM --> AXI["USB_axi4lite<br/>校验帧并转为 AXI4-Lite"]
    AXI <-->|寄存器读写| REG["control_register<br/>暂存参数、状态、控制脉冲"]
    AXI -->|读响应| FIFO
    REG <-->|配置、启停和状态| ENG["trigger_engine<br/>脉冲、方向和计数"]
    ENG --> OUT["signal_outputs<br/>五组触发和一组方向"]
    CLK["板载 50 MHz 时钟"] -->|两个 ODDR| OUT
```

[trigger_top.v](../rtl/trigger_top.v) 集成板级时钟、复位和各模块。[trigger_core.v](../rtl/trigger_core.v) 把命令组帧、AXI4-Lite 桥和寄存器组合成可独立仿真的控制通路。FTDI 传输模块和 USB 协议继承自 PD 工程，项目已经包含构建所需 RTL。数据回程用于寄存器读响应。FIFO 上游来源和本地改动见 [FTDI 传输 RTL 说明](../rtl/ftdi_245/README.md)。

## 时钟、复位与输出

- 板载 `sys_clk` 为 50 MHz。寄存器在上升沿更新，顶层给触发引擎接入反相时钟，引擎在系统时钟下降沿更新。配置和控制从寄存器到引擎、运行状态从引擎回到寄存器，都是半周期时序路径。
- FT232H 提供 60 MHz 时钟。MMCM 配合全局反馈补偿 USB 侧时钟插入延迟。异步 FIFO 跨接 USB 和系统时钟域。MMCM 失锁会让 FTDI 传输模块进入复位，命令组帧、寄存器和触发引擎使用独立的系统复位。
- 两个 ODDR 以相反极性连续转发板载 50 MHz。[signal_outputs.v](../rtl/signal_outputs.v) 组合复制触发与反相信号。总线位 0 对应原触发端口，位 1–4 对应顶层 `camera_trigger_copy[3:0]`，从索引 0 到 3 依次为触发 2 到 5。完整映射见[接线说明](wiring.md)。
- Start 载入新一轮计数并立即开始首个高脉冲，脉冲下降时将完成计数加一。有限模式在最后一个高脉冲结束时退出运行。Stop 在高电平时等本次脉冲结束，低电平时终止后续脉冲。连续模式计数按 32 位回绕。方向在有效 Commit 时更新，正向为低电平。
- 断开 USB 或退出上位机后，FPGA 继续执行。硬件复位立即结束触发并恢复默认配置。USB 部分帧可能导致组帧失步，恢复步骤见[协议说明](protocol.md)。

## 修改入口与回归

| 要改什么 | 先查哪里 | 一起核对 |
| --- | --- | --- |
| 脉冲宽度、计数、结束条件 | [trigger_engine.v](../rtl/trigger_engine.v) | `tb_trigger_engine`、上位机模拟器、寄存器规则 |
| USB 帧或寄存器 | [usb_command_assembler.v](../rtl/usb_command_assembler.v)、[USB_axi4lite.v](../rtl/USB_axi4lite.v)、[control_register.v](../rtl/control_register.v) | `tb_trigger_core`、`tb_control_register`、C++ 编解码和[协议表](protocol.md) |
| 引脚、复制路数、输出极性 | [trigger_top.v](../rtl/trigger_top.v)、[signal_outputs.v](../rtl/signal_outputs.v)、[trigger.xdc](../constraints/trigger.xdc) | `tb_signal_outputs`、[导出脚本的引脚检查](../scripts/export_bin.tcl)、[接线表](wiring.md) |
| UI、参数保存、USB 调用 | [软件入口与分工](../software/README.md#代码入口) | C++ Test、Render、GUI 模拟设备；更改传输后复验实板 |
| 转换板或线缆 | [KiCad 工程说明](../hardware/lvcmos_lvds_2ch/README.md) | ERC、DRC、BOM、贴片坐标和实测 |

先跑变更对应的回归。修改 RTL 或 XDC 后重新执行 Vivado 构建，检查时序、CDC、DRC 和 IO 报告，再引用新固件。硬件测量和历史基线见[验证记录](validation.md)。

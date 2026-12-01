# 接线与电平

使用达芬奇 Pro A7 **底板 V2.5 的 J4 扩展座**。表内采用原理图编号，接线前从实物丝印确认 1 脚和插头方向。原理图 J4 映射于 2026-11-25 校对，新增四组触发脚于 2026-11-27 对照底板原理图第 2 页核对。

| 信号 | J4 P / N | FPGA 球位 P / N | 顶层端口 P / N |
| --- | --- | --- | --- |
| 连续 50 MHz 时钟 | 5 / 6 | AA9 / AB10 | `camera_clk` / `camera_clk_n` |
| 触发 1 | 11 / 12 | T16 / U16 | `camera_trigger` / `camera_trigger_n` |
| 触发 2 | 19 / 20 | Y11 / Y12 | `camera_trigger_copy[0]` / `camera_trigger_copy_n[0]` |
| 触发 3 | 21 / 22 | AA10 / AA11 | `camera_trigger_copy[1]` / `camera_trigger_copy_n[1]` |
| 触发 4 | 23 / 24 | AB11 / AB12 | `camera_trigger_copy[2]` / `camera_trigger_copy_n[2]` |
| 触发 5 | 25 / 26 | W11 / W12 | `camera_trigger_copy[3]` / `camera_trigger_copy_n[3]` |
| 扫描方向 | 7 / 8 | T14 / T15 | `camera_direction` / `camera_direction_n` |
| 信号地 | 37、39 | 底板 GND | — |

J4-38 是 +3.3 V，J4-40 是 +5 V。示波器信号地接 J4-37 或 J4-39。J4-9（V13）未用于本设计。上位机连接 **FT232H USB Slave**，JTAG 用于编程，CH340 用于串口。电源接底板规定的供电入口。

14 个输出都是对地的 0/3.3 V LVCMOS33。每组 N 是 P 的逻辑反相，不能在 FPGA 的 P/N 两端直接跨接 100 Ω LVDS 终端。空闲和复位时触发 P 低、N 高。方向 P 低为 Forward、高为 Reverse。50 MHz 时钟持续输出，测量时用短接地线和合适带宽的探头。五路触发的实际边沿偏差和互补输出对内偏差须在板端测量。

## 连接 LCG-M4K

- 单端触发试验前，先确认相机实际型号、接口和线缆允许 3.3 V CMOS 单端触发，并按相机手册配置触发输入。保持外部时钟模式关闭。
- 普通外部行触发可以使用[两路 LVCMOS 转 LVDS Rev 1.0 板](../hardware/lvcmos_lvds_2ch/README.md)，用触发 P 和方向 P 作为单端输入，转换后接相机 Line0 和 Line3。按该文档核对两端线序、终端和台架测量步骤。
- LCG-M4K 外部时钟输入使用 LVDS。需要适用于 50 MHz 的独立转换链路，避免把 J4-5 直接接到相机的 LVDS 外部时钟输入。转换板 Rev 1.0 的两个通道分别分配给行触发与方向。

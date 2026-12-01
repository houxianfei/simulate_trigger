# FPGA 构建、验证与上板验收

## 从源码复现

使用 Vivado 2024.2，安装 Artix-7 器件支持。在仓库根目录执行。

```powershell
vivado -mode batch -source scripts/test.tcl
vivado -mode batch -source scripts/build.tcl

# 复用上述构建生成的已布线检查点，重新导出
vivado -mode batch -source scripts/export_bin.tcl
```

如果 Vivado 未加入 PATH，可用 `& 'D:/Xilinx/Vivado/2024.2/bin/vivado.bat' -mode batch -source scripts/test.tcl`，按实际安装位置替换路径。单独导出使用 `build/vivado_trigger5/trigger.runs/impl_1/trigger_top_routed.dcp`。修改 RTL 或 XDC 后先重新执行完整构建。

| 仿真 PASS 标记 | 覆盖范围 |
| --- | --- |
| `PASS trigger_engine` | 有限脉冲、最短高脉冲、连续运行后停止、方向与复位 |
| `PASS control_register` | AXI-Lite 通道独立到达、字节写使能、响应反压、运行中写锁定、ID 与计数 |
| `PASS trigger_core` | 分批收帧、CRC 错误后正常帧恢复、读写和回程反压 |
| `PASS signal_outputs` | 使用 Xilinx ODDR 仿真模型，验证两边沿时钟极性、五路触发复制/反相、空闲输出与方向 |

测试脚本要求四个标记齐全。构建脚本检查实现完成、DRC 无 Error/Critical Warning、最差 setup/hold 路径均存在且 slack 非负。导出脚本核对器件和 14 个输出的引脚、电平标准，并再次检查 setup/hold。发布前检查 `build/timing_summary.rpt`、`build/drc.rpt`、`build/cdc.rpt`、`build/bus_skew.rpt` 和 `output/firmware/camera_trigger_io.rpt`。

## 已有构建基线

2026-11-27，Vivado 2024.2 对五路触发版本完成四项 RTL 仿真、综合、实现和 SPI x4 导出。以下数值用于对照本地重新构建，固件文件的哈希应随实际发布记录更新。

| 项目 | 结果 |
| --- | --- |
| Setup / Hold | WNS +0.879 ns，WHS +0.104 ns，TNS / THS 均为 0 |
| Gray 指针总线 skew | 10.970 ns，约束 16.667 ns，余量 +5.697 ns |
| DRC / CDC | 无 DRC Error/Critical Warning、无 CDC Unsafe/Unknown。复用 FIFO 的 RAM 异步控制与 slice packing 警告、复位同步链部分 No ASYNC_REG 警告仍存在 |
| 输出 IO | 14 个输出的 `PACKAGE_PIN` 和 `LVCMOS33` 对照实现报告核验 |
| Flash 镜像 | 压缩 BIN 580584 字节，有效载荷与配套 BIT 一致，适配 16 MB N25Q128 |
| 该次 BIN SHA256 | `8CB95549A4C87A126D931589A120E1C182AE115E4C6C28BD65506563499E9F5E` |

较早基线为 2026-11-25 的三路单端版本（setup +1.068 ns、hold +0.106 ns）和一组触发的六个互补引脚版本（setup +1.151 ns、hold +0.054 ns）。依据板上需求选用对应版本的编程文件和接线表。

## 约束来源与上板检查

[trigger.xdc](../constraints/trigger.xdc) 沿用 PD 的 USB 时序预算。输入延迟范围 0–10 ns，输出延迟范围 −1–8.5 ns，预算包含 1 ns 假定板级偏差。触发与方向相对转发时钟上升沿，使用 2 ns setup、0 ns hold 的接收端预算。应按实测链路和相机规格复核。

1. 断电核对底板版本、J4 方向、地线、电压和接收端负载，见[接线说明](wiring.md)。先用 JTAG 下载 BIT 验证，需要掉电保持时再按[固件说明](../output/firmware/README.txt)烧录和验证 Flash。
2. 用 USB Slave 连接 PC，确认 D2XX 枚举、设备 ID、参数读回。用低频有限脉冲验证 Start、Stop、计数、方向；再验证连续运行、USB 拔插恢复、关闭上位机及硬件复位。
3. 用示波器测量 50 MHz、脉宽、频率、触发与方向的相对时序、五路间偏差、P/N 对内偏差及负载下的波形。完成转换板实测后，再测相机实际采集计数和方向，逐步缩短脉宽并提高频率。

历史构建和仿真未连接开发板或相机。实物链路、接收端时序和掉电启动均待实测。

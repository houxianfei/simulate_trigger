# 相机触发器

本工程在正点原子达芬奇 Pro A7（底板 V2.5、核心板 V4.2、FPGA `XC7A100T FGG484 -2`）上生成相机行触发和扫描方向信号。Windows 上位机通过 FT232H 配置频率、占空比、脉冲数和方向，并读取运行状态。

当前固件输出 5 组同步触发、1 组连续 50 MHz 时钟和 1 组方向，合计 14 个 LVCMOS33 引脚。5 组触发共用配置与启停，计数按同一波形累计。相机的 LVDS 外部时钟输入需要专用转换。仓库中的两路转换板服务于行触发和方向。

## 克隆后先跑回归

在 Windows PowerShell 中执行。FPGA 使用 Vivado 2024.2，上位机使用 Visual Studio 2019 的 C++ 桌面工具（v142）和 Windows 10 SDK。

```powershell
git clone https://github.com/houxianfei/simulate_trigger.git
cd simulate_trigger

# Vivado 2024.2 的 bin 已加入 PATH 时，从仓库根目录运行
vivado -mode batch -source scripts/test.tcl

# C++ 无硬件回归，无需 FTDI SDK
.\software\scripts\build.ps1 -Configuration Release -TargetKind Test -Run
```

RTL 测试应输出 `PASS trigger_engine`、`PASS control_register`、`PASS trigger_core` 和 `PASS signal_outputs`。也可用软件模拟设备 `SIM-TRIGGER` 体验完整操作，GUI 构建及依赖见上位机文档。

## 接手索引

| 任务 | 文档 | 代码入口 |
| --- | --- | --- |
| 理解数据流、时钟和复位，定位修改点 | [设计与开发交接](doc/design.md) | [FPGA 顶层](rtl/trigger_top.v) |
| 实现上位机、排查读写和启停 | [USB 协议与寄存器](doc/protocol.md) | [寄存器 RTL](rtl/control_register.v)、[C++ 驱动](software/src/driver/driver.cpp) |
| 查引脚、电平、转接板及相机接线 | [接线说明](doc/wiring.md) | [XDC](constraints/trigger.xdc)、[KiCad 工程说明](hardware/lvcmos_lvds_2ch/README.md) |
| 构建固件、检查时序、烧录与上板 | [FPGA 验证与上板验收](doc/validation.md) | [Vivado 构建脚本](scripts/build.tcl)、[固件目录说明](output/firmware/README.txt) |
| 构建 GUI、模拟联调、打包 | [Windows 上位机](software/README.md)、[软件验证](software/docs/validation.md) | [软件工程](software/camera_trigger.vcxproj) |

`build/`、XSim 工作目录、软件打包目录和固件二进制由脚本生成。KiCad 源文件和供交接的制造资料位于 `hardware/lvcmos_lvds_2ch/`。

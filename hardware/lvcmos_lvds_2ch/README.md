# 两路 LVCMOS → LVDS 焊线板 · Rev 1.0

用 KiCad 10 打开 lvcmos_lvds_2ch.kicad_pro。板框 14 × 18 mm，两层 FR-4，板厚 0.8 mm，目标铜厚 1 oz。全部 10 个贴片位在顶面。J1 和 J2 分别位于相对的两条 14 mm 短边。引线直接焊在顶层露铜焊盘，全部为 1.20 × 2.20 mm 长方形焊盘，排内间距 2.00 mm。两排各自居中，中心距所在短边均为 2.15 mm，1 脚用丝印标记。焊线焊盘无孔、无钢网开口。两处固定孔直径 2.2 mm，孔中心在同一横排，间距 11.0 mm，距左、右长边各 1.5 mm。

## 焊线

| 转换板 | 对端 |
| --- | --- |
| J1-1 3V3 | 达芬奇 Pro 底板 J4-38 |
| J1-2 GND | 底板 J4-37 |
| J1-3 TRIG_IN | 底板 J4-11 |
| J1-4 DIR_IN | 底板 J4-7 |
| J2-1 TRIG+ | 相机 12-pin 第 3 脚，Line0+ |
| J2-2 TRIG− | 相机第 4 脚，Line0− |
| J2-3 GND | 相机第 1 脚 |
| J2-4 DIR+ | 相机第 6 脚，Line3+ |
| J2-5 DIR− | 相机第 7 脚，Line3− |
| J2-6 GND | 相机第 5 脚 |

J1 仅接 3.3 V。J4-40 是 5 V。FPGA 的互补 N 端和 50 MHz 时钟留空。相机用自身电源。线色按 HRS-12S-XM 标签和实测导通核对。相机行触发源选 Line0，Line3 配置为差分输入并设为 Scan Direction，低为正向，高为反向。使用普通外部行触发。依据是 LCG-M4K 手册 V1.1 第 13、14、37 页。

输入线不超过 10 cm。输出用 3 m、标称 100 Ω 的屏蔽双绞线，每路使用独立线对，解绞不超过 10 mm。建议使用 24–26 AWG 多股线，先给线头及焊盘上锡，再把线头平贴焊在焊盘上。绝缘外露焊点，并把线缆固定在底座上以免拉起焊盘。屏蔽层按设备的机壳接地要求处理。

## 工程文件

- [KiCad 工程](lvcmos_lvds_2ch.kicad_pro)、[原理图](lvcmos_lvds_2ch.kicad_sch)、[PCB](lvcmos_lvds_2ch.kicad_pcb)和本目录的符号、封装库应一起打开和维护。`generate.py` 是初版生成脚本，依赖 KiCad 的 `pcbnew` Python 模块和脚本中的封装库路径，执行会写入工程文件。常规改板从 KiCad 工程开始。
- 制造前根据 PCB 重新导出制造文件，核对 [Gerber](fabrication/lvcmos_lvds_2ch_gerber.zip)、[BOM](fabrication/BOM.csv)、[贴片坐标](fabrication/positions.csv)和[装配图](fabrication/assembly.pdf)是否对应同一版。当前基线的检查结果见 [ERC](preview/erc.txt) 和 [DRC](preview/drc.txt)。

## 制造与验证

- fabrication 内包含 Gerber 压缩包、BOM、顶面贴片坐标和装配图。坐标单位为 mm，采用与钻孔和铜层相同的 KiCad 绝对原点。贴片时按装配图核对 1 脚。
- KiCad 10.0.8 的 ERC、DRC、原理图与 PCB 一致性检查通过，零未连接项。钻孔报告有 15 个过孔及 2 个非金属化固定孔。2026-12-01 在独立检出目录复查 ERC、DRC 和原理图一致性，结果均为零违规。
- LVDS 走线宽 0.15 mm，差分网络 DRC 最小间距 0.13 mm。按普通两层原型打样。实际板厂叠层尚未确认，本版未验证 PCB 的 100 Ω 差分阻抗。
- 量取的铜线长度为 TRIG+ 10.85 mm、TRIG− 8.46 mm、DIR+ 10.23 mm、DIR− 13.10 mm。对内长度差约 2.40 mm 和 2.87 mm，超过原定 0.5 mm。3 m 链路及相机实测待完成。

1. 先断电检查 3V3 对 GND 无短路，核对芯片朝向和线序。用限流 3.3 V 供电，确认输入悬空时两路默认为低。
2. 先用 3 m 线缆和远端 100 Ω 负载，使用差分探头或两路高阻探头测量。检查单次脉冲、20 ns 高电平、约 2.94 MHz 连续触发和方向静态保持。核对共模、差分幅度、振铃及门限重复跨越。
3. 相机手册未说明 Line0/Line3 的内部终端。先向厂家或通过合适的测量方式核实，发送板不装 100 Ω，接收端已有终端时也不重复加。确认必要的接收端终端后再接相机。
4. 先用低速验证采集计数及方向，再逐步提高速度和缩短脉宽。20 ns 是 FPGA 可输出的最短高电平，相机可接收的最短脉宽需单独验证。

[SN65LVDS1 数据手册](https://www.ti.com/lit/ds/symlink/sn65lvds1.pdf) · [TPD4E05U06 数据手册](https://www.ti.com/lit/ds/symlink/tpd4e05u06.pdf)

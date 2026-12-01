# 固件生成与编程

适用目标为达芬奇 Pro A7 的 XC7A100T FGG484 -2。当前版本输出五组触发、一组 50 MHz 时钟和一组方向，接线及电平见 ../../doc/wiring.md。

在仓库根目录用 Vivado 2024.2 执行：
    vivado -mode batch -source scripts/build.tcl

生成文件位于 output/firmware/：
    camera_trigger.bit      JTAG 下载用的配置位流
    camera_trigger.bin      Flash 镜像
    camera_trigger.prm      配置存储地址报告
    camera_trigger_io.rpt   实现后的引脚和电平标准报告

配置 Flash 为 N25Q128（128 Mbit / 16 MB，3.3 V），SPI x4，镜像起始地址 0x00000000。位流启用压缩，配置速率 50 MHz，SPI 启用下降沿选项。

先在 Vivado Hardware Manager 中通过 JTAG 连接开发板，用 BIT 进行易失配置和验证。烧录前核实实板 Flash 型号和启动跳线。对 FPGA 添加匹配的配置存储器，选择本次构建的 BIN，以 0x00000000 为镜像起始地址执行 Program 和 Verify。烧录会覆盖对应区域内的原有镜像。切换到 Master SPI 启动方式后断电重启，验证掉电启动。

只重新导出时可执行 vivado -mode batch -source scripts/export_bin.tcl。该命令复用最近一次构建的已布线检查点，修改源码或约束后需先重新构建。历史构建数据和实板检查项见 ../../doc/validation.md。

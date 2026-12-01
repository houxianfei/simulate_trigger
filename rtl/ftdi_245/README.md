# FTDI 245 FIFO 传输 RTL

本目录由 PD 工程引入，可与 WangXuan95 的 FPGA-ftdi245fifo 源码逐文件对照。上游许可证为 GPL v3，原文随附。 [上游源码基线 27a29ec](https://github.com/WangXuan95/FPGA-ftdi245fifo/tree/27a29ec11b022e06a334e04f80bfe2c62ae22470/RTL/ftdi_245fifo) · [许可证](LICENSE)

与上述基线相比，`fifo_async.v` 为 Gray 指针跨域同步寄存器增加了 `ASYNC_REG`。`ftdi_245fifo_fsm.v` 和 `ftdi_245fifo_top.v` 增加了状态与数据观察端口。当前工程顶层未连接这些调试端口。

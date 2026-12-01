# Camera Trigger v1.0.2 Windows 上位机

运行环境为 Windows 10 或更新版本，x64，支持 Direct3D 11 或 WARP 软件渲染。应用采用 C++17、Dear ImGui 和 DirectX 11，原生程序无需 Python。

## 运行与联调

把便携 ZIP 解压到可写目录，保留 `ftd2xx.dll` 在 `camera_trigger.exe` 同级目录。运行程序后选择对应模式。

- **无板联调**：选择 **Mode → Simulation**，点击 **Search USB / devices**，选中 **SIM-TRIGGER** 并点击 **Connect**。同一进程内断开与重连会保留模拟设备的执行状态，重新启动程序会重置模拟设备。
- **实板联调**：安装 FTDI D2XX/CDM 驱动，通过 JTAG 配置触发固件，连接板上的 **FT232H USB Slave** 端口，搜索并选择正确的设备序列号。连接时会检查设备 ID `0x54524731`。便携包包含用户态 DLL，系统驱动由 FTDI 安装包提供。 [FTDI 官方 D2XX 下载页](https://ftdichip.com/drivers/d2xx-drivers/)

空闲时设置频率、占空比、脉冲数或 Continuous 和扫描方向，核对实际量化值后点击 Start。Stop 在当前高脉冲结束后停止。显示的计数来自 FPGA，连续模式下以 32 位回绕。软件接收 1 Hz 至 3 MHz 的整数频率，20 ns 为一个 tick，最高实际频率约 2.941176 MHz。占空比与读回以三位小数显示。

关闭窗口或断开连接时 FPGA 继续运行。重连会读设备配置和状态，已保存的输入参数用于下次 Start。设备读回在界面独立显示。通信故障会释放句柄并显示错误，程序不会自动续发部分命令或重启触发。发生部分帧写入时，硬件复位会结束运行并恢复协议同步。

业务参数自动保存在可执行文件同目录的 `cfg/camera_trigger.ini`。布局保存在 `cfg/camera_trigger_layout.ini`。INI 缺失时会迁移旧版 `cfg/camera_trigger.cfg`。解析失败先备份旧文件，备份失败时阻止保存。程序启动后由操作者发起连接和运行。

## 构建与打包

使用 Visual Studio 2019（或对应版本 Build Tools）的 C++ 桌面工具、v142 和 Windows 10 SDK。PowerShell 脚本通过 `vswhere` 查找 16.x 实例。Dear ImGui 和 ImPlot 源码及许可证随仓库提供，构建无需原 PD 目录。

从 `software/` 运行无硬件目标。Test 和 Render 定义 `TRIGGER_NO_USB`，可直接验证协议、驱动和 UI 渲染。

```powershell
.\scripts\build.ps1 -Configuration Release -TargetKind Test -Run
.\scripts\build.ps1 -Configuration Debug -TargetKind Test -Run
.\scripts\build.ps1 -Configuration Release -TargetKind Render -Run
```

GUI 和便携打包另需 FTDI 官方 D2XX/CDM Windows x64 包中的文件。根据下表放到工程现有路径。从 `amd64` 目录选择动态链接用的 x64 导入库和 DLL。若包内名称带 `64` 后缀，复制到工程时分别命名为 `ftd2xx.lib` 和 `ftd2xx.dll`。 [FTDI 官方 D2XX 下载页](https://ftdichip.com/drivers/d2xx-drivers/) · [FTDI TN_153](https://ftdichip.com/wp-content/uploads/2020/08/TN_153-Instructions-on-Including-the-D2XX-Driver-in-a-VS-Express-2013-Project.pdf)

| 文件 | 相对 `software/` 的位置 |
| --- | --- |
| D2XX 头文件与 x64 导入库 | `vendor/ftdi/ftd2xx.h`、`vendor/ftdi/ftd2xx.lib` |
| x64 用户态 DLL | `ftd2xx.dll` |
| 随 DLL 一起复制的许可文本 | `FTDriverLicenceTerms.htm`、`FTDriverLicenceTermsSummary.htm` |

```powershell
.\scripts\build.ps1 -Configuration Release -TargetKind GUI
.\build\1.0.2\Release\GUI\camera_trigger.exe --smoke-test
.\scripts\package.ps1
```

GUI 输出在 `build/1.0.2/Release/GUI/`，离屏渲染图在 `build/1.0.2/Release/Render/qa/`。Smoke 模式执行 120 帧，无需设备，也不会加载或保存业务参数。打包脚本先跑 Release Test，再构建 GUI，在 `publish/` 生成 ZIP，并在终端输出 SHA256 和文件路径。见[软件验证记录](docs/validation.md)。

## 代码入口

| 模块 | 职责 |
| --- | --- |
| [app/trigger_gui.cpp](app/trigger_gui.cpp) | Win32 窗口、D3D11、主循环与 smoke 模式 |
| [src/ui/ui.cpp](src/ui/ui.cpp)、[src/ui/settings.cpp](src/ui/settings.cpp) | 交互、显示、配置保存与迁移 |
| [src/driver/driver.cpp](src/driver/driver.cpp) | 量化、协议编解码、模拟设备、命令队列和状态轮询 |
| [src/driver/usb.cpp](src/driver/usb.cpp) | D2XX 枚举、同步 FIFO 初始化、收发与超时 |
| [tests/test_main.cpp](tests/test_main.cpp)、[tests/ui_render.cpp](tests/ui_render.cpp) | 无硬件逻辑回归和离屏渲染 |
| [trigger_control.py](trigger_control.py) | 早期 Python/Tkinter 原型，可用仓库根目录的 `python -m unittest discover -s software -p test_control.py -v` 做参考回归 |

一个后台线程串行拥有并操作 USB 会话。UI 从互斥保护的快照取状态，USB 调用和等待均在快照锁之外。例行轮询读运行位与计数，连接和 Start 时更新配置读回。通信忙提示用于待执行或正在执行的用户命令。

窗口框架、帧率控制、性能工具和图标沿用 PD，业务驱动、设置和界面为本项目实现。

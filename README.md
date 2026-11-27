# WiFi自动重连监控软件

> **说明**：本项目由 **Google Gemini** 生成。  
> **适用场景**：此项目适用于校园网等需要时不时重连来恢复信号的弱网环境。

一款基于原生 Win32 API 与标准 C++98 编写的轻量级 Windows 系统托盘工具，无第三方依赖。程序在后台持续检测目标 WiFi 的连接状态与实际网络连通性（Ping），当出现断连或“已连接但网络不可用”时自动断开重连，帮助维持稳定的网络连接。

## 核心功能

- **后台托盘常驻与自动提权**：无常驻主窗口，隐藏在系统托盘图标处；启动时自动申请 UAC 管理员权限，并内置单实例互斥保护（防止重复多开）。
- **静默命令执行**：通过匿名管道与 `CreateProcess` 隐藏窗口执行 `netsh` / `ping` / `ipconfig` 指令，全程不弹黑框。
- **双 Ping 连通性检测与失败停止保护**：支持配置主/备双 Ping 地址（默认 `223.5.5.5` 与 `114.114.114.114`）、检测间隔、重试次数与延时；连续重连失败达到上限后，可选择进入冷却自动重试或暂停等待手动点击“重试”。
- **密码重置重连机制**：可选配置 WiFi 密码，在连续普通重连失败达到设定阈值后，自动忘记旧配置文件并生成临时 WLAN 配置重新导入连接（默认 `WPA2PSK` + `AES`），导入完成后立即清理临时 XML 文件。
- **开机激进重连与三种开机自启模式**：
  - 支持开机/首次运行激进重连模式及自定义启动延迟。
  - 提供弹窗选择三种开机自启动方式，并附带各模式优缺点说明：**Windows 计划任务（推荐，最高权限无 UAC 弹窗）**、**Windows 系统服务（`--service` 后台无界面模式）**、**注册表启动项**。
- **原生四分栏设置与独立日志窗口**：所有配置通过同目录 `wifi_config.ini` 持久化；日志按 `YYYY/MM/DD-HH:MM:SS` 格式写入 `wifi_monitor.log`，支持自定义路径、容量上限控制以及界面内实时查看与清空。

## 目录结构

```text
.
├── main.cpp                            # 核心源代码（UTF-8 编码，单文件 Win32 C++98）
├── WiFi Reconnect Program.dev          # Dev-C++ 5.10 项目文件（已配置 UTF-8 -> GBK 编译参数）
├── WiFi Reconnect Program.ico          # 程序与系统托盘图标
├── WiFi_Reconnect_Program_private.rc   # 图标资源脚本
├── WiFi_Reconnect_Program_private.h    # Dev-C++ 自动生成的版本信息头文件
├── wifi_config.example.ini             # 配置文件示例（首次运行后会自动生成 wifi_config.ini）
├── .gitignore                          # Git 忽略规则（排除编译产物、个人配置与运行日志）
├── LICENSE                             # GNU General Public License v3.0 开源协议
└── README.md                           # 项目说明文档
```

## 编译环境与方法

- **推荐环境**：Dev-C++ 5.10（TDM-GCC 4.8.1，MinGW64）
- **编译参数**：`WiFi Reconnect Program.dev` 中已自动配置：
  - 编译器参数：`-finput-charset=UTF-8 -fexec-charset=GBK`（确保 UTF-8 源码在中文 Windows 界面下正常显示无乱码）
  - 链接器参数：`-static-libgcc -mwindows`
- **编译步骤**：
  1. 使用 Dev-C++ 5.10 打开 `WiFi Reconnect Program.dev`。
  2. 点击 **运行 -> 编译（F9）** 即可生成 `WiFi Reconnect Program.exe`。

## 使用说明

1. 运行编译好的 `WiFi Reconnect Program.exe` 并允许管理员权限（UAC）。
2. 右键点击系统托盘图标，选择 **设置**：
   - 在 **网络与连接** 中填写目标 WiFi 名称（SSID），或点击 **自动识别** 获取当前连接的 WiFi。
   - 按需调整 Ping 检测地址、失败停止保护、开机激进重连和自启动方式。
   - 点击 **保存设置** 即可生效（配置会自动保存到同目录 `wifi_config.ini`）。
3. 可通过托盘菜单随时 **查看日志**、**暂停/恢复监控** 或 **配置开机自启**。

## 注意事项

- **隐私与安全**：如果在设置中填写了 WiFi 密码，密码将以明文保存在本地同目录的 `wifi_config.ini` 中，请勿将包含密码的配置文件上传到公开仓库或共享给他人。
- **加密方式限制**：密码重置重连功能生成的配置文件默认采用 `WPA2PSK` + `AES` 加密，若目标网络为开放网络或企业级 802.1X 认证网络，请留空密码字段，仅使用常规重连。
- **代码生成声明**：本项目代码与文档均由 Google Gemini 生成。

## 开源协议

本项目基于 [GNU General Public License v3.0 (GPLv3)](LICENSE) 协议开源。你可以自由使用、修改和分发本项目代码，但在分发修改版本或衍生作品时，需同样遵循 GPLv3 协议开源并保留版权与许可声明。

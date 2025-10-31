# Linux 小智 AI 聊天机器人(RK3588)

本项目从 [Linux 小智 AI 聊天机器人](https://github.com/100askTeam/xiaozhi-linux) 移植/魔改而来，可用于搭载了 rk3588 系列芯片的开发板。其实安装了 Debian/Ubuntu 系统都能够运行，但是我没有测试过。

特性：

- 兼容 [ESP32 AI小智](https://github.com/78/xiaozhi-esp32) 的通信协议
- 支持 MCP 客户端（目前只支持调整音量，其他功能待添加）
- 单独的配置文件（app/setting.yaml），更改播放/录音设备和 OTA 地址等只需要重新启动应用即可，再也不用重新编译了

没有测试过，但可能支持：

- 连接 [ESP32 AI小智](https://github.com/78/xiaozhi-esp32) 官方服务器

TODO:

- [ ] 支持 UI 界面

# 项目依赖

- [fxYAML](https://github.com/fktn-k/fkYAML)
- [websocketpp](https://github.com/zaphoyd/websocketpp)
- [json](https://github.com/nlohmann/json)
- [boost](https://www.boost.org/)
- opus-dev
- avresample-dev
- speexdsp-dev

[json](https://github.com/nlohmann/json) 只用包含头文件即可，已经放在 `./control_center` 目录下，无须自行下载。

[fxYAML](https://github.com/fktn-k/fkYAML)、[websocketpp](https://github.com/zaphoyd/websocketpp)需要自行编译安装，如何编译请参考对应仓库的说明，参考命令如下（以 [websocketpp](https://github.com/zaphoyd/websocketpp) 为例）：

```bash
git clone https://github.com/zaphoyd/websocketpp
cd websocketpp
mkdir build
cd build
cmake ../
sudo make install
```

其他依赖可运行以下命令安装：

```bash
sudo apt-get install libopus-dev libavresample-dev libswresample-dev libspeexdsp-dev libboost-all-dev
```

# 编译

编译之前请确保依赖已经正常安装，如果依赖没有安装到默认目录，请自行修改 Makefile 文件。

编译命令：

```bash
cd xiaozhi-rk3588
make
```

# 快速开始

1. 编译项目。
2. 修改配置文件。修改 app/setting.yaml，把 ota_url 字段的值改成你自己的服务器地址
3. 运行 sound_app.app 和 control_center.app ：

```bash
cd app
./sound_app.app &
./control_center.app
```

如果出现收不到麦克风的声音/播放不了/修改不了声音，请先参考 app/setting.yaml 里的说明修改对应的字段，确保播放设备和麦克风设备名称是正确的。
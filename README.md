# 🎈 FlyBuddy - AI飞行陪伴机器人

<div align="center">

![FlyBuddy Logo](https://img.shields.io/badge/FlyBuddy-AI%20Flight%20Robot-blue?style=for-the-badge)
![Platform](https://img.shields.io/badge/Platform-ESP32--S3-green?style=for-the-badge&logo=espressif)
![License](https://img.shields.io/badge/License-MIT-red?style=for-the-badge)
![Tag](https://img.shields.io/badge/Tag-Flux%20南客松%20S2-orange?style=for-the-badge)

**让 AI 从屏幕中解放出来，成为真实存在于用户身边的陪伴体**

[功能介绍](#-核心功能) • [快速开始](#-快速开始) • [硬件接线](#-硬件接线) • [控制界面](#-控制界面) • [架构设计](#-系统架构) • [参与贡献](#-参与贡献)

</div>

---

## 📖 项目简介

**FlyBuddy** 是一款基于氦气浮力与 AI 智能体的 **低空悬浮陪伴机器人**，结合语音交互、远程控制与轻量飞行系统，实现"可交流、可控制、可陪伴"的空中智能设备。

### ✨ 核心特性

- 🎮 **双模式控制** - Web 遥控 + AI 语音交互
- 🚁 **智能飞行** - 缓启停 + 差速转向算法
- 🤖 **AI 对话** - 接入 Coze 大模型（扣子）
- 🔊 **语音交互** - 百度 STT/TTS 语音识别合成
- 📡 **实时通信** - WebSocket 双向数据传输
- 📱 **跨平台** - 手机/电脑浏览器直接控制

---

## 🎯 应用场景

| 场景 | 说明 |
|------|------|
| 🏠 **室内陪伴** | 房间/客厅悬浮互动 |
| 🎪 **展厅展示** | 科技展览互动机器人 |
| 🎤 **路演演示** | AI+IoT 教学演示 |
| 🎓 **教育场景** | STEM 创客教育 |

---

## 🚀 快速开始

### 前置要求

- [PlatformIO](https://platformio.org/) (推荐) 或 Arduino IDE
- ESP32-S3 开发板
- 基础电子元件（电机、舵机、麦克风等）

### 安装步骤

```bash
# 1. 克隆仓库
git clone https://github.com/YOUR_USERNAME/FlyBuddy.git
cd FlyBuddy

# 2. 安装依赖
pio lib install

# 3. 配置 WiFi 和 API 密钥
# 编辑 FlyBuddy_ESP32.ino 中的配置区域

# 4. 编译并上传
pio run -t upload

# 5. 监控串口
pio device monitor
```

### 使用方法

1. **连接 WiFi** - 上电后 ESP32 自动连接指定网络
2. **打开浏览器** - 访问 `http://<ESP32_IP地址>`
3. **开始控制** - 使用方向键或 AI 语音模式

---

## 🔌 硬件接线

### 主控板：ESP32-S3 DevKitC-1

#### 推进电机 (TB6612 x2)

| 功能 | GPIO 引脚 |
|------|-----------|
| MotorA IN1 | GPIO 42 |
| MotorA IN2 | GPIO 41 |
| MotorA PWM | GPIO 40 |
| MotorB IN1 | GPIO 39 |
| MotorB IN2 | GPIO 38 |
| MotorB PWM | GPIO 48 |

#### 方向舵机 (SG90)

| 功能 | GPIO 引脚 |
|------|-----------|
| Servo SIG | GPIO 15 |

#### 音频模块

| 模块 | 功能 | GPIO 引脚 |
|------|------|-----------|
| INMP441 | SCK | GPIO 4 |
| INMP441 | WS | GPIO 5 |
| INMP441 | SD | GPIO 6 |
| MAX98357A | BCLK | GPIO 8 |
| MAX98357A | LRC | GPIO 16 |
| MAX98357A | DIN | GPIO 7 |

#### 状态指示灯

| LED | GPIO 引脚 |
|-----|-----------|
| 红色 | GPIO 2 |
| 绿色 | GPIO 3 |

---

## 🖥️ 控制界面

### Web 控制面板

打开 `web_controller.html` 或访问 ESP32 的 IP 地址：

- **方向控制**：前进 / 后退 / 左转 / 右转
- **悬停模式**：自动保持位置
- **AI 语音**：与机器人对话
- **实时遥测**：油门 / 转向 / 运行时间

### API 接口

```bash
# HTTP 控制
GET /cmd?forward    # 前进
GET /cmd?backward   # 后退
GET /cmd?left       # 左转
GET /cmd?right      # 右转
GET /cmd?hover      # 悬停
GET /cmd?stop       # 停止

# 状态查询
GET /status         # 获取系统状态 JSON
```

### WebSocket 协议

```javascript
// 发送指令
ws.send(JSON.stringify({ cmd: "forward", throttle: 0.6, steering: 0 }));

// 接收状态
// { type: "status", mode: 1, throttle: 0.60, steering: 0.00, uptime: 120 }
```

---

## 🏗️ 系统架构

```
┌─────────────────────────────────────────┐
│              用户层 (User)              │
│     浏览器 / 手机 / AR眼镜              │
└──────────────┬──────────────────────────┘
               │ WebSocket / HTTP
               ▼
┌─────────────────────────────────────────┐
│           AI Agent 层 (上位机)           │
│  ┌─────────┐ ┌──────────┐ ┌──────────┐ │
│  │ Whisper │ │ Coze LLM │ │ BaiduTTS │ │
│  │  STT    │ │  对话    │ │  语音    │ │
│  └─────────┘ └──────────┘ └──────────┘ │
└──────────────┬──────────────────────────┘
               │ WiFi (指令下发)
               ▼
┌─────────────────────────────────────────┐
│          控制层 (ESP32-S3)              │
│  ┌──────────┐ ┌──────────┐ ┌─────────┐ │
│  │ 指令解析  │ │ PWM控制  │ │状态回传 │ │
│  └──────────┘ └──────────┘ └─────────┘ │
└──────────────┬──────────────────────────┘
               │ 电信号
               ▼
┌─────────────────────────────────────────┐
│            硬件执行层                    │
│  ┌──────┐ ┌──────┐ ┌──────┐ ┌──────┐  │
│  │电机A │ │电机B │ │ 舵机 │ │ 气球 │  │
│  └──────┘ └──────┘ └──────┘ └──────┘  │
└─────────────────────────────────────────┘
```

---

## 📦 技术栈

| 类别 | 技术 |
|------|------|
| **主控芯片** | ESP32-S3 (Xtensa LX7) |
| **开发框架** | Arduino Framework (PlatformIO) |
| **通信协议** | WiFi (HTTP + WebSocket) |
| **AI 服务** | Coze (扣子) 大模型 |
| **语音服务** | 百度智能云 STT/TTS |
| **前端技术** | HTML5 + CSS3 + JavaScript |
| **序列化** | ArduinoJson v7 |

---

## ⚙️ 配置说明

### WiFi 设置

```cpp
const char* ssid = "your_wifi_name";
const char* password = "your_password";
```

### API 密钥配置

```cpp
// 百度智能云 (STT/TTS)
const char* baidu_api_key = "YOUR_API_KEY";
const char* baidu_secret_key = "YOUR_SECRET_KEY";

// Coze 大模型
const String coze_apiKey = "pat_your_token";
const String botId = "your_bot_id";
```

> ⚠️ **安全提示**：请勿将包含真实 API 密钥的代码公开提交！

---

## 🎛️ 飞行控制参数

### 缓启动/缓停止

```cpp
#define RAMP_INTERVAL       10    // 更新周期 (ms)
#define RAMP_THROTTLE_STEP  0.05  // 油门变化步进
#define RAMP_STEERING_STEP  0.1   // 转向变化步进
```

### 控制范围

| 参数 | 范围 | 说明 |
|------|------|------|
| Throttle | -1.0 ~ 1.0 | 负=后退, 正=前进 |
| Steering | -1.0 ~ 1.0 | 负=左转, 正=右转 |
| Servo Angle | -90° ~ 90° | 方向舵机角度 |

---

## 📊 项目结构

```
FlyBuddy/
├── FlyBuddy_ESP32.ino      # ESP32 主固件代码
├── web_controller.html     # Web 控制面板
├── platformio.ini          # PlatformIO 编译配置
├── .gitignore             # Git 忽略规则
└── README.md              # 项目文档 (本文件)
```

### 代码架构 (10大模块)

```
PART 1:  用户配置区域        ← WiFi/API密钥/网络参数
PART 2:  硬件引脚定义        ← 电机/舵机/I2S/LED接线
PART 3:  全局变量与系统参数   ← 状态机/飞行控制变量
PART 4:  函数声明
PART 5:  初始化函数          ← 硬件/WiFi/WebServer/WebSocket
PART 6:  主循环              ← 实时控制+心跳
PART 7:  飞行控制核心        ← 缓启动/差速转向/PWM输出
PART 8:  指令处理与通信       ← HTTP/WebSocket双协议
PART 9:  AI服务集成          ← 百度STT/TTS + Coze LLM
PART 10: 辅助功能            ← LED闪烁等
```

---

## 🔄 版本迭代规划

### V1 (当前版本) ✅
- [x] 基础飞行控制
- [x] WiFi 遥控
- [x] 简单 AI 指令接口
- [x] Web 控制界面

### V2 (开发中)
- [ ] 语音对话完整实现
- [ ] 自动巡航模式
- [ ] IMU 姿态稳定优化
- [ ] I2S 音频输入输出

### V3 (规划中)
- [ ] 视觉识别（跟随人）
- [ ] 情绪表达（灯光/动作）
- [ ] 多机器人协同
- [ ] AR 眼镜控制支持

---

## ⚠️ 关键约束

### 重量限制 (重要!)

| 模块 | 重量 |
|------|------|
| ESP32 | ~8g |
| 电池 | ~15g |
| 电机 | ~10g |
| 结构 | ~10g |
| **总计** | **~43g (< 50g浮力)** |

> 👉 总重量必须 < 氦气气球提供的浮力 (~50g)

### 已知问题及解决方案

| 问题 | 解决方案 |
|------|----------|
| 气球易旋转 | 尾翼结构 + 重心下移 |
| 空气扰动影响 | PID 姿态稳定 (V2) |
| 续航受限 (~10-20min) | 低功耗模式 + 大容量电池 |
| 控制延迟 | 本地边缘计算优化 |

---

## 📈 成功标准 (KPI)

- ✅ 可稳定悬浮 ≥ 5分钟
- ✅ 控制响应延迟 < 200ms
- ✅ AI 对话成功率 ≥ 90%
- ✅ 用户体验评分 ≥ 4/5

---

## 🏆 参赛信息

| 项目 | 内容 |
|------|------|
| **比赛名称** | Flux 南客松 S2 |
| **项目名称** | FlyBuddy - AI飞行陪伴机器人 |
| **赛道** | AIoT 智能硬件 |
| **标签** | AI · IoT · 机器人 · 飞行器 |

---

## 🤝 参与贡献

欢迎提交 Issue 和 Pull Request！

1. Fork 本仓库
2. 创建特性分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'Add some amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 开启 Pull Request

---

## 📄 许可证

本项目基于 [MIT License](LICENSE) 开源。

---

## 🙏 致谢

- [Espressif](https://www.espressif.com/) - ESP32-S3 芯片
- [百度智能云](https://console.bce.baidu.com/ai/) - 语音识别/合成服务
- [Coze 扣子](https://www.coze.cn/) - AI 大模型平台
- [Arduino](https://www.arduino.cc/) & [PlatformIO](https://platformio.org/) - 开发工具链

---

## 📮 联系方式

- **项目地址**: [GitHub Repository](https://github.com/YOUR_USERNAME/FlyBuddy)
- **问题反馈**: [Issues](https://github.com/YOUR_USERNAME/FlyBuddy/issues)

---

<div align="center">

**⭐ 如果这个项目对你有帮助，请给一个 Star！⭐**

Made with ❤️ for the Open Source Community

</div>

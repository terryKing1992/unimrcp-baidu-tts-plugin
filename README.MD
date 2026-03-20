# UniMRCP 百度 TTS 插件编译安装指南

## 目录

1. [环境要求](#环境要求)
2. [获取源码](#获取源码)
3. [安装依赖](#安装依赖)
4. [编译安装](#编译安装)
5. [配置说明](#配置说明)
6. [启动服务](#启动服务)
7. [测试验证](#测试验证)
8. [常见问题解决](#常见问题解决)

---

## 环境要求

- 操作系统：Linux (Ubuntu 20.04/22.04 或其他发行版)
- 编译器：GCC/G++ (支持 C99)
- CMake：2.8 及以上版本

---

## 获取源码

### 1. UniMRCP 源码

```bash
# 克隆 UniMRCP 仓库
git clone https://github.com/unimrcp/unimrcp.git
cd unimrcp
```

### 2. 百度 TTS 插件

百度 TTS 插件源码位于 `plugins/baidu-synth/` 目录下。

---

## 安装依赖

### Ubuntu/Debian

```bash
# 更新包列表
apt-get update

# 安装编译工具
apt-get install -y build-essential cmake pkg-config

# 安装 UniMRCP 依赖
apt-get install -y libapr1-dev libaprutil1-dev libtool autoconf

# 安装 SofiaSIP (SIP 协议栈)
apt-get install -y libsofia-sip-ua-dev

# 安装百度 TTS 插件依赖
apt-get install -y libcurl4-openssl-dev libjansson-dev libssl-dev

# 安装测试工具 (可选)
apt-get install -y sox ffmpeg
```

### CentOS/RHEL

```bash
# 安装 EPEL 源
yum install -y epel-release

# 安装编译工具
yum groupinstall -y "Development Tools"
yum install -y cmake pkgconfig

# 安装依赖
yum install -y apr-devel apr-util-devel libtool autoconf
yum install -y sofia-sip-devel
yum install -y libcurl-devel jansson-devel openssl-devel
```

---

## 编译安装

### 1. 创建构建目录

```bash
cd /path/to/unimrcp
mkdir -p build_dir
cd build_dir
```

### 2. 配置 CMake

```bash
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local/unimrcp
```

### 3. 编译

```bash
make -j$(nproc)
```

### 4. 安装

```bash
make install
```

### 5. 复制插件

```bash
# 创建插件目录
mkdir -p /usr/local/unimrcp/plugin

# 复制百度 TTS 插件
cp build_dir/plugins/baidu-synth/baidusynth.so /usr/local/unimrcp/plugin/
```

---

## 配置说明

### 1. 服务端配置

配置文件位置：`conf/unimrcpserver.xml`

#### 1.1 设置 IP 地址

```xml
<properties>
  <!-- 替换为实际服务器 IP -->
  <ip>YOUR_SERVER_IP</ip>
</properties>
```

#### 1.2 配置百度 TTS 引擎

```xml
<plugin-factory>
  <engine id="Baidu-TTS-1" name="baidusynth" enable="true">
    <max-channel-count>100</max-channel-count>
    <!-- 百度 API 密钥 -->
    <param name="api-key" value="YOUR_API_KEY"/>
    <param name="secret-key" value="YOUR_SECRET_KEY"/>
    <!-- API 地址 (可选，默认为百度官方地址) -->
    <param name="ws-url" value="https://tsn.baidu.com/text2audio"/>
    <!-- 默认语音参数 -->
    <param name="default-voice" value="0"/>
    <param name="default-rate" value="5"/>
    <param name="default-pitch" value="5"/>
    <param name="default-volume" value="5"/>
  </engine>
</plugin-factory>
```

#### 1.3 配置资源-引擎映射

在 MRCPv2 profile 中添加：

```xml
<mrcpv2-profile id="uni2">
  <sip-uas>SIP-Agent-1</sip-uas>
  <mrcpv2-uas>MRCPv2-Agent-1</mrcpv2-uas>
  <media-engine>Media-Engine-1</media-engine>
  <rtp-factory>RTP-Factory-1</rtp-factory>
  <rtp-settings>RTP-Settings-1</rtp-settings>

  <!-- 添加资源-引擎映射 -->
  <resource-engine-map>
    <resource id="speechsynth" engine="Baidu-TTS-1"/>
  </resource-engine-map>
</mrcpv2-profile>
```

#### 1.4 配置 SIP 传输 (重要)

由于 SofiaSIP 库的 bug，需要只使用 UDP 传输：

```xml
<sip-uas id="SIP-Agent-1" type="SofiaSIP">
  <sip-port>8060</sip-port>
  <!-- 只使用 UDP，避免 SofiaSIP 双栈绑定 bug -->
  <sip-transport>udp</sip-transport>
  <ua-name>UniMRCP SofiaSIP</ua-name>
  <sdp-origin>UniMRCPServer</sdp-origin>
</sip-uas>
```

### 2. 客户端配置

配置文件位置：`conf/unimrcpclient.xml` 或 `conf/client-profiles/unimrcp.xml`

#### 2.1 设置客户端 IP 和服务器地址

```xml
<properties>
  <ip>YOUR_CLIENT_IP</ip>
  <server-ip>YOUR_SERVER_IP</server-ip>
</properties>
```

#### 2.2 配置 SIP 设置

```xml
<sip-settings id="UniMRCP-SIP-Settings">
  <server-ip>YOUR_SERVER_IP</server-ip>
  <server-port>8060</server-port>
</sip-settings>
```

---

## 启动服务

### 1. 启动服务端

```bash
# 进入安装目录
cd /usr/local/unimrcp

# 前台运行 (调试用)
./bin/unimrcpserver -r . -o 3 -l 7

# 后台运行 (生产环境)
./bin/unimrcpserver -r . -o 3 -l 7 -d
```

**参数说明：**
- `-r` : 指定 root 目录（配置文件在 `{root}/conf/` 下）
- `-o` : 日志输出模式 (0=none, 1=console, 2=file, 3=both)
- `-l` : 日志级别 (0=emergency ... 7=debug)
- `-d` : 以守护进程方式运行

### 2. 验证端口

```bash
# 检查端口监听
ss -tlnp | grep -E "1544|1554"
ss -ulnp | grep 8060
```

**预期输出：**
```
LISTEN 0 4096 IP:1554 (RTSP)
LISTEN 0 4096 IP:1544 (MRCPv2)
UNCONN 0 0   IP:8060 (SIP/UDP)
```

### 3. 检查日志

```bash
# 查看日志
tail -f /usr/local/unimrcp/log/unimrcpserver_current.log
```

**成功启动的日志标志：**
```
[INFO] Task Started [SIP-Agent-1]
[INFO] Task Started [RTSP-Agent-1]
[INFO] Task Started [MRCPv2-Agent-1]
[INFO] Task Started [Media-Engine-1]
[INFO] Task Started [MRCP Server]
[INFO] Engine Opened [Baidu-TTS-1] status [success]
```

---

## 测试验证

### 1. 使用 umc 客户端测试

```bash
# 进入 umc 目录
cd /usr/local/unimrcp

# 启动 umc 客户端
./bin/umc -r .

# 在 umc 控制台执行
> run synth
```

### 2. 检查生成的音频文件

```bash
# 音频文件保存在 var/ 目录
ls -la /usr/local/unimrcp/var/*.pcm

# 播放 PCM 文件 (16-bit, 8000Hz, mono)
play -t s16le -r 8000 -c 1 /usr/local/unimrcp/var/synth-8kHz-*.pcm

# 或使用 aplay
aplay -t raw -f S16_LE -c 1 -r 8000 /usr/local/unimrcp/var/synth-8kHz-*.pcm
```

### 3. 使用 curl 直接测试百度 API

```bash
# 获取 access token
TOKEN=$(curl -s -X POST \
  'https://aip.baidubce.com/oauth/2.0/token?grant_type=client_credentials&client_id=YOUR_API_KEY&client_secret=YOUR_SECRET_KEY' \
  | grep -o '"access_token":"[^"]*"' | cut -d'"' -f4)

# 测试 TTS
curl -s --location --request POST 'https://tsn.baidu.com/text2audio' \
  --header 'Content-Type: application/x-www-form-urlencoded' \
  --data-urlencode "tok=$TOKEN" \
  --data-urlencode 'tex=你好世界' \
  --data-urlencode 'cuid=test' \
  --data-urlencode 'ctp=1' \
  --data-urlencode 'lan=zh' \
  --data-urlencode 'aue=5' \
  -o test.pcm

# 播放
play -t s16le -r 8000 -c 1 test.pcm
```

---

## 常见问题解决

### 问题 1：插件加载失败

**现象：**
```
Failed to Load DSO: baidusynth.so: cannot open shared object file
```

**原因：** 插件文件不存在或路径错误

**解决方案：**
```bash
# 确认插件文件存在
ls -la /usr/local/unimrcp/plugin/baidusynth.so

# 如果不存在，从编译目录复制
cp build_dir/plugins/baidu-synth/baidusynth.so /usr/local/unimrcp/plugin/
```

---

### 问题 2：No Engine Associated to Resource

**现象：**
```
No Engine Associated to Resource [speechsynth]
```

**原因：** 配置中缺少资源-引擎映射

**解决方案：** 在 profile 中添加 `resource-engine-map`：

```xml
<mrcpv2-profile id="uni2">
  ...
  <resource-engine-map>
    <resource id="speechsynth" engine="Baidu-TTS-1"/>
  </resource-engine-map>
</mrcpv2-profile>
```

---

### 问题 3：SIP Agent 启动失败，端口未监听

**现象：**
- 日志显示 `Start Task [SIP-Agent-1]`
- 但没有 `Task Started [SIP-Agent-1]`
- 端口 8060 未监听

**原因：** SofiaSIP 库的 bug，同时启用 UDP 和 TCP 传输时崩溃

**解决方案：** 只使用 UDP 传输：

```xml
<sip-transport>udp</sip-transport>
```

---

### 问题 4：客户端无法连接服务器

**现象：** umc 执行 `run synth` 后无响应，服务器无请求日志

**原因：** 客户端配置中未指定服务器地址

**解决方案：**

在 `conf/unimrcpclient.xml` 中：
```xml
<properties>
  <ip>CLIENT_IP</ip>
  <server-ip>SERVER_IP</server-ip>
</properties>
```

在 `conf/client-profiles/unimrcp.xml` 中：
```xml
<sip-settings id="UniMRCP-SIP-Settings">
  <server-ip>SERVER_IP</server-ip>
  <server-port>8060</server-port>
</sip-settings>
```

---

### 问题 5：音频播放有杂音

**现象：** 生成的 PCM 文件播放时有杂音，只能隐约听到语音

**原因：** 音频格式参数不匹配

**解决方案：**

百度 TTS 的 `aue` 参数说明：
| aue 值 | 格式 | 采样率 |
|--------|------|--------|
| 3 | mp3 | - |
| 4 | pcm | 16kHz |
| 5 | pcm | 8kHz |

确保播放参数匹配：
- 8kHz PCM: `play -t s16le -r 8000 -c 1 file.pcm`
- 16kHz PCM: `play -t s16le -r 16000 -c 1 file.pcm`

---

### 问题 6：获取百度 Access Token 失败

**现象：**
```
Baidu TTS: Failed to get access token
```

**原因：**
1. API Key 或 Secret Key 配置错误
2. 网络无法访问百度 API

**解决方案：**

1. 检查配置：
```xml
<param name="api-key" value="YOUR_API_KEY"/>
<param name="secret-key" value="YOUR_SECRET_KEY"/>
```

2. 测试网络：
```bash
curl -X POST 'https://aip.baidubce.com/oauth/2.0/token?grant_type=client_credentials&client_id=YOUR_API_KEY&client_secret=YOUR_SECRET_KEY'
```

3. 检查防火墙是否允许访问 `aip.baidubce.com` 和 `tsn.baidu.com`

---

### 问题 7：音频数据写入后立即被清空

**现象：** 音频文件开头是大量静音数据

**原因：** 同步 HTTP 请求完成后，音频数据还没播放就触发了完成回调

**解决方案：** 确保使用最新版本的插件代码，已修复此问题：
- 使用 `audio_write_complete` 标志
- 在流读取完成后再发送 SPEAK-COMPLETE

---

## 目录结构

```
/usr/local/unimrcp/
├── bin/                    # 可执行文件
│   ├── unimrcpserver      # 服务端
│   ├── unimrcpclient      # 客户端
│   └── umc                # 测试客户端
├── conf/                   # 配置文件
│   ├── unimrcpserver.xml  # 服务端配置
│   ├── unimrcpclient.xml  # 客户端配置
│   ├── client-profiles/   # 客户端 profile
│   └── umc-scenarios/     # umc 测试场景
├── log/                    # 日志目录
├── plugin/                 # 插件目录
│   └── baidusynth.so      # 百度 TTS 插件
└── var/                    # 运行时数据
    └── *.pcm              # 生成的音频文件
```

---

## 端口说明

| 端口 | 协议 | 用途 |
|------|------|------|
| 8060 | UDP | SIP 信令 (MRCPv2) |
| 1544 | TCP | MRCPv2 媒体控制 |
| 1554 | TCP | RTSP 信令 (MRCPv1) |
| 5000-6000 | UDP | RTP 媒体流 |

---

## 百度 TTS API 参数

| 参数 | 说明 | 示例值 |
|------|------|--------|
| tok | access_token | 从 OAuth 获取 |
| tex | 合成的文本 | 你好世界 |
| cuid | 客户端标识 | unimrcp_server |
| ctp | 客户端类型 | 1 (WebAPI) |
| lan | 语言 | zh |
| spd | 语速 | 0-15，默认 5 |
| pit | 音调 | 0-15，默认 5 |
| vol | 音量 | 0-15，默认 5 |
| per | 发音人 | 0-511 |
| aue | 音频格式 | 3=mp3, 4=16k pcm, 5=8k pcm |

---

## 参考资料

- [UniMRCP 官方文档](https://unimrcp.org/)
- [UniMRCP GitHub](https://github.com/unimrcp/unimrcp)
- [百度语音合成 API](https://ai.baidu.com/ai-doc/SPEECH/Nk38y8pbm)
- [SofiaSIP 项目](https://github.com/nplab/sofia-sip)
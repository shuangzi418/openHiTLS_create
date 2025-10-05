# Secure Chat Client

基于商用密码和openHiTLS的即时通信系统客户端实现

## 项目简介

本项目是基于论文《一种基于商用密码的即时通信系统的设计与实现》的C++代码实现，采用了openHiTLS密码库来提供商用密码算法支持。系统实现了端到端加密、国密算法支持、TLS安全传输等核心功能。

## 功能特性

### 核心功能
- ✅ **端到端加密通信** - 使用SM2/SM3/SM4国密算法
- ✅ **TLS安全传输** - 基于openHiTLS的安全传输层
- ✅ **用户管理** - 注册、登录、好友关系管理
- ✅ **群组聊天** - 支持群组创建和管理
- ✅ **消息处理** - 可靠消息传输和确认机制
- ✅ **在线状态** - 用户在线状态管理

### 技术特性
- 🔒 **商用密码支持** - SM2/SM3/SM4国密算法
- 🛡️ **TLS/TLCP协议** - 支持国密TLS协议
- 🔄 **可靠传输** - 消息确认和重传机制
- 👥 **用户系统** - 完整的用户和好友管理
- 🏢 **群组功能** - 群组聊天和管理
- 📱 **跨平台** - 支持Windows、Linux、macOS

## 系统架构

```
┌─────────────────────────────────────────┐
│           Secure Chat Client            │
├─────────────────────────────────────────┤
│         SecureChatClient (主接口)        │
├─────────────────────────────────────────┤
│  CryptoManager  │  NetworkManager        │
│  (加密管理)     │  (网络通信)            │
├─────────────────┼────────────────────────┤
│  MessageProcessor│  UserManager          │
│  (消息处理)     │  (用户管理)            │
├─────────────────┴────────────────────────┤
│           openHiTLS Crypto Library       │
├─────────────────────────────────────────┤
│           TCP/UDP Network Layer          │
└─────────────────────────────────────────┘
```

## 快速开始

### 环境要求

- **编译器**: g++ 7.0+ 或 clang++ 5.0+
- **C++标准**: C++17
- **依赖库**:
  - pthread
  - OpenSSL
  - openHiTLS

### 安装依赖

#### Ubuntu/Debian
```bash
sudo apt-get update
sudo apt-get install build-essential libssl-dev libpthread-stubs0-dev
```

#### CentOS/RHEL
```bash
sudo yum groupinstall "Development Tools"
sudo yum install openssl-devel
```

#### macOS
```bash
brew install openssl
```

### 安装openHiTLS

1. 下载openHiTLS源码
```bash
git clone https://gitcode.com/openhitls/openhitls.git
cd openhitls
```

2. 编译安装
```bash
mkdir build
cd build
cmake ..
make && sudo make install
```

### 编译项目

1. 克隆本项目
```bash
git clone <repository-url>
cd secure-chat-client
```

2. 生成测试证书
```bash
make generate_certs
```

3. 编译项目
```bash
make
```

4. 运行程序
```bash
./output/secure_chat_client
```

## 使用说明

### 启动客户端

```bash
./output/secure_chat_client
```

### 基本命令

#### 用户管理
```
# 注册用户
register <username> <password> [display_name]

# 登录
login <username> <password>

# 登出
logout

# 设置状态
status <online/offline/away/busy>

# 查看用户信息
info <user_id>
```

#### 好友管理
```
# 添加好友
add_friend <user_id>

# 查看好友列表
friends
```

#### 消息通信
```
# 发送文本消息
send <recipient_id> <message>

# 发送加密消息
send_enc <recipient_id> <message>
```

#### 连接管理
```
# 连接服务器
connect <host> <port>

# 断开连接
disconnect

# 退出程序
quit
```

### 示例会话

```
=== Secure Chat Client ===
Based on openHiTLS and commercial cryptography
Type 'help' for available commands.
> register alice password123 Alice Smith
Registration successful!
> login alice password123
Login successful!
> connect localhost 8080
Connecting to localhost:8080...
[Connection status]: Connected
> add_friend bob
Friend request sent!
> send bob Hello, this is a secure message!
Message sent!
[Message from bob]: Hi Alice! Received your message.
> quit
```

## 开发指南

### 项目结构

```
secure-chat-client/
├── include/                 # 头文件
│   ├── crypto_manager.h    # 加密管理器
│   ├── network_manager.h   # 网络管理器
│   ├── message_processor.h # 消息处理器
│   ├── user_manager.h      # 用户管理器
│   └── secure_chat_client.h # 主客户端接口
├── src/                    # 源文件
│   ├── crypto_manager.cpp
│   ├── network_manager.cpp
│   ├── message_processor.cpp
│   ├── user_manager.cpp
│   └── secure_chat_client.cpp
├── main.cpp               # 主程序入口
├── Makefile              # 构建脚本
├── README.md             # 项目文档
└── certs/                # 证书目录
    ├── ca.crt           # CA证书
    ├── server.crt       # 服务器证书
    ├── server.key       # 服务器私钥
    ├── client.crt       # 客户端证书
    └── client.key       # 客户端私钥
```

### 核心类说明

#### SecureChatClient
主客户端类，提供统一的操作接口

#### CryptoManager
加密管理器，基于openHiTLS实现：
- SM2/SM3/SM4国密算法
- TLS/TLCP协议支持
- 密钥和证书管理

#### NetworkManager
网络通信管理器：
- TCP/UDP网络连接
- TLS安全传输
- 事件驱动架构

#### MessageProcessor
消息处理器：
- 消息序列化/反序列化
- 可靠传输机制
- 消息路由和分发

#### UserManager
用户管理器：
- 用户注册和认证
- 好友关系管理
- 群组管理
- 在线状态管理

### 扩展开发

#### 添加新功能

1. **新的消息类型**
   - 在`message_processor.h`中添加新的`MessageType`
   - 实现相应的序列化/反序列化逻辑
   - 在客户端添加处理逻辑

2. **新的加密算法**
   - 在`crypto_manager.h`中添加新算法接口
   - 使用openHiTLS实现算法
   - 更新加密选择逻辑

3. **新的网络协议**
   - 在`network_manager.h`中添加协议支持
   - 实现协议处理逻辑
   - 更新连接管理

### 调试和测试

#### 生成调试版本
```bash
make debug
```

#### 运行静态分析
```bash
make lint
```

#### 格式化代码
```bash
make format
```

## 安全考虑

### 密码安全
- 使用SHA256 + 随机盐存储密码
- 支持密码强度验证
- 定期密码更新提醒

### 通信安全
- 端到端SM2加密
- TLS传输层加密
- 消息完整性验证

### 身份认证
- 基于证书的身份验证
- 支持双因素认证扩展
- 会话管理和超时控制

## 性能优化

### 加密优化
- 使用openHiTLS的硬件加速
- 批量加密处理
- 密钥缓存机制

### 网络优化
- 连接池管理
- 消息压缩
- 智能重传策略

### 内存优化
- 对象池管理
- 智能指针使用
- 内存泄漏检测

## 故障排除

### 常见问题

1. **连接失败**
   - 检查服务器地址和端口
   - 验证证书有效性
   - 检查防火墙设置

2. **加密错误**
   - 确认openHiTLS安装正确
   - 检查证书和密钥文件
   - 验证算法支持

3. **编译错误**
   - 检查C++17支持
   - 确认依赖库安装
   - 查看详细错误信息

### 日志和调试

启用调试模式：
```bash
make debug
./output/secure_chat_client
```

查看详细日志：
```cpp
// 在代码中添加调试输出
#ifdef DEBUG
    std::cout << "[DEBUG] " << message << std::endl;
#endif
```

## 许可证

本项目基于Mulan PSL v2开源协议，与openHiTLS使用相同的许可证。

## 贡献指南

欢迎提交Issue和Pull Request来改进项目！

### 开发环境设置

1. Fork项目
2. 创建功能分支
3. 提交更改
4. 创建Pull Request

### 代码规范

- 使用C++17标准
- 遵循Google C++ Style Guide
- 添加适当的注释
- 编写单元测试

## 联系方式

如有问题或建议，请通过以下方式联系：

- 提交Issue
- 发送邮件
- 参与社区讨论

## 致谢

感谢以下项目和社区的支持：

- [openHiTLS](https://gitcode.com/openhitls) - 开源密码库
- [OpenSSL](https://www.openssl.org/) - 开源SSL/TLS库
- 论文作者秦洪保教授和徐欣教授的杰出工作

---

**注意**: 本项目仅供学习和研究使用，在实际部署前请进行充分的安全评估和测试。
#!/bin/bash

# Secure Chat Client Demo Script
# 基于商用密码的即时通信系统演示脚本

echo "==================================="
echo "Secure Chat Client Demo"
echo "基于openHiTLS和商用密码的即时通信系统"
echo "==================================="

# 检查是否已编译
if [ ! -f "output/secure_chat_client" ]; then
    echo "请先编译项目: make"
    exit 1
fi

# 生成证书（如果不存在）
if [ ! -d "certs" ]; then
    echo "生成测试证书..."
    make generate_certs
fi

echo ""
echo "=== 演示功能 ==="
echo "1. 用户注册和登录"
echo "2. 好友添加和管理"
echo "3. 加密消息通信"
echo "4. 在线状态管理"
echo "5. 群组聊天功能"
echo ""

# 启动服务器（在后台）
echo "启动服务器..."
./output/secure_chat_client server &
SERVER_PID=$!
sleep 2

# 启动客户端1（Alice）
echo "启动Alice的客户端..."
gnome-terminal --title="Alice - Secure Chat" -- ./output/secure_chat_client

sleep 1

# 启动客户端2（Bob）
echo "启动Bob的客户端..."
gnome-terminal --title="Bob - Secure Chat" -- ./output/secure_chat_client

echo ""
echo "=== 使用说明 ==="
echo "在两个终端窗口中，您可以："
echo "1. 使用 'register' 命令注册新用户"
echo "2. 使用 'login' 命令登录"
echo "3. 使用 'add_friend' 命令添加好友"
echo "4. 使用 'send' 或 'send_enc' 发送消息"
echo "5. 使用 'help' 查看所有命令"
echo ""
echo "按Ctrl+C停止演示"

# 等待用户中断
wait $SERVER_PID
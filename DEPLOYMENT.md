# 部署指南

## 系统要求

### 最低要求
- **操作系统**: Linux (Ubuntu 18.04+, CentOS 7+)
- **内存**: 512MB RAM
- **存储**: 100MB 可用空间
- **网络**: TCP端口访问权限

### 推荐配置
- **操作系统**: Linux (Ubuntu 20.04+, CentOS 8+)
- **内存**: 1GB RAM
- **存储**: 500MB 可用空间
- **CPU**: 2核心

## 部署步骤

### 1. 环境准备

#### 安装依赖
```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install -y build-essential libssl-dev libpthread-stubs0-dev git cmake

# CentOS/RHEL
sudo yum groupinstall -y "Development Tools"
sudo yum install -y openssl-devel git cmake
```

#### 安装openHiTLS
```bash
# 下载源码
git clone https://gitcode.com/openhitls/openhitls.git
cd openhitls

# 编译安装
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install

# 配置库路径
echo '/usr/local/lib' | sudo tee /etc/ld.so.conf.d/hitls.conf
sudo ldconfig
```

### 2. 源码部署

#### 获取源码
```bash
git clone <repository-url>
cd secure-chat-client
```

#### 编译项目
```bash
# 生成证书
make generate_certs

# 编译
make -j$(nproc)

# 验证编译
ls -la output/secure_chat_client
```

#### 安装系统服务
```bash
# 创建服务用户
sudo useradd -r -s /bin/false securechat

# 安装程序
sudo mkdir -p /opt/securechat
sudo cp -r output/* /opt/securechat/
sudo chown -R securechat:securechat /opt/securechat
sudo chmod +x /opt/securechat/secure_chat_client

# 创建系统服务
sudo tee /etc/systemd/system/securechat.service > /dev/null <<EOF
[Unit]
Description=Secure Chat Client Service
After=network.target

[Service]
Type=simple
User=securechat
Group=securechat
WorkingDirectory=/opt/securechat
ExecStart=/opt/securechat/secure_chat_client
Restart=always
RestartSec=10

[Install]
WantedBy=multi-user.target
EOF

# 启用服务
sudo systemctl daemon-reload
sudo systemctl enable securechat
```

### 3. Docker部署

#### 创建Dockerfile
```dockerfile
FROM ubuntu:20.04

# 安装依赖
RUN apt-get update && apt-get install -y \
    build-essential \
    libssl-dev \
    libpthread-stubs0-dev \
    git \
    cmake \
    && rm -rf /var/lib/apt/lists/*

# 安装openHiTLS
RUN git clone https://gitcode.com/openhitls/openhitls.git /tmp/openhitls \
    && cd /tmp/openhitls \
    && mkdir build && cd build \
    && cmake .. \
    && make -j$(nproc) \
    && make install \
    && echo '/usr/local/lib' > /etc/ld.so.conf.d/hitls.conf \
    && ldconfig \
    && rm -rf /tmp/openhitls

# 复制源码
COPY . /app
WORKDIR /app

# 编译
RUN make generate_certs \
    && make -j$(nproc)

# 暴露端口
EXPOSE 8080

# 运行程序
CMD ["./output/secure_chat_client"]
```

#### 构建和运行
```bash
# 构建镜像
docker build -t secure-chat-client .

# 运行容器
docker run -d \
  --name securechat \
  -p 8080:8080 \
  -v /path/to/certs:/opt/securechat/certs \
  secure-chat-client
```

### 4. Kubernetes部署

#### 创建ConfigMap
```yaml
apiVersion: v1
kind: ConfigMap
metadata:
  name: securechat-config
data:
  server.conf: |
    host=0.0.0.0
    port=8080
    cert_path=/etc/securechat/certs/server.crt
    key_path=/etc/securechat/certs/server.key
```

#### 创建Deployment
```yaml
apiVersion: apps/v1
kind: Deployment
metadata:
  name: securechat-deployment
spec:
  replicas: 3
  selector:
    matchLabels:
      app: securechat
  template:
    metadata:
      labels:
        app: securechat
    spec:
      containers:
      - name: securechat
        image: secure-chat-client:latest
        ports:
        - containerPort: 8080
        volumeMounts:
        - name: config
          mountPath: /etc/securechat
        - name: certs
          mountPath: /etc/securechat/certs
          readOnly: true
      volumes:
      - name: config
        configMap:
          name: securechat-config
      - name: certs
        secret:
          secretName: securechat-certs
```

#### 创建Service
```yaml
apiVersion: v1
kind: Service
metadata:
  name: securechat-service
spec:
  selector:
    app: securechat
  ports:
  - protocol: TCP
    port: 8080
    targetPort: 8080
  type: LoadBalancer
```

### 5. 配置管理

#### 配置文件示例
```ini
# /etc/securechat/securechat.conf
[server]
host=0.0.0.0
port=8080
max_connections=1000

[crypto]
cert_path=/etc/securechat/certs/server.crt
key_path=/etc/securechat/certs/server.key
ca_path=/etc/securechat/certs/ca.crt
enable_sm4=true
enable_sm2=true

[security]
session_timeout=1800
max_retry_count=3
enable_audit_log=true

[performance]
worker_threads=4
max_message_size=10485760
compression_enabled=true
```

#### 环境变量配置
```bash
export SECURECHAT_HOST=0.0.0.0
export SECURECHAT_PORT=8080
export SECURECHAT_CERT_PATH=/etc/securechat/certs/server.crt
export SECURECHAT_KEY_PATH=/etc/securechat/certs/server.key
export SECURECHAT_LOG_LEVEL=INFO
```

### 6. 监控和日志

#### 日志配置
```bash
# 创建日志目录
sudo mkdir -p /var/log/securechat
sudo chown securechat:securechat /var/log/securechat

# 配置logrotate
sudo tee /etc/logrotate.d/securechat > /dev/null <<EOF
/var/log/securechat/*.log {
    daily
    missingok
    rotate 30
    compress
    delaycompress
    notifempty
    create 644 securechat securechat
    postrotate
        systemctl reload securechat
    endscript
}
EOF
```

#### 监控指标
```bash
# 创建监控脚本
sudo tee /usr/local/bin/securechat-monitor.sh > /dev/null <<EOF
#!/bin/bash
# SecureChat监控脚本

# 检查进程
if ! pgrep -f "secure_chat_client" > /dev/null; then
    echo "ERROR: SecureChat process not running"
    exit 1
fi

# 检查端口
if ! netstat -tlnp | grep -q ":8080"; then
    echo "ERROR: Port 8080 not listening"
    exit 1
fi

# 检查内存使用
MEMORY_USAGE=\$(ps aux | grep secure_chat_client | grep -v grep | awk '{print \$4}')
if (( \$(echo "\$MEMORY_USAGE > 80" | bc -l) )); then
    echo "WARNING: High memory usage: \$MEMORY_USAGE%"
fi

echo "SecureChat is healthy"
EOF

sudo chmod +x /usr/local/bin/securechat-monitor.sh
```

### 7. 安全加固

#### 系统安全
```bash
# 配置防火墙
sudo ufw allow 8080/tcp
sudo ufw enable

# 配置SELinux (CentOS/RHEL)
sudo setsebool -P httpd_can_network_connect 1
sudo semanage port -a -t http_port_t -p tcp 8080

# 限制资源使用
sudo tee /etc/security/limits.d/securechat.conf > /dev/null <<EOF
securechat soft nofile 65536
securechat hard nofile 65536
securechat soft nproc 4096
securechat hard nproc 4096
EOF
```

#### 证书管理
```bash
# 自动更新证书
sudo crontab -e
# 添加以下行
0 2 * * 1 /usr/local/bin/update-certs.sh
```

### 8. 备份和恢复

#### 数据备份
```bash
#!/bin/bash
# 备份脚本

BACKUP_DIR="/backup/securechat"
DATE=\$(date +%Y%m%d_%H%M%S)

# 创建备份目录
mkdir -p \$BACKUP_DIR

# 备份配置文件
tar -czf \$BACKUP_DIR/config_\$DATE.tar.gz /etc/securechat/

# 备份证书
tar -czf \$BACKUP_DIR/certs_\$DATE.tar.gz /opt/securechat/certs/

# 清理旧备份
find \$BACKUP_DIR -name "*.tar.gz" -mtime +7 -delete

echo "Backup completed: \$BACKUP_DIR"
```

#### 恢复脚本
```bash
#!/bin/bash
# 恢复脚本

if [ \$# -ne 1 ]; then
    echo "Usage: \$0 <backup_file>"
    exit 1
fi

BACKUP_FILE=\$1

# 停止服务
sudo systemctl stop securechat

# 恢复配置
tar -xzf \$BACKUP_FILE -C /

# 启动服务
sudo systemctl start securechat

echo "Restore completed"
```

### 9. 性能调优

#### 系统调优
```bash
# 网络优化
echo 'net.core.somaxconn = 65535' >> /etc/sysctl.conf
echo 'net.ipv4.tcp_max_syn_backlog = 65535' >> /etc/sysctl.conf
echo 'net.ipv4.ip_local_port_range = 1024 65535' >> /etc/sysctl.conf

# 文件句柄优化
echo 'fs.file-max = 6553560' >> /etc/sysctl.conf

# 应用配置
sysctl -p
```

#### 应用调优
```ini
# 配置文件调优
[performance]
worker_threads=8
max_message_size=20971520
compression_enabled=true
compression_level=6

[connection]
max_connections=5000
keepalive_timeout=300
read_timeout=30
write_timeout=30
```

## 故障排除

### 常见问题

1. **连接被拒绝**
   ```bash
   # 检查端口监听
   netstat -tlnp | grep 8080
   
   # 检查防火墙
   ufw status
   
   # 检查服务状态
   systemctl status securechat
   ```

2. **证书错误**
   ```bash
   # 验证证书
   openssl x509 -in /opt/securechat/certs/server.crt -text -noout
   
   # 检查证书有效期
   openssl x509 -in /opt/securechat/certs/server.crt -enddate -noout
   ```

3. **内存泄漏**
   ```bash
   # 使用valgrind检查
   valgrind --leak-check=full ./output/secure_chat_client
   ```

### 日志分析
```bash
# 查看实时日志
tail -f /var/log/securechat/securechat.log

# 搜索错误日志
grep -i error /var/log/securechat/securechat.log

# 统计错误数量
grep -c -i error /var/log/securechat/securechat.log
```

## 维护计划

### 日常维护
- 检查服务状态
- 监控资源使用
- 查看错误日志
- 备份配置文件

### 定期维护
- 更新系统补丁
- 更新证书
- 清理日志文件
- 性能优化

### 应急处理
- 服务重启
- 数据恢复
- 安全事件响应
- 故障转移

---

**注意**: 在生产环境部署前，请进行充分的测试和安全评估。
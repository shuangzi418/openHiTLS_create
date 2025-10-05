#include "network_manager.h"
#include "crypto_manager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <random>
#include <cstring>

// System headers
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#endif

namespace secure_im {

NetworkManager::NetworkManager() {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

NetworkManager::~NetworkManager() {
    stop();
    
#ifdef _WIN32
    WSACleanup();
#endif
}

void NetworkManager::setEventCallback(EventCallback callback) {
    event_callback_ = callback;
}

void NetworkManager::setMessageCallback(MessageCallback callback) {
    message_callback_ = callback;
}

bool NetworkManager::startServer(int port) {
    if (running_.load()) {
        std::cerr << "NetworkManager is already running" << std::endl;
        return false;
    }

    server_socket_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket_ < 0) {
        std::cerr << "Failed to create server socket" << std::endl;
        return false;
    }

    // 设置socket选项
    int opt = 1;
    setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, 
               reinterpret_cast<char*>(&opt), sizeof(opt));

    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(server_socket_, reinterpret_cast<sockaddr*>(&server_addr), 
             sizeof(server_addr)) < 0) {
        std::cerr << "Failed to bind server socket to port " << port << std::endl;
        close(server_socket_);
        return false;
    }

    if (listen(server_socket_, 10) < 0) {
        std::cerr << "Failed to listen on server socket" << std::endl;
        close(server_socket_);
        return false;
    }

    server_port_ = port;
    server_mode_ = true;
    running_ = true;

    // 启动服务器监听线程
    server_thread_ = std::thread(&NetworkManager::serverListenThread, this);
    
    // 启动事件分发线程
    event_dispatcher_thread_ = std::thread([this]() {
        while (running_.load()) {
            NetworkEvent event;
            {
                std::unique_lock<std::mutex> lock(event_queue_mutex_);
                event_queue_cv_.wait(lock, [this] { 
                    return !event_queue_.empty() || !running_.load(); 
                });
                
                if (!running_.load()) break;
                
                event = std::move(event_queue_.front());
                event_queue_.pop();
            }
            
            dispatchEvent(event);
        }
    });

    std::cout << "Server started on port " << port << std::endl;
    return true;
}

std::string NetworkManager::connectToServer(const std::string& host, int port) {
    if (!running_.load()) {
        running_ = true;
        
        // 启动事件分发线程
        event_dispatcher_thread_ = std::thread([this]() {
            while (running_.load()) {
                NetworkEvent event;
                {
                    std::unique_lock<std::mutex> lock(event_queue_mutex_);
                    event_queue_cv_.wait(lock, [this] { 
                        return !event_queue_.empty() || !running_.load(); 
                    });
                    
                    if (!running_.load()) break;
                    
                    event = std::move(event_queue_.front());
                    event_queue_.pop();
                }
                
                dispatchEvent(event);
            }
        });
    }

    std::string connection_id = generateConnectionId();
    
    // 启动客户端连接线程
    std::thread client_thread(&NetworkManager::clientConnectThread, 
                             this, host, port, connection_id);
    client_thread.detach();
    
    return connection_id;
}

void NetworkManager::disconnect(const std::string& connection_id) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        cleanupConnection(connection_id);
    }
}

bool NetworkManager::sendMessage(const std::string& connection_id, 
                                const std::vector<uint8_t>& data) {
    return sendData(connection_id, data);
}

bool NetworkManager::sendEncryptedMessage(const std::string& connection_id,
                                         const std::vector<uint8_t>& plaintext) {
    // 获取加密管理器实例
    auto& crypto = CryptoManager::getInstance();
    
    // 生成随机密钥和IV
    auto key = crypto.generateRandom(32);
    auto iv = crypto.generateRandom(16);
    
    // 使用SM4加密数据
    auto ciphertext = crypto.encryptSM4(plaintext, key, iv);
    
    // 组合加密数据：IV + 密钥长度 + 密钥 + 密文
    std::vector<uint8_t> encrypted_message;
    encrypted_message.reserve(iv.size() + sizeof(uint16_t) + key.size() + ciphertext.size());
    
    // 添加IV
    encrypted_message.insert(encrypted_message.end(), iv.begin(), iv.end());
    
    // 添加密钥长度
    uint16_t key_len = static_cast<uint16_t>(key.size());
    encrypted_message.push_back((key_len >> 8) & 0xff);
    encrypted_message.push_back(key_len & 0xff);
    
    // 添加密钥
    encrypted_message.insert(encrypted_message.end(), key.begin(), key.end());
    
    // 添加密文
    encrypted_message.insert(encrypted_message.end(), ciphertext.begin(), ciphertext.end());
    
    return sendData(connection_id, encrypted_message);
}

ConnectionState NetworkManager::getConnectionState(const std::string& connection_id) const {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        return it->second->state;
    }
    
    return ConnectionState::DISCONNECTED;
}

void NetworkManager::stop() {
    running_ = false;
    
    // 关闭服务器socket
    if (server_socket_ >= 0) {
        close(server_socket_);
        server_socket_ = -1;
    }
    
    // 等待服务器线程结束
    if (server_thread_.joinable()) {
        server_thread_.join();
    }
    
    // 清理所有连接
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        for (auto& pair : connections_) {
            cleanupConnection(pair.first);
        }
        connections_.clear();
    }
    
    // 通知事件队列
    event_queue_cv_.notify_all();
    
    // 等待事件分发线程结束
    if (event_dispatcher_thread_.joinable()) {
        event_dispatcher_thread_.join();
    }
    
    std::cout << "NetworkManager stopped" << std::endl;
}

void NetworkManager::serverListenThread() {
    while (running_.load()) {
        sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_socket = accept(server_socket_, 
                                  reinterpret_cast<sockaddr*>(&client_addr), 
                                  &client_len);
        
        if (client_socket < 0) {
            if (running_.load()) {
                std::cerr << "Failed to accept client connection" << std::endl;
            }
            continue;
        }
        
        std::string connection_id = generateConnectionId();
        
        // 创建新的连接
        auto connection = std::make_shared<Connection>();
        connection->socket_fd = client_socket;
        connection->connection_id = connection_id;
        connection->state = ConnectionState::CONNECTED;
        connection->remote_address = inet_ntoa(client_addr.sin_addr);
        connection->remote_port = ntohs(client_addr.sin_port);
        connection->last_activity = std::chrono::steady_clock::now();
        
        {
            std::lock_guard<std::mutex> lock(connections_mutex_);
            connections_[connection_id] = connection;
        }
        
        // 启动连接处理线程
        std::thread handler_thread(&NetworkManager::connectionHandlerThread, 
                                  this, connection_id);
        handler_thread.detach();
        
        // 分发连接建立事件
        NetworkEvent event;
        event.type = NetworkEventType::CONNECTION_ESTABLISHED;
        event.connection_id = connection_id;
        
        {
            std::lock_guard<std::mutex> lock(event_queue_mutex_);
            event_queue_.push(event);
            event_queue_cv_.notify_one();
        }
    }
}

void NetworkManager::clientConnectThread(const std::string& host, int port,
                                        const std::string& connection_id) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Failed to create client socket" << std::endl;
        return;
    }

    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr) <= 0) {
        std::cerr << "Invalid server address: " << host << std::endl;
        close(sock);
        return;
    }

    // 创建连接
    auto connection = std::make_shared<Connection>();
    connection->socket_fd = sock;
    connection->connection_id = connection_id;
    connection->state = ConnectionState::CONNECTING;
    connection->remote_address = host;
    connection->remote_port = port;
    connection->last_activity = std::chrono::steady_clock::now();
    
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        connections_[connection_id] = connection;
    }

    if (connect(sock, reinterpret_cast<sockaddr*>(&server_addr), 
                sizeof(server_addr)) < 0) {
        std::cerr << "Failed to connect to server" << std::endl;
        cleanupConnection(connection_id);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        connections_[connection_id]->state = ConnectionState::CONNECTED;
        connections_[connection_id]->last_activity = std::chrono::steady_clock::now();
    }

    // 分发连接建立事件
    NetworkEvent event;
    event.type = NetworkEventType::CONNECTION_ESTABLISHED;
    event.connection_id = connection_id;
    
    {
        std::lock_guard<std::mutex> lock(event_queue_mutex_);
        event_queue_.push(event);
        event_queue_cv_.notify_one();
    }

    // 启动连接处理线程
    connectionHandlerThread(connection_id);
}

void NetworkManager::connectionHandlerThread(const std::string& connection_id) {
    // 执行TLS握手
    if (!performTLSHandshake(connection_id, server_mode_.load())) {
        std::cerr << "TLS handshake failed for connection: " << connection_id << std::endl;
        cleanupConnection(connection_id);
        return;
    }

    // 分发握手完成事件
    NetworkEvent handshake_event;
    handshake_event.type = NetworkEventType::HANDSHAKE_COMPLETE;
    handshake_event.connection_id = connection_id;
    
    {
        std::lock_guard<std::mutex> lock(event_queue_mutex_);
        event_queue_.push(handshake_event);
        event_queue_cv_.notify_one();
    }

    // 主循环：接收数据
    while (running_.load()) {
        auto data = receiveData(connection_id);
        if (data.empty()) {
            // 连接断开
            break;
        }

        processReceivedMessage(connection_id, data);
    }

    cleanupConnection(connection_id);
}

bool NetworkManager::performTLSHandshake(const std::string& connection_id, bool is_server) {
    // 这里应该实现TLS握手逻辑
    // 简化实现，直接返回成功
    
    std::lock_guard<std::mutex> lock(connections_mutex_);
    auto it = connections_.find(connection_id);
    if (it == connections_.end()) {
        return false;
    }

    it->second->state = ConnectionState::HANDSHAKING;
    
    // 模拟握手过程
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    it->second->state = ConnectionState::SECURE_ESTABLISHED;
    it->second->last_activity = std::chrono::steady_clock::now();
    
    return true;
}

std::vector<uint8_t> NetworkManager::receiveData(const std::string& connection_id) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(connection_id);
    if (it == connections_.end() || it->second->socket_fd < 0) {
        return {};
    }

    int sock = it->second->socket_fd;
    
    // 读取数据长度
    uint32_t data_length;
    int bytes_received = recv(sock, reinterpret_cast<char*>(&data_length), 
                             sizeof(data_length), MSG_WAITALL);
    
    if (bytes_received != sizeof(data_length)) {
        return {};
    }

    data_length = ntohl(data_length);
    
    // 读取数据内容
    std::vector<uint8_t> data(data_length);
    bytes_received = recv(sock, reinterpret_cast<char*>(data.data()), 
                         data_length, MSG_WAITALL);
    
    if (bytes_received != static_cast<int>(data_length)) {
        return {};
    }

    it->second->last_activity = std::chrono::steady_clock::now();
    bytes_received_ += bytes_received + sizeof(data_length);
    messages_received_++;
    
    return data;
}

bool NetworkManager::sendData(const std::string& connection_id, 
                             const std::vector<uint8_t>& data) {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    auto it = connections_.find(connection_id);
    if (it == connections_.end() || it->second->socket_fd < 0) {
        return false;
    }

    int sock = it->second->socket_fd;
    
    // 发送数据长度
    uint32_t data_length = htonl(static_cast<uint32_t>(data.size()));
    int bytes_sent = send(sock, reinterpret_cast<const char*>(&data_length), 
                         sizeof(data_length), 0);
    
    if (bytes_sent != sizeof(data_length)) {
        return false;
    }

    // 发送数据内容
    bytes_sent = send(sock, reinterpret_cast<const char*>(data.data()), 
                     data.size(), 0);
    
    if (bytes_sent != static_cast<int>(data.size())) {
        return false;
    }

    it->second->last_activity = std::chrono::steady_clock::now();
    bytes_sent_ += bytes_sent + sizeof(data_length);
    messages_sent_++;
    
    return true;
}

void NetworkManager::processReceivedMessage(const std::string& connection_id,
                                           const std::vector<uint8_t>& data) {
    // 检查是否是加密消息（检查格式）
    if (data.size() >= 18) { // IV(16) + key_len(2) 的最小长度
        // 尝试解密消息
        auto& crypto = CryptoManager::getInstance();
        
        // 解析消息格式：IV + 密钥长度 + 密钥 + 密文
        std::vector<uint8_t> iv(data.begin(), data.begin() + 16);
        uint16_t key_len = (data[16] << 8) | data[17];
        
        if (data.size() >= 18 + key_len) {
            std::vector<uint8_t> key(data.begin() + 18, data.begin() + 18 + key_len);
            std::vector<uint8_t> ciphertext(data.begin() + 18 + key_len, data.end());
            
            // 解密数据
            auto plaintext = crypto.decryptSM4(ciphertext, key, iv);
            
            // 分发解密后的消息
            if (message_callback_) {
                message_callback_(connection_id, plaintext);
            }
            
            return;
        }
    }
    
    // 如果不是加密消息或解密失败，直接分发原始数据
    if (message_callback_) {
        message_callback_(connection_id, data);
    }
}

void NetworkManager::dispatchEvent(const NetworkEvent& event) {
    if (event_callback_) {
        event_callback_(event);
    }
}

std::string NetworkManager::generateConnectionId() {
    static std::atomic<uint64_t> counter{0};
    
    auto now = std::chrono::steady_clock::now();
    auto time_since_epoch = now.time_since_epoch();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch).count();
    
    std::stringstream ss;
    ss << std::hex << millis << "_" << counter++;
    
    return ss.str();
}

void NetworkManager::cleanupConnection(const std::string& connection_id) {
    auto it = connections_.find(connection_id);
    if (it != connections_.end()) {
        if (it->second->socket_fd >= 0) {
            close(it->second->socket_fd);
            it->second->socket_fd = -1;
        }
        
        it->second->state = ConnectionState::DISCONNECTED;
        
        // 分发连接断开事件
        NetworkEvent event;
        event.type = NetworkEventType::CONNECTION_LOST;
        event.connection_id = connection_id;
        
        {
            std::lock_guard<std::mutex> lock(event_queue_mutex_);
            event_queue_.push(event);
            event_queue_cv_.notify_one();
        }
    }
}

} // namespace secure_im
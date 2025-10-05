#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <map>

// Forward declarations
extern "C" {
    typedef struct HITLS_Ctx HITLS_Ctx;
}

namespace secure_im {

// 前向声明
class CryptoManager;
class MessageProcessor;

/**
 * @brief 网络连接状态
 */
enum class ConnectionState {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    HANDSHAKING,
    SECURE_ESTABLISHED,
    ERROR
};

/**
 * @brief 网络事件类型
 */
enum class NetworkEventType {
    CONNECTION_ESTABLISHED,
    CONNECTION_LOST,
    MESSAGE_RECEIVED,
    HANDSHAKE_COMPLETE,
    ERROR_OCCURRED
};

/**
 * @brief 网络事件
 */
struct NetworkEvent {
    NetworkEventType type;
    std::string connection_id;
    std::vector<uint8_t> data;
    std::string error_message;
};

/**
 * @brief 网络管理器 - 处理安全网络通信
 * 
 * 该类负责：
 * - TCP/UDP网络连接管理
 * - TLS/TLCP安全传输
 * - 消息收发处理
 * - 连接状态管理
 * - 事件分发
 */
class NetworkManager {
public:
    using EventCallback = std::function<void(const NetworkEvent&)>;
    using MessageCallback = std::function<void(const std::string&, const std::vector<uint8_t>&)>;

    NetworkManager();
    ~NetworkManager();

    /**
     * @brief 设置事件回调
     */
    void setEventCallback(EventCallback callback);

    /**
     * @brief 设置消息回调
     */
    void setMessageCallback(MessageCallback callback);

    /**
     * @brief 启动服务器
     * @param port 监听端口
     * @return 是否成功
     */
    bool startServer(int port);

    /**
     * @brief 连接服务器
     * @param host 服务器地址
     * @param port 服务器端口
     * @return 连接ID
     */
    std::string connectToServer(const std::string& host, int port);

    /**
     * @brief 断开连接
     */
    void disconnect(const std::string& connection_id);

    /**
     * @brief 发送消息
     */
    bool sendMessage(const std::string& connection_id, const std::vector<uint8_t>& data);

    /**
     * @brief 发送加密消息
     */
    bool sendEncryptedMessage(const std::string& connection_id, 
                             const std::vector<uint8_t>& plaintext);

    /**
     * @brief 获取连接状态
     */
    ConnectionState getConnectionState(const std::string& connection_id) const;

    /**
     * @brief 停止网络管理器
     */
    void stop();

    /**
     * @brief 是否正在运行
     */
    bool isRunning() const { return running_.load(); }

private:
    /**
     * @brief 连接信息
     */
    struct Connection {
        int socket_fd;
        std::string connection_id;
        ConnectionState state;
        std::shared_ptr<HITLS_Ctx> tls_ctx;
        std::string remote_address;
        int remote_port;
        std::chrono::steady_clock::time_point last_activity;
        
        Connection() : socket_fd(-1), state(ConnectionState::DISCONNECTED), 
                      remote_port(0) {}
    };

    /**
     * @brief 服务器监听线程
     */
    void serverListenThread();

    /**
     * @brief 客户端连接线程
     */
    void clientConnectThread(const std::string& host, int port, 
                            const std::string& connection_id);

    /**
     * @brief 连接处理线程
     */
    void connectionHandlerThread(const std::string& connection_id);

    /**
     * @brief 执行TLS握手
     */
    bool performTLSHandshake(const std::string& connection_id, bool is_server);

    /**
     * @brief 接收数据
     */
    std::vector<uint8_t> receiveData(const std::string& connection_id);

    /**
     * @brief 发送数据
     */
    bool sendData(const std::string& connection_id, const std::vector<uint8_t>& data);

    /**
     * @brief 处理接收到的消息
     */
    void processReceivedMessage(const std::string& connection_id, 
                               const std::vector<uint8_t>& data);

    /**
     * @brief 分发网络事件
     */
    void dispatchEvent(const NetworkEvent& event);

    /**
     * @brief 生成连接ID
     */
    std::string generateConnectionId();

    /**
     * @brief 清理连接
     */
    void cleanupConnection(const std::string& connection_id);

    /**
     * @brief 检查连接超时
     */
    void checkConnectionTimeouts();

private:
    std::atomic<bool> running_{false};
    std::atomic<bool> server_mode_{false};
    
    // 回调函数
    EventCallback event_callback_;
    MessageCallback message_callback_;
    
    // 连接管理
    std::map<std::string, std::shared_ptr<Connection>> connections_;
    mutable std::mutex connections_mutex_;
    
    // 服务器相关
    int server_socket_{-1};
    int server_port_{0};
    std::thread server_thread_;
    
    // 工作线程
    std::vector<std::thread> worker_threads_;
    
    // 事件队列
    std::queue<NetworkEvent> event_queue_;
    std::mutex event_queue_mutex_;
    std::condition_variable event_queue_cv_;
    std::thread event_dispatcher_thread_;
    
    // 依赖组件
    std::shared_ptr<CryptoManager> crypto_manager_;
    
    // 统计信息
    std::atomic<uint64_t> bytes_sent_{0};
    std::atomic<uint64_t> bytes_received_{0};
    std::atomic<uint64_t> messages_sent_{0};
    std::atomic<uint64_t> messages_received_{0};
};

} // namespace secure_im
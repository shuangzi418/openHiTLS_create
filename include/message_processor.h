#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <map>
#include <chrono>

namespace secure_im {

// 前向声明
class CryptoManager;
class NetworkManager;

/**
 * @brief 消息类型
 */
enum class MessageType {
    TEXT_MESSAGE,
    BINARY_MESSAGE,
    FILE_TRANSFER,
    KEY_EXCHANGE,
    HEARTBEAT,
    ACKNOWLEDGMENT,
    ERROR_MESSAGE,
    CONTROL_COMMAND
};

/**
 * @brief 消息优先级
 */
enum class MessagePriority {
    LOW,
    NORMAL,
    HIGH,
    CRITICAL
};

/**
 * @brief 消息状态
 */
enum class MessageStatus {
    PENDING,
    SENT,
    DELIVERED,
    FAILED,
    TIMEOUT
};

/**
 * @brief 消息头结构
 */
struct MessageHeader {
    MessageType type;
    MessagePriority priority;
    std::string message_id;
    std::string sender_id;
    std::string recipient_id;
    std::chrono::steady_clock::time_point timestamp;
    uint32_t payload_size;
    uint16_t version;
    uint16_t flags;
};

/**
 * @brief 即时消息结构
 */
struct InstantMessage {
    MessageHeader header;
    std::vector<uint8_t> payload;
    
    // 元数据
    MessageStatus status;
    int retry_count;
    std::chrono::steady_clock::time_point created_time;
    std::chrono::steady_clock::time_point last_retry_time;
    
    InstantMessage() : status(MessageStatus::PENDING), retry_count(0) {
        created_time = std::chrono::steady_clock::now();
        header.timestamp = created_time;
    }
};

/**
 * @brief 消息处理器 - 处理即时消息的编解码、路由和可靠传输
 * 
 * 该类负责：
 * - 消息序列化和反序列化
 * - 消息路由和转发
 * - 可靠传输机制（确认、重传）
 * - 消息加密和解密
 * - 消息存储和查询
 */
class MessageProcessor {
public:
    using MessageCallback = std::function<void(const InstantMessage&)>;
    using DeliveryCallback = std::function<void(const std::string&, MessageStatus)>;

    MessageProcessor();
    ~MessageProcessor();

    /**
     * @brief 设置消息接收回调
     */
    void setMessageCallback(MessageCallback callback);

    /**
     * @brief 设置消息投递状态回调
     */
    void setDeliveryCallback(DeliveryCallback callback);

    /**
     * @brief 创建文本消息
     */
    InstantMessage createTextMessage(const std::string& sender_id,
                                    const std::string& recipient_id,
                                    const std::string& text,
                                    MessagePriority priority = MessagePriority::NORMAL);

    /**
     * @brief 创建二进制消息
     */
    InstantMessage createBinaryMessage(const std::string& sender_id,
                                      const std::string& recipient_id,
                                      const std::vector<uint8_t>& data,
                                      MessagePriority priority = MessagePriority::NORMAL);

    /**
     * @brief 序列化消息
     */
    std::vector<uint8_t> serializeMessage(const InstantMessage& message);

    /**
     * @brief 反序列化消息
     */
    InstantMessage deserializeMessage(const std::vector<uint8_t>& data);

    /**
     * @brief 加密消息
     */
    std::vector<uint8_t> encryptMessage(const InstantMessage& message,
                                       const std::string& recipient_id);

    /**
     * @brief 解密消息
     */
    InstantMessage decryptMessage(const std::vector<uint8_t>& encrypted_data,
                                 const std::string& sender_id);

    /**
     * @brief 发送消息
     */
    bool sendMessage(const std::string& connection_id, const InstantMessage& message);

    /**
     * @brief 处理接收到的消息
     */
    void processReceivedMessage(const std::string& connection_id,
                               const std::vector<uint8_t>& data);

    /**
     * @brief 确认消息接收
     */
    void acknowledgeMessage(const std::string& message_id);

    /**
     * @brief 重试发送失败的消息
     */
    void retryFailedMessages();

    /**
     * @brief 清理过期的消息
     */
    void cleanupExpiredMessages();

    /**
     * @brief 启动消息处理器
     */
    void start();

    /**
     * @brief 停止消息处理器
     */
    void stop();

    /**
     * @brief 获取消息统计信息
     */
    struct Statistics {
        uint64_t messages_sent;
        uint64_t messages_received;
        uint64_t messages_failed;
        uint64_t messages_pending;
        double average_latency_ms;
    };
    
    Statistics getStatistics() const;

private:
    /**
     * @brief 生成消息ID
     */
    std::string generateMessageId();

    /**
     * @brief 计算消息哈希
     */
    std::string calculateMessageHash(const InstantMessage& message);

    /**
     * @brief 发送确认消息
     */
    void sendAcknowledgment(const std::string& message_id, const std::string& recipient_id);

    /**
     * @brief 处理确认消息
     */
    void handleAcknowledgment(const std::string& message_id);

    /**
     * @brief 重试消息发送
     */
    void retryMessage(const std::string& message_id);

    /**
     * @brief 消息重传线程
     */
    void messageRetryThread();

    /**
     * @brief 消息清理线程
     */
    void messageCleanupThread();

private:
    std::atomic<bool> running_{false};
    
    // 回调函数
    MessageCallback message_callback_;
    DeliveryCallback delivery_callback_;
    
    // 消息存储
    std::map<std::string, InstantMessage> sent_messages_;
    std::map<std::string, InstantMessage> received_messages_;
    std::map<std::string, InstantMessage> pending_messages_;
    mutable std::mutex messages_mutex_;
    
    // 重传管理
    std::map<std::string, std::chrono::steady_clock::time_point> retry_schedule_;
    std::mutex retry_mutex_;
    std::condition_variable retry_cv_;
    
    // 工作线程
    std::thread retry_thread_;
    std::thread cleanup_thread_;
    
    // 配置参数
    int max_retry_count_ = 3;
    std::chrono::milliseconds retry_interval_{1000};
    std::chrono::minutes message_ttl_{10};
    
    // 统计信息
    mutable std::mutex stats_mutex_;
    Statistics statistics_{};
    
    // 依赖组件
    std::shared_ptr<CryptoManager> crypto_manager_;
    std::shared_ptr<NetworkManager> network_manager_;
};

} // namespace secure_im
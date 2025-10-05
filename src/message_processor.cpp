#include "message_processor.h"
#include "crypto_manager.h"
#include "network_manager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <random>
#include <algorithm>

namespace secure_im {

MessageProcessor::MessageProcessor() {
    // 初始化统计信息
    statistics_ = {0, 0, 0, 0, 0.0};
}

MessageProcessor::~MessageProcessor() {
    stop();
}

void MessageProcessor::setMessageCallback(MessageCallback callback) {
    message_callback_ = callback;
}

void MessageProcessor::setDeliveryCallback(DeliveryCallback callback) {
    delivery_callback_ = callback;
}

InstantMessage MessageProcessor::createTextMessage(const std::string& sender_id,
                                                  const std::string& recipient_id,
                                                  const std::string& text,
                                                  MessagePriority priority) {
    InstantMessage message;
    
    message.header.type = MessageType::TEXT_MESSAGE;
    message.header.priority = priority;
    message.header.message_id = generateMessageId();
    message.header.sender_id = sender_id;
    message.header.recipient_id = recipient_id;
    message.header.timestamp = std::chrono::steady_clock::now();
    message.header.version = 1;
    message.header.flags = 0;
    
    // 将文本转换为字节数组
    message.payload.assign(text.begin(), text.end());
    message.header.payload_size = static_cast<uint32_t>(message.payload.size());
    
    return message;
}

InstantMessage MessageProcessor::createBinaryMessage(const std::string& sender_id,
                                                    const std::string& recipient_id,
                                                    const std::vector<uint8_t>& data,
                                                    MessagePriority priority) {
    InstantMessage message;
    
    message.header.type = MessageType::BINARY_MESSAGE;
    message.header.priority = priority;
    message.header.message_id = generateMessageId();
    message.header.sender_id = sender_id;
    message.header.recipient_id = recipient_id;
    message.header.timestamp = std::chrono::steady_clock::now();
    message.header.version = 1;
    message.header.flags = 0;
    
    message.payload = data;
    message.header.payload_size = static_cast<uint32_t>(message.payload.size());
    
    return message;
}

std::vector<uint8_t> MessageProcessor::serializeMessage(const InstantMessage& message) {
    std::vector<uint8_t> data;
    
    // 序列化消息头
    data.push_back(static_cast<uint8_t>(message.header.type));
    data.push_back(static_cast<uint8_t>(message.header.priority));
    
    // 消息ID (32字节)
    data.insert(data.end(), message.header.message_id.begin(), message.header.message_id.end());
    if (message.header.message_id.size() < 32) {
        data.resize(data.size() + 32 - message.header.message_id.size(), 0);
    }
    
    // 发送者ID (32字节)
    data.insert(data.end(), message.header.sender_id.begin(), message.header.sender_id.end());
    if (message.header.sender_id.size() < 32) {
        data.resize(data.size() + 32 - message.header.sender_id.size(), 0);
    }
    
    // 接收者ID (32字节)
    data.insert(data.end(), message.header.recipient_id.begin(), message.header.recipient_id.end());
    if (message.header.recipient_id.size() < 32) {
        data.resize(data.size() + 32 - message.header.recipient_id.size(), 0);
    }
    
    // 时间戳 (8字节)
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        message.header.timestamp.time_since_epoch()).count();
    
    for (int i = 7; i >= 0; i--) {
        data.push_back((timestamp >> (i * 8)) & 0xff);
    }
    
    // 版本和标志 (各2字节)
    data.push_back((message.header.version >> 8) & 0xff);
    data.push_back(message.header.version & 0xff);
    data.push_back((message.header.flags >> 8) & 0xff);
    data.push_back(message.header.flags & 0xff);
    
    // 负载大小 (4字节)
    for (int i = 3; i >= 0; i--) {
        data.push_back((message.header.payload_size >> (i * 8)) & 0xff);
    }
    
    // 负载数据
    data.insert(data.end(), message.payload.begin(), message.payload.end());
    
    return data;
}

InstantMessage MessageProcessor::deserializeMessage(const std::vector<uint8_t>& data) {
    InstantMessage message;
    size_t offset = 0;
    
    if (data.size() < 128) { // 最小消息头大小
        message.header.type = MessageType::ERROR_MESSAGE;
        return message;
    }
    
    // 反序列化消息头
    message.header.type = static_cast<MessageType>(data[offset++]);
    message.header.priority = static_cast<MessagePriority>(data[offset++]);
    
    // 消息ID
    message.header.message_id.assign(data.begin() + offset, data.begin() + offset + 32);
    offset += 32;
    
    // 发送者ID
    message.header.sender_id.assign(data.begin() + offset, data.begin() + offset + 32);
    offset += 32;
    
    // 接收者ID
    message.header.recipient_id.assign(data.begin() + offset, data.begin() + offset + 32);
    offset += 32;
    
    // 时间戳
    int64_t timestamp = 0;
    for (int i = 0; i < 8; i++) {
        timestamp = (timestamp << 8) | data[offset++];
    }
    message.header.timestamp = std::chrono::steady_clock::time_point(
        std::chrono::milliseconds(timestamp));
    
    // 版本和标志
    message.header.version = (data[offset] << 8) | data[offset + 1];
    offset += 2;
    message.header.flags = (data[offset] << 8) | data[offset + 1];
    offset += 2;
    
    // 负载大小
    message.header.payload_size = 0;
    for (int i = 0; i < 4; i++) {
        message.header.payload_size = (message.header.payload_size << 8) | data[offset++];
    }
    
    // 负载数据
    if (offset + message.header.payload_size <= data.size()) {
        message.payload.assign(data.begin() + offset, 
                              data.begin() + offset + message.header.payload_size);
    }
    
    return message;
}

std::vector<uint8_t> MessageProcessor::encryptMessage(const InstantMessage& message,
                                                     const std::string& recipient_id) {
    // 获取加密管理器实例
    auto& crypto = CryptoManager::getInstance();
    
    // 序列化消息
    auto serialized = serializeMessage(message);
    
    // 生成临时密钥对
    auto key_pair = crypto.generateSM2KeyPair();
    
    // 这里应该从密钥管理器获取接收者的公钥
    // 简化实现，使用固定的公钥
    std::vector<uint8_t> recipient_public_key(64, 0x55);
    
    // 使用SM2加密消息
    auto encrypted_data = crypto.encryptSM2(serialized, recipient_public_key);
    
    // 组合加密数据：临时公钥 + 加密数据
    std::vector<uint8_t> result;
    result.reserve(key_pair.first.size() + encrypted_data.size());
    result.insert(result.end(), key_pair.first.begin(), key_pair.first.end());
    result.insert(result.end(), encrypted_data.begin(), encrypted_data.end());
    
    return result;
}

InstantMessage MessageProcessor::decryptMessage(const std::vector<uint8_t>& encrypted_data,
                                               const std::string& sender_id) {
    // 获取加密管理器实例
    auto& crypto = CryptoManager::getInstance();
    
    if (encrypted_data.size() < 64) {
        // 数据格式错误
        InstantMessage error_msg;
        error_msg.header.type = MessageType::ERROR_MESSAGE;
        return error_msg;
    }
    
    // 分离临时公钥和加密数据
    std::vector<uint8_t> temp_public_key(encrypted_data.begin(), encrypted_data.begin() + 64);
    std::vector<uint8_t> ciphertext(encrypted_data.begin() + 64, encrypted_data.end());
    
    // 这里应该从密钥管理器获取自己的私钥
    // 简化实现，使用固定的私钥
    std::vector<uint8_t> private_key(32, 0xaa);
    
    // 使用SM2解密消息
    auto decrypted_data = crypto.decryptSM2(ciphertext, private_key);
    
    // 反序列化消息
    return deserializeMessage(decrypted_data);
}

bool MessageProcessor::sendMessage(const std::string& connection_id, 
                                  const InstantMessage& message) {
    // 这里应该通过网络管理器发送消息
    // 简化实现
    
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        sent_messages_[message.header.message_id] = message;
    }
    
    // 更新统计信息
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        statistics_.messages_sent++;
    }
    
    std::cout << "Message sent: " << message.header.message_id 
              << " from " << message.header.sender_id
              << " to " << message.header.recipient_id << std::endl;
    
    return true;
}

void MessageProcessor::processReceivedMessage(const std::string& connection_id,
                                             const std::vector<uint8_t>& data) {
    InstantMessage message;
    
    // 检查是否是加密消息
    if (data.size() > 64 && data[0] == 0x00) { // 简化的加密标记
        // 解密消息
        message = decryptMessage(data, ""); // 发送者ID应该从连接信息获取
    } else {
        // 直接反序列化
        message = deserializeMessage(data);
    }
    
    // 存储接收到的消息
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        received_messages_[message.header.message_id] = message;
    }
    
    // 发送确认
    sendAcknowledgment(message.header.message_id, message.header.sender_id);
    
    // 更新统计信息
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        statistics_.messages_received++;
    }
    
    // 调用消息回调
    if (message_callback_) {
        message_callback_(message);
    }
    
    std::cout << "Message received: " << message.header.message_id 
              << " from " << message.header.sender_id << std::endl;
}

void MessageProcessor::acknowledgeMessage(const std::string& message_id) {
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        auto it = sent_messages_.find(message_id);
        if (it != sent_messages_.end()) {
            it->second.status = MessageStatus::DELIVERED;
        }
    }
    
    // 调用投递状态回调
    if (delivery_callback_) {
        delivery_callback_(message_id, MessageStatus::DELIVERED);
    }
}

void MessageProcessor::retryFailedMessages() {
    std::vector<std::string> messages_to_retry;
    
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        for (const auto& pair : pending_messages_) {
            if (pair.second.retry_count < max_retry_count_ &&
                pair.second.status == MessageStatus::FAILED) {
                messages_to_retry.push_back(pair.first);
            }
        }
    }
    
    for (const auto& message_id : messages_to_retry) {
        retryMessage(message_id);
    }
}

void MessageProcessor::cleanupExpiredMessages() {
    auto now = std::chrono::steady_clock::now();
    std::vector<std::string> expired_messages;
    
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        
        for (const auto& pair : sent_messages_) {
            if (now - pair.second.created_time > message_ttl_) {
                expired_messages.push_back(pair.first);
            }
        }
        
        for (const auto& message_id : expired_messages) {
            sent_messages_.erase(message_id);
            pending_messages_.erase(message_id);
        }
        
        // 清理过期的接收消息
        expired_messages.clear();
        for (const auto& pair : received_messages_) {
            if (now - pair.second.created_time > message_ttl_) {
                expired_messages.push_back(pair.first);
            }
        }
        
        for (const auto& message_id : expired_messages) {
            received_messages_.erase(message_id);
        }
    }
}

void MessageProcessor::start() {
    if (running_.load()) {
        return;
    }
    
    running_ = true;
    
    // 启动重传线程
    retry_thread_ = std::thread(&MessageProcessor::messageRetryThread, this);
    
    // 启动清理线程
    cleanup_thread_ = std::thread(&MessageProcessor::messageCleanupThread, this);
    
    std::cout << "MessageProcessor started" << std::endl;
}

void MessageProcessor::stop() {
    running_ = false;
    
    retry_cv_.notify_all();
    
    if (retry_thread_.joinable()) {
        retry_thread_.join();
    }
    
    if (cleanup_thread_.joinable()) {
        cleanup_thread_.join();
    }
    
    std::cout << "MessageProcessor stopped" << std::endl;
}

MessageProcessor::Statistics MessageProcessor::getStatistics() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return statistics_;
}

std::string MessageProcessor::generateMessageId() {
    static std::atomic<uint64_t> counter{0};
    
    auto now = std::chrono::steady_clock::now();
    auto time_since_epoch = now.time_since_epoch();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch).count();
    
    std::stringstream ss;
    ss << "msg_" << std::hex << millis << "_" << counter++;
    
    return ss.str();
}

std::string MessageProcessor::calculateMessageHash(const InstantMessage& message) {
    auto& crypto = CryptoManager::getInstance();
    
    // 计算消息的哈希值
    std::vector<uint8_t> data_to_hash;
    data_to_hash.insert(data_to_hash.end(), 
                       message.header.message_id.begin(), message.header.message_id.end());
    data_to_hash.insert(data_to_hash.end(), 
                       message.header.sender_id.begin(), message.header.sender_id.end());
    data_to_hash.insert(data_to_hash.end(), 
                       message.header.recipient_id.begin(), message.header.recipient_id.end());
    data_to_hash.insert(data_to_hash.end(), message.payload.begin(), message.payload.end());
    
    auto hash = crypto.hashSM3(data_to_hash);
    
    // 转换为十六进制字符串
    std::stringstream ss;
    for (auto byte : hash) {
        ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
    }
    
    return ss.str();
}

void MessageProcessor::sendAcknowledgment(const std::string& message_id,
                                         const std::string& recipient_id) {
    // 创建确认消息
    InstantMessage ack_message;
    ack_message.header.type = MessageType::ACKNOWLEDGMENT;
    ack_message.header.priority = MessagePriority::HIGH;
    ack_message.header.message_id = generateMessageId();
    ack_message.header.sender_id = "system";
    ack_message.header.recipient_id = recipient_id;
    ack_message.header.timestamp = std::chrono::steady_clock::now();
    
    // 负载包含原始消息ID
    ack_message.payload.assign(message_id.begin(), message_id.end());
    ack_message.header.payload_size = static_cast<uint32_t>(ack_message.payload.size());
    
    // 发送确认消息
    // 这里应该通过网络管理器发送
    std::cout << "Sending acknowledgment for message: " << message_id << std::endl;
}

void MessageProcessor::handleAcknowledgment(const std::string& message_id) {
    acknowledgeMessage(message_id);
}

void MessageProcessor::retryMessage(const std::string& message_id) {
    {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        auto it = pending_messages_.find(message_id);
        if (it != pending_messages_.end()) {
            it->second.retry_count++;
            it->second.last_retry_time = std::chrono::steady_clock::now();
            it->second.status = MessageStatus::PENDING;
        }
    }
}

void MessageProcessor::messageRetryThread() {
    while (running_.load()) {
        std::unique_lock<std::mutex> lock(retry_mutex_);
        retry_cv_.wait_for(lock, retry_interval_, [this] { return !running_.load(); });
        
        if (!running_.load()) break;
        
        retryFailedMessages();
    }
}

void MessageProcessor::messageCleanupThread() {
    while (running_.load()) {
        std::this_thread::sleep_for(std::chrono::minutes(1));
        
        if (!running_.load()) break;
        
        cleanupExpiredMessages();
    }
}

} // namespace secure_im
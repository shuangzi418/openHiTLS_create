#pragma once

#include <memory>
#include <functional>
#include <string>
#include <vector>

#include "crypto_manager.h"
#include "network_manager.h"
#include "message_processor.h"
#include "user_manager.h"

namespace secure_im {

/**
 * @brief 安全即时通信客户端
 * 
 * 这是主要的客户端接口类，整合了所有功能模块：
 * - 加密管理
 * - 网络通信
 * - 消息处理
 * - 用户管理
 */
class SecureChatClient {
public:
    using MessageReceivedCallback = std::function<void(const std::string& sender_id, 
                                                        const std::string& message)>;
    using ConnectionStatusCallback = std::function<void(bool connected)>;
    using UserStatusCallback = std::function<void(const std::string& user_id, 
                                                 UserStatus status)>;

    SecureChatClient();
    ~SecureChatClient();

    /**
     * @brief 初始化客户端
     * @param cert_path 证书文件路径
     * @param key_path 私钥文件路径
     * @return 初始化是否成功
     */
    bool initialize(const std::string& cert_path, const std::string& key_path);

    /**
     * @brief 设置消息接收回调
     */
    void setMessageCallback(MessageReceivedCallback callback);

    /**
     * @brief 设置连接状态回调
     */
    void setConnectionStatusCallback(ConnectionStatusCallback callback);

    /**
     * @brief 设置用户状态回调
     */
    void setUserStatusCallback(UserStatusCallback callback);

    /**
     * @brief 连接到服务器
     */
    bool connectToServer(const std::string& host, int port);

    /**
     * @brief 断开连接
     */
    void disconnect();

    /**
     * @brief 用户登录
     */
    bool login(const std::string& username, const std::string& password);

    /**
     * @brief 用户注册
     */
    bool registerUser(const std::string& username, const std::string& password,
                     const std::string& display_name = "");

    /**
     * @brief 发送文本消息
     */
    bool sendTextMessage(const std::string& recipient_id, const std::string& message);

    /**
     * @brief 发送加密消息
     */
    bool sendEncryptedMessage(const std::string& recipient_id, const std::string& message);

    /**
     * @brief 添加好友
     */
    bool addFriend(const std::string& friend_id, const std::string& remark = "");

    /**
     * @brief 获取好友列表
     */
    std::vector<FriendRelation> getFriendList();

    /**
     * @brief 获取用户信息
     */
    UserInfo getUserInfo(const std::string& user_id);

    /**
     * @brief 更新用户信息
     */
    bool updateUserInfo(const UserInfo& info);

    /**
     * @brief 设置用户状态
     */
    void setUserStatus(UserStatus status);

    /**
     * @brief 获取当前用户ID
     */
    std::string getCurrentUserId() const { return current_user_id_; }

    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const;

    /**
     * @brief 检查是否已登录
     */
    bool isLoggedIn() const { return !current_user_id_.empty(); }

    /**
     * @brief 启动客户端
     */
    void start();

    /**
     * @brief 停止客户端
     */
    void stop();

private:
    /**
     * @brief 处理网络事件
     */
    void handleNetworkEvent(const NetworkEvent& event);

    /**
     * @brief 处理接收到的消息
     */
    void handleReceivedMessage(const std::string& connection_id, 
                              const std::vector<uint8_t>& data);

    /**
     * @brief 处理用户状态变更
     */
    void handleUserStatusChange(const std::string& user_id, UserStatus status);

    /**
     * @brief 处理好友请求
     */
    void handleFriendRequest(const FriendRelation& relation);

private:
    // 核心组件
    std::shared_ptr<CryptoManager> crypto_manager_;
    std::shared_ptr<NetworkManager> network_manager_;
    std::shared_ptr<MessageProcessor> message_processor_;
    std::shared_ptr<UserManager> user_manager_;
    
    // 状态信息
    std::string current_user_id_;
    std::string connection_id_;
    bool connected_;
    
    // 回调函数
    MessageReceivedCallback message_callback_;
    ConnectionStatusCallback connection_callback_;
    UserStatusCallback user_status_callback_;
    
    // 配置参数
    std::string server_host_;
    int server_port_;
};

} // namespace secure_im
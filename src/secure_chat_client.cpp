#include "secure_chat_client.h"
#include <iostream>
#include <sstream>
#include <iomanip>

namespace secure_im {

SecureChatClient::SecureChatClient() 
    : connected_(false), server_port_(0) {
    
    // 初始化各个管理器
    crypto_manager_ = std::make_shared<CryptoManager>();
    network_manager_ = std::make_shared<NetworkManager>();
    message_processor_ = std::make_shared<MessageProcessor>();
    user_manager_ = std::make_shared<UserManager>();
}

SecureChatClient::~SecureChatClient() {
    stop();
}

bool SecureChatClient::initialize(const std::string& cert_path, const std::string& key_path) {
    std::cout << "Initializing SecureChatClient..." << std::endl;
    
    // 初始化加密管理器
    if (!crypto_manager_->initialize(cert_path, key_path)) {
        std::cerr << "Failed to initialize crypto manager" << std::endl;
        return false;
    }
    
    // 设置网络事件回调
    network_manager_->setEventCallback([this](const NetworkEvent& event) {
        handleNetworkEvent(event);
    });
    
    // 设置消息回调
    network_manager_->setMessageCallback([this](const std::string& connection_id, 
                                               const std::vector<uint8_t>& data) {
        handleReceivedMessage(connection_id, data);
    });
    
    // 设置用户状态回调
    user_manager_->setUserStatusCallback([this](const std::string& user_id, UserStatus status) {
        handleUserStatusChange(user_id, status);
    });
    
    // 设置好友请求回调
    user_manager_->setFriendRequestCallback([this](const FriendRelation& relation) {
        handleFriendRequest(relation);
    });
    
    // 启动消息处理器
    message_processor_->start();
    
    std::cout << "SecureChatClient initialized successfully" << std::endl;
    return true;
}

void SecureChatClient::setMessageCallback(MessageReceivedCallback callback) {
    message_callback_ = callback;
}

void SecureChatClient::setConnectionStatusCallback(ConnectionStatusCallback callback) {
    connection_callback_ = callback;
}

void SecureChatClient::setUserStatusCallback(UserStatusCallback callback) {
    user_status_callback_ = callback;
}

bool SecureChatClient::connectToServer(const std::string& host, int port) {
    std::cout << "Connecting to server " << host << ":" << port << std::endl;
    
    server_host_ = host;
    server_port_ = port;
    
    connection_id_ = network_manager_->connectToServer(host, port);
    
    if (connection_id_.empty()) {
        std::cerr << "Failed to connect to server" << std::endl;
        return false;
    }
    
    return true;
}

void SecureChatClient::disconnect() {
    if (!connection_id_.empty()) {
        network_manager_->disconnect(connection_id_);
        connection_id_.clear();
        connected_ = false;
        
        if (connection_callback_) {
            connection_callback_(false);
        }
    }
}

bool SecureChatClient::login(const std::string& username, const std::string& password) {
    std::cout << "Attempting to login as " << username << std::endl;
    
    if (!network_manager_->isRunning()) {
        std::cerr << "Not connected to server" << std::endl;
        return false;
    }
    
    // 验证用户凭据
    if (!user_manager_->loginUser(username, password)) {
        std::cerr << "Login failed" << std::endl;
        return false;
    }
    
    // 获取用户ID
    auto users = user_manager_->searchUsers(username);
    if (!users.empty()) {
        current_user_id_ = users[0].user_id;
    }
    
    std::cout << "Login successful, user ID: " << current_user_id_ << std::endl;
    return true;
}

bool SecureChatClient::registerUser(const std::string& username, const std::string& password,
                                   const std::string& display_name) {
    std::cout << "Registering new user: " << username << std::endl;
    
    return user_manager_->registerUser(username, password, display_name);
}

bool SecureChatClient::sendTextMessage(const std::string& recipient_id, const std::string& message) {
    if (!isConnected() || !isLoggedIn()) {
        std::cerr << "Not connected or not logged in" << std::endl;
        return false;
    }
    
    // 创建消息
    auto instant_message = message_processor_->createTextMessage(
        current_user_id_, recipient_id, message);
    
    // 序列化消息
    auto serialized = message_processor_->serializeMessage(instant_message);
    
    // 发送消息
    return network_manager_->sendMessage(connection_id_, serialized);
}

bool SecureChatClient::sendEncryptedMessage(const std::string& recipient_id, const std::string& message) {
    if (!isConnected() || !isLoggedIn()) {
        std::cerr << "Not connected or not logged in" << std::endl;
        return false;
    }
    
    // 将消息转换为字节数组
    std::vector<uint8_t> message_data(message.begin(), message.end());
    
    // 发送加密消息
    return network_manager_->sendEncryptedMessage(connection_id_, message_data);
}

bool SecureChatClient::addFriend(const std::string& friend_id, const std::string& remark) {
    if (!isLoggedIn()) {
        std::cerr << "Not logged in" << std::endl;
        return false;
    }
    
    return user_manager_->sendFriendRequest(current_user_id_, friend_id, remark);
}

std::vector<FriendRelation> SecureChatClient::getFriendList() {
    if (!isLoggedIn()) {
        return {};
    }
    
    return user_manager_->getFriendList(current_user_id_);
}

UserInfo SecureChatClient::getUserInfo(const std::string& user_id) {
    return user_manager_->getUserInfo(user_id);
}

bool SecureChatClient::updateUserInfo(const UserInfo& info) {
    if (!isLoggedIn()) {
        return false;
    }
    
    return user_manager_->updateUserInfo(info.user_id, info);
}

void SecureChatClient::setUserStatus(UserStatus status) {
    if (!isLoggedIn()) {
        return;
    }
    
    user_manager_->setUserStatus(current_user_id_, status);
}

bool SecureChatClient::isConnected() const {
    return connected_ && network_manager_->isRunning();
}

void SecureChatClient::start() {
    if (!network_manager_->isRunning()) {
        network_manager_->start();
    }
    
    user_manager_->setUserStatus(current_user_id_, UserStatus::ONLINE);
}

void SecureChatClient::stop() {
    if (isLoggedIn()) {
        user_manager_->setUserStatus(current_user_id_, UserStatus::OFFLINE);
    }
    
    disconnect();
    message_processor_->stop();
    network_manager_->stop();
}

void SecureChatClient::handleNetworkEvent(const NetworkEvent& event) {
    switch (event.type) {
        case NetworkEventType::CONNECTION_ESTABLISHED:
            std::cout << "Connection established: " << event.connection_id << std::endl;
            connected_ = true;
            if (connection_callback_) {
                connection_callback_(true);
            }
            break;
            
        case NetworkEventType::CONNECTION_LOST:
            std::cout << "Connection lost: " << event.connection_id << std::endl;
            connected_ = false;
            if (connection_callback_) {
                connection_callback_(false);
            }
            break;
            
        case NetworkEventType::HANDSHAKE_COMPLETE:
            std::cout << "TLS handshake completed: " << event.connection_id << std::endl;
            break;
            
        case NetworkEventType::ERROR_OCCURRED:
            std::cerr << "Network error: " << event.error_message << std::endl;
            break;
            
        default:
            break;
    }
}

void SecureChatClient::handleReceivedMessage(const std::string& connection_id,
                                            const std::vector<uint8_t>& data) {
    // 处理接收到的消息
    if (data.empty()) {
        return;
    }
    
    try {
        // 尝试反序列化消息
        auto message = message_processor_->deserializeMessage(data);
        
        // 处理不同类型的消息
        switch (message.header.type) {
            case MessageType::TEXT_MESSAGE: {
                std::string text(message.payload.begin(), message.payload.end());
                std::cout << "Text message from " << message.header.sender_id << ": " << text << std::endl;
                
                if (message_callback_) {
                    message_callback_(message.header.sender_id, text);
                }
                break;
            }
                
            case MessageType::BINARY_MESSAGE: {
                std::cout << "Binary message from " << message.header.sender_id 
                         << " (size: " << message.payload.size() << " bytes)" << std::endl;
                break;
            }
                
            case MessageType::ACKNOWLEDGMENT: {
                std::string acknowledged_message_id(message.payload.begin(), message.payload.end());
                std::cout << "Message acknowledged: " << acknowledged_message_id << std::endl;
                break;
            }
                
            default:
                std::cout << "Received message of type " << static_cast<int>(message.header.type) 
                         << " from " << message.header.sender_id << std::endl;
                break;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error processing received message: " << e.what() << std::endl;
    }
}

void SecureChatClient::handleUserStatusChange(const std::string& user_id, UserStatus status) {
    std::cout << "User " << user_id << " status changed to " << static_cast<int>(status) << std::endl;
    
    if (user_status_callback_) {
        user_status_callback_(user_id, status);
    }
}

void SecureChatClient::handleFriendRequest(const FriendRelation& relation) {
    std::cout << "Friend request from " << relation.user_id << " to " << relation.friend_id << std::endl;
    
    // 这里可以实现自动接受或弹出确认对话框的逻辑
    // 简化实现：自动接受好友请求
    if (relation.friend_id == current_user_id_) {
        user_manager_->acceptFriendRequest(relation.friend_id, relation.user_id);
        std::cout << "Friend request automatically accepted" << std::endl;
    }
}

} // namespace secure_im
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <csignal>
#include <memory>

#include "include/secure_chat_client.h"

using namespace secure_im;

//全局客户端实例
std::unique_ptr<SecureChatClient> g_client;
std::atomic<bool> g_running{true};

//信号处理函数
void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    g_running = false;
}

//消息接收回调
void onMessageReceived(const std::string& sender_id, const std::string& message) {
    std::cout << "\n[Message from " << sender_id << "]: " << message << std::endl;
    std::cout << "> " << std::flush;
}

//连接状态回调
void onConnectionStatusChanged(bool connected) {
    std::cout << "\n[Connection status]: " << (connected ? "Connected" : "Disconnected") << std::endl;
    std::cout << "> " << std::flush;
}

//用户状态回调
void onUserStatusChanged(const std::string& user_id, UserStatus status) {
    std::string status_str;
    switch (status) {
        case UserStatus::ONLINE: status_str = "Online"; break;
        case UserStatus::OFFLINE: status_str = "Offline"; break;
        case UserStatus::AWAY: status_str = "Away"; break;
        case UserStatus::BUSY: status_str = "Busy"; break;
        case UserStatus::INVISIBLE: status_str = "Invisible"; break;
    }
    std::cout << "\n[User " << user_id << " is now " << status_str << "]" << std::endl;
    std::cout << "> " << std::flush;
}

//显示命令帮助
void showHelp() {
    std::cout << "\n=== Secure Chat Client Commands ===" << std::endl;
    std::cout << "  help                 - Show this help message" << std::endl;
    std::cout << "  register <user> <pass> [name] - Register new user" << std::endl;
    std::cout << "  login <user> <pass>  - Login to server" << std::endl;
    std::cout << "  logout               - Logout from server" << std::endl;
    std::cout << "  send <user> <message> - Send text message" << std::endl;
    std::cout << "  send_enc <user> <message> - Send encrypted message" << std::endl;
    std::cout << "  add_friend <user>    - Add friend" << std::endl;
    std::cout << "  friends              - List friends" << std::endl;
    std::cout << "  status <status>      - Set user status (online/offline/away/busy)" << std::endl;
    std::cout << "  info <user>          - Get user info" << std::endl;
    std::cout << "  connect <host> <port> - Connect to server" << std::endl;
    std::cout << "  disconnect           - Disconnect from server" << std::endl;
    std::cout << "  quit                 - Exit the program" << std::endl;
    std::cout << "====================================\n" << std::endl;
}

//处理用户命令
void handleCommand(const std::string& cmd) {
    std::istringstream iss(cmd);
    std::string command;
    iss >> command;
    
    if (command == "help") {
        showHelp();
    }
    else if (command == "register") {
        std::string username, password, display_name;
        iss >> username >> password;
        std::getline(iss, display_name);
        display_name = display_name.substr(1); // 去除前导空格
        
        if (g_client->registerUser(username, password, display_name)) {
            std::cout << "Registration successful!" << std::endl;
        } else {
            std::cout << "Registration failed!" << std::endl;
        }
    }
    else if (command == "login") {
        std::string username, password;
        iss >> username >> password;
        
        if (g_client->login(username, password)) {
            std::cout << "Login successful!" << std::endl;
        } else {
            std::cout << "Login failed!" << std::endl;
        }
    }
    else if (command == "logout") {
        g_client->setUserStatus(UserStatus::OFFLINE);
        std::cout << "Logged out!" << std::endl;
    }
    else if (command == "send") {
        std::string recipient, message;
        iss >> recipient;
        std::getline(iss, message);
        message = message.substr(1); // 去除前导空格
        
        if (g_client->sendTextMessage(recipient, message)) {
            std::cout << "Message sent!" << std::endl;
        } else {
            std::cout << "Failed to send message!" << std::endl;
        }
    }
    else if (command == "send_enc") {
        std::string recipient, message;
        iss >> recipient;
        std::getline(iss, message);
        message = message.substr(1); // 去除前导空格
        
        if (g_client->sendEncryptedMessage(recipient, message)) {
            std::cout << "Encrypted message sent!" << std::endl;
        } else {
            std::cout << "Failed to send encrypted message!" << std::endl;
        }
    }
    else if (command == "add_friend") {
        std::string friend_id;
        iss >> friend_id;
        
        if (g_client->addFriend(friend_id)) {
            std::cout << "Friend request sent!" << std::endl;
        } else {
            std::cout << "Failed to send friend request!" << std::endl;
        }
    }
    else if (command == "friends") {
        auto friends = g_client->getFriendList();
        if (friends.empty()) {
            std::cout << "No friends yet!" << std::endl;
        } else {
            std::cout << "\n=== Friend List ===" << std::endl;
            for (const auto& friend_rel : friends) {
                std::cout << "  " << friend_rel.friend_id;
                if (!friend_rel.remark.empty()) {
                    std::cout << " (" << friend_rel.remark << ")";
                }
                std::cout << std::endl;
            }
            std::cout << "==================" << std::endl;
        }
    }
    else if (command == "status") {
        std::string status_str;
        iss >> status_str;
        
        UserStatus status;
        if (status_str == "online") status = UserStatus::ONLINE;
        else if (status_str == "offline") status = UserStatus::OFFLINE;
        else if (status_str == "away") status = UserStatus::AWAY;
        else if (status_str == "busy") status = UserStatus::BUSY;
        else {
            std::cout << "Invalid status! Use: online/offline/away/busy" << std::endl;
            return;
        }
        
        g_client->setUserStatus(status);
        std::cout << "Status updated to " << status_str << std::endl;
    }
    else if (command == "info") {
        std::string user_id;
        iss >> user_id;
        
        auto info = g_client->getUserInfo(user_id);
        std::cout << "\n=== User Info ===" << std::endl;
        std::cout << "ID: " << info.user_id << std::endl;
        std::cout << "Username: " << info.username << std::endl;
        std::cout << "Display Name: " << info.display_name << std::endl;
        std::cout << "Status: " << static_cast<int>(info.status) << std::endl;
        std::cout << "================" << std::endl;
    }
    else if (command == "connect") {
        std::string host;
        int port;
        iss >> host >> port;
        
        if (g_client->connectToServer(host, port)) {
            std::cout << "Connecting to " << host << ":" << port << "..." << std::endl;
        } else {
            std::cout << "Failed to connect!" << std::endl;
        }
    }
    else if (command == "disconnect") {
        g_client->disconnect();
        std::cout << "Disconnected from server!" << std::endl;
    }
    else if (command == "quit" || command == "exit") {
        g_running = false;
    }
    else {
        std::cout << "Unknown command: " << command << std::endl;
        std::cout << "Type 'help' for available commands." << std::endl;
    }
}

int main() {
    //设置信号处理
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);
    
    std::cout << "=== Secure Chat Client ===" << std::endl;
    std::cout << "Based on openHiTLS and commercial cryptography" << std::endl;
    std::cout << "Type 'help' for available commands." << std::endl;
    
    //创建客户端实例
    g_client = std::make_unique<SecureChatClient>();
    
    //设置回调函数
    g_client->setMessageCallback(onMessageReceived);
    g_client->setConnectionStatusCallback(onConnectionStatusChanged);
    g_client->setUserStatusCallback(onUserStatusChanged);
    
    //初始化客户端（使用默认证书路径）
    if (!g_client->initialize("certs/client.crt", "certs/client.key")) {
        std::cerr << "Failed to initialize client!" << std::endl;
        return 1;
    }
    
    //启动客户端
    g_client->start();
    
    //主循环
    while (g_running) {
        std::cout << "> " << std::flush;
        
        std::string input;
        std::getline(std::cin, input);
        
        if (!input.empty()) {
            handleCommand(input);
        }
    }
    
    //清理
    if (g_client) {
        g_client->stop();
    }
    
    std::cout << "Goodbye!" << std::endl;
    return 0;
}
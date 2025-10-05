#include "user_manager.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <random>
#include <algorithm>
#include <openssl/sha.h>
#include <openssl/rand.h>

namespace secure_im {

UserManager::UserManager() {
    // 初始化一些测试用户
    std::string test_password = hashPassword("test123");
    
    UserInfo test_user;
    test_user.user_id = "user_001";
    test_user.username = "testuser";
    test_user.display_name = "Test User";
    test_user.status = UserStatus::OFFLINE;
    test_user.permission = UserPermission::NORMAL_USER;
    
    users_[test_user.user_id] = test_user;
    user_passwords_[test_user.user_id] = test_password;
    username_to_id_[test_user.username] = test_user.user_id;
}

UserManager::~UserManager() {
    // 清理资源
}

void UserManager::setUserStatusCallback(UserStatusCallback callback) {
    user_status_callback_ = callback;
}

void UserManager::setFriendRequestCallback(FriendRequestCallback callback) {
    friend_request_callback_ = callback;
}

bool UserManager::registerUser(const std::string& username, const std::string& password,
                              const std::string& display_name) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    // 检查用户名是否已存在
    if (username_to_id_.find(username) != username_to_id_.end()) {
        std::cerr << "Username already exists: " << username << std::endl;
        return false;
    }
    
    // 生成用户ID
    std::string user_id = generateUserId();
    
    // 创建用户信息
    UserInfo user_info;
    user_info.user_id = user_id;
    user_info.username = username;
    user_info.display_name = display_name.empty() ? username : display_name;
    user_info.status = UserStatus::OFFLINE;
    user_info.permission = UserPermission::NORMAL_USER;
    
    // 存储用户信息
    users_[user_id] = user_info;
    user_passwords_[user_id] = hashPassword(password);
    username_to_id_[username] = user_id;
    
    std::cout << "User registered successfully: " << username << " (ID: " << user_id << ")" << std::endl;
    return true;
}

bool UserManager::loginUser(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    // 查找用户
    auto it = username_to_id_.find(username);
    if (it == username_to_id_.end()) {
        std::cerr << "User not found: " << username << std::endl;
        return false;
    }
    
    std::string user_id = it->second;
    
    // 验证密码
    if (!verifyPassword(password, user_passwords_[user_id])) {
        std::cerr << "Invalid password for user: " << username << std::endl;
        return false;
    }
    
    // 更新用户状态
    users_[user_id].status = UserStatus::ONLINE;
    users_[user_id].last_login = std::chrono::steady_clock::now();
    users_[user_id].last_activity = users_[user_id].last_login;
    
    // 添加到在线用户列表
    online_users_.insert(user_id);
    
    // 更新会话
    user_sessions_[user_id] = std::chrono::steady_clock::now();
    
    std::cout << "User logged in successfully: " << username << std::endl;
    
    // 通知状态变更
    notifyUserStatusChange(user_id, UserStatus::ONLINE);
    
    return true;
}

void UserManager::logoutUser(const std::string& user_id) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = users_.find(user_id);
    if (it != users_.end()) {
        it->second.status = UserStatus::OFFLINE;
        
        // 从在线用户列表移除
        online_users_.erase(user_id);
        
        // 清理会话
        user_sessions_.erase(user_id);
        
        std::cout << "User logged out: " << user_id << std::endl;
        
        // 通知状态变更
        notifyUserStatusChange(user_id, UserStatus::OFFLINE);
    }
}

bool UserManager::verifyPassword(const std::string& user_id, const std::string& password) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = user_passwords_.find(user_id);
    if (it == user_passwords_.end()) {
        return false;
    }
    
    return verifyPasswordHash(password, it->second);
}

bool UserManager::updatePassword(const std::string& user_id, const std::string& old_password,
                                const std::string& new_password) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    // 验证旧密码
    if (!verifyPassword(user_id, old_password)) {
        return false;
    }
    
    // 更新密码
    user_passwords_[user_id] = hashPassword(new_password);
    
    std::cout << "Password updated for user: " << user_id << std::endl;
    return true;
}

UserInfo UserManager::getUserInfo(const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = users_.find(user_id);
    if (it != users_.end()) {
        return it->second;
    }
    
    return UserInfo(); // 返回默认构造的空对象
}

bool UserManager::updateUserInfo(const std::string& user_id, const UserInfo& info) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = users_.find(user_id);
    if (it == users_.end()) {
        return false;
    }
    
    // 更新用户信息（保持user_id和username不变）
    it->second.display_name = info.display_name;
    it->second.avatar_url = info.avatar_url;
    it->second.metadata = info.metadata;
    
    std::cout << "User info updated for: " << user_id << std::endl;
    return true;
}

void UserManager::setUserStatus(const std::string& user_id, UserStatus status) {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = users_.find(user_id);
    if (it != users_.end()) {
        UserStatus old_status = it->second.status;
        it->second.status = status;
        it->second.last_activity = std::chrono::steady_clock::now();
        
        // 更新在线用户列表
        if (status == UserStatus::ONLINE) {
            online_users_.insert(user_id);
        } else if (old_status == UserStatus::ONLINE && status != UserStatus::ONLINE) {
            online_users_.erase(user_id);
        }
        
        // 通知状态变更
        notifyUserStatusChange(user_id, status);
    }
}

UserStatus UserManager::getUserStatus(const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    auto it = users_.find(user_id);
    if (it != users_.end()) {
        return it->second.status;
    }
    
    return UserStatus::OFFLINE;
}

bool UserManager::sendFriendRequest(const std::string& user_id, const std::string& friend_id,
                                   const std::string& remark) {
    if (user_id == friend_id) {
        std::cerr << "Cannot send friend request to yourself" << std::endl;
        return false;
    }
    
    // 检查用户是否存在
    if (!userExists(user_id) || !userExists(friend_id)) {
        std::cerr << "User not found" << std::endl;
        return false;
    }
    
    // 检查是否已经是好友
    if (isFriend(user_id, friend_id)) {
        std::cerr << "Already friends" << std::endl;
        return false;
    }
    
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    // 创建好友关系
    FriendRelation relation;
    relation.user_id = user_id;
    relation.friend_id = friend_id;
    relation.status = FriendStatus::PENDING;
    relation.remark = remark;
    
    friend_relations_[user_id][friend_id] = relation;
    
    // 双向关系
    FriendRelation reverse_relation;
    reverse_relation.user_id = friend_id;
    reverse_relation.friend_id = user_id;
    reverse_relation.status = FriendStatus::PENDING;
    
    friend_relations_[friend_id][user_id] = reverse_relation;
    
    std::cout << "Friend request sent from " << user_id << " to " << friend_id << std::endl;
    
    // 通知好友请求
    notifyFriendRequest(relation);
    
    return true;
}

bool UserManager::acceptFriendRequest(const std::string& user_id, const std::string& friend_id) {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    // 查找好友关系
    auto user_it = friend_relations_.find(user_id);
    if (user_it == friend_relations_.end()) {
        return false;
    }
    
    auto friend_it = user_it->second.find(friend_id);
    if (friend_it == user_it->second.end()) {
        return false;
    }
    
    // 更新好友关系状态
    friend_it->second.status = FriendStatus::ACCEPTED;
    
    // 更新反向关系
    auto reverse_user_it = friend_relations_.find(friend_id);
    if (reverse_user_it != friend_relations_.end()) {
        auto reverse_friend_it = reverse_user_it->second.find(user_id);
        if (reverse_friend_it != reverse_user_it->second.end()) {
            reverse_friend_it->second.status = FriendStatus::ACCEPTED;
        }
    }
    
    std::cout << "Friend request accepted: " << user_id << " and " << friend_id << std::endl;
    return true;
}

bool UserManager::rejectFriendRequest(const std::string& user_id, const std::string& friend_id) {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    // 删除好友关系
    friend_relations_[user_id].erase(friend_id);
    friend_relations_[friend_id].erase(user_id);
    
    std::cout << "Friend request rejected: " << user_id << " and " << friend_id << std::endl;
    return true;
}

bool UserManager::removeFriend(const std::string& user_id, const std::string& friend_id) {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    // 删除双向好友关系
    friend_relations_[user_id].erase(friend_id);
    friend_relations_[friend_id].erase(user_id);
    
    std::cout << "Friend removed: " << user_id << " and " << friend_id << std::endl;
    return true;
}

std::vector<FriendRelation> UserManager::getFriendList(const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    std::vector<FriendRelation> friends;
    
    auto it = friend_relations_.find(user_id);
    if (it != friend_relations_.end()) {
        for (const auto& pair : it->second) {
            if (pair.second.status == FriendStatus::ACCEPTED) {
                friends.push_back(pair.second);
            }
        }
    }
    
    return friends;
}

FriendRelation UserManager::getFriendRelation(const std::string& user_id,
                                            const std::string& friend_id) const {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    auto it = friend_relations_.find(user_id);
    if (it != friend_relations_.end()) {
        auto friend_it = it->second.find(friend_id);
        if (friend_it != it->second.end()) {
            return friend_it->second;
        }
    }
    
    return FriendRelation(); // 返回默认构造的空对象
}

std::string UserManager::createGroup(const std::string& owner_id, const std::string& group_name,
                                    const std::string& description) {
    std::lock_guard<std::mutex> lock(groups_mutex_);
    
    // 生成群组ID
    std::string group_id = generateGroupId();
    
    // 创建群组信息
    GroupInfo group_info;
    group_info.group_id = group_id;
    group_info.group_name = group_name;
    group_info.description = description;
    group_info.owner_id = owner_id;
    group_info.members.insert(owner_id);
    group_info.admins.insert(owner_id);
    
    groups_[group_id] = group_info;
    
    // 更新用户的群组列表
    std::lock_guard<std::mutex> user_lock(users_mutex_);
    users_[owner_id].groups.insert(group_id);
    
    std::cout << "Group created: " << group_name << " (ID: " << group_id << ")" << std::endl;
    return group_id;
}

bool UserManager::joinGroup(const std::string& user_id, const std::string& group_id) {
    std::lock_guard<std::mutex> lock(groups_mutex_);
    
    // 检查群组是否存在
    auto group_it = groups_.find(group_id);
    if (group_it == groups_.end()) {
        return false;
    }
    
    // 添加用户到群组
    group_it->second.members.insert(user_id);
    
    // 更新用户的群组列表
    std::lock_guard<std::mutex> user_lock(users_mutex_);
    users_[user_id].groups.insert(group_id);
    
    std::cout << "User " << user_id << " joined group " << group_id << std::endl;
    return true;
}

bool UserManager::leaveGroup(const std::string& user_id, const std::string& group_id) {
    std::lock_guard<std::mutex> lock(groups_mutex_);
    
    // 检查群组是否存在
    auto group_it = groups_.find(group_id);
    if (group_it == groups_.end()) {
        return false;
    }
    
    // 从群组中移除用户
    group_it->second.members.erase(user_id);
    group_it->second.admins.erase(user_id);
    
    // 如果群组为空，删除群组
    if (group_it->second.members.empty()) {
        groups_.erase(group_it);
    }
    
    // 更新用户的群组列表
    std::lock_guard<std::mutex> user_lock(users_mutex_);
    users_[user_id].groups.erase(group_id);
    
    std::cout << "User " << user_id << " left group " << group_id << std::endl;
    return true;
}

std::vector<UserInfo> UserManager::getGroupMembers(const std::string& group_id) const {
    std::lock_guard<std::mutex> lock(groups_mutex_);
    
    std::vector<UserInfo> members;
    
    auto group_it = groups_.find(group_id);
    if (group_it != groups_.end()) {
        std::lock_guard<std::mutex> user_lock(users_mutex_);
        
        for (const auto& member_id : group_it->second.members) {
            auto user_it = users_.find(member_id);
            if (user_it != users_.end()) {
                members.push_back(user_it->second);
            }
        }
    }
    
    return members;
}

std::vector<GroupInfo> UserManager::getUserGroups(const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    std::vector<GroupInfo> user_groups;
    
    auto user_it = users_.find(user_id);
    if (user_it != users_.end()) {
        std::lock_guard<std::mutex> group_lock(groups_mutex_);
        
        for (const auto& group_id : user_it->second.groups) {
            auto group_it = groups_.find(group_id);
            if (group_it != groups_.end()) {
                user_groups.push_back(group_it->second);
            }
        }
    }
    
    return user_groups;
}

std::vector<UserInfo> UserManager::searchUsers(const std::string& keyword) const {
    std::lock_guard<std::mutex> lock(users_mutex_);
    
    std::vector<UserInfo> results;
    
    for (const auto& pair : users_) {
        if (pair.second.username.find(keyword) != std::string::npos ||
            pair.second.display_name.find(keyword) != std::string::npos) {
            results.push_back(pair.second);
        }
    }
    
    return results;
}

bool UserManager::userExists(const std::string& user_id) const {
    std::lock_guard<std::mutex> lock(users_mutex_);
    return users_.find(user_id) != users_.end();
}

bool UserManager::isFriend(const std::string& user_id, const std::string& friend_id) const {
    std::lock_guard<std::mutex> lock(friends_mutex_);
    
    auto it = friend_relations_.find(user_id);
    if (it != friend_relations_.end()) {
        auto friend_it = it->second.find(friend_id);
        if (friend_it != it->second.end()) {
            return friend_it->second.status == FriendStatus::ACCEPTED;
        }
    }
    
    return false;
}

bool UserManager::isGroupMember(const std::string& user_id, const std::string& group_id) const {
    std::lock_guard<std::mutex> lock(groups_mutex_);
    
    auto it = groups_.find(group_id);
    if (it != groups_.end()) {
        return it->second.members.find(user_id) != it->second.members.end();
    }
    
    return false;
}

size_t UserManager::getOnlineUserCount() const {
    std::lock_guard<std::mutex> lock(online_users_mutex_);
    return online_users_.size();
}

UserManager::Statistics UserManager::getStatistics() const {
    std::lock_guard<std::mutex> users_lock(users_mutex_);
    std::lock_guard<std::mutex> friends_lock(friends_mutex_);
    std::lock_guard<std::mutex> groups_lock(groups_mutex_);
    std::lock_guard<std::mutex> online_lock(online_users_mutex_);
    
    Statistics stats;
    stats.total_users = users_.size();
    stats.online_users = online_users_.size();
    stats.total_groups = groups_.size();
    
    // 计算总好友关系数
    stats.total_friend_relations = 0;
    for (const auto& pair : friend_relations_) {
        for (const auto& friend_pair : pair.second) {
            if (friend_pair.second.status == FriendStatus::ACCEPTED) {
                stats.total_friend_relations++;
            }
        }
    }
    
    return stats;
}

std::string UserManager::generateUserId() {
    static std::atomic<uint64_t> counter{0};
    
    auto now = std::chrono::steady_clock::now();
    auto time_since_epoch = now.time_since_epoch();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch).count();
    
    std::stringstream ss;
    ss << "user_" << std::hex << millis << "_" << counter++;
    
    return ss.str();
}

std::string UserManager::generateGroupId() {
    static std::atomic<uint64_t> counter{0};
    
    auto now = std::chrono::steady_clock::now();
    auto time_since_epoch = now.time_since_epoch();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(time_since_epoch).count();
    
    std::stringstream ss;
    ss << "group_" << std::hex << millis << "_" << counter++;
    
    return ss.str();
}

std::string UserManager::hashPassword(const std::string& password) {
    // 生成随机盐
    unsigned char salt[16];
    RAND_bytes(salt, sizeof(salt));
    
    // 组合密码和盐
    std::string salted_password = password + std::string(reinterpret_cast<char*>(salt), sizeof(salt));
    
    // 计算SHA256哈希
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, salted_password.c_str(), salted_password.length());
    SHA256_Final(hash, &sha256);
    
    // 组合盐和哈希
    std::string result(reinterpret_cast<char*>(salt), sizeof(salt));
    result += std::string(reinterpret_cast<char*>(hash), SHA256_DIGEST_LENGTH);
    
    return result;
}

bool UserManager::verifyPasswordHash(const std::string& password, const std::string& hash) {
    if (hash.length() != 16 + SHA256_DIGEST_LENGTH) {
        return false;
    }
    
    // 提取盐
    std::string salt = hash.substr(0, 16);
    
    // 组合密码和盐
    std::string salted_password = password + salt;
    
    // 计算SHA256哈希
    unsigned char computed_hash[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, salted_password.c_str(), salted_password.length());
    SHA256_Final(computed_hash, &sha256);
    
    // 比较哈希值
    std::string stored_hash = hash.substr(16);
    std::string computed_hash_str(reinterpret_cast<char*>(computed_hash), SHA256_DIGEST_LENGTH);
    
    return stored_hash == computed_hash_str;
}

void UserManager::notifyUserStatusChange(const std::string& user_id, UserStatus status) {
    if (user_status_callback_) {
        user_status_callback_(user_id, status);
    }
}

void UserManager::notifyFriendRequest(const FriendRelation& relation) {
    if (friend_request_callback_) {
        friend_request_callback_(relation);
    }
}

void UserManager::cleanupExpiredSessions() {
    auto now = std::chrono::steady_clock::now();
    std::vector<std::string> expired_sessions;
    
    {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        
        for (const auto& pair : user_sessions_) {
            if (now - pair.second > session_timeout_) {
                expired_sessions.push_back(pair.first);
            }
        }
        
        for (const auto& user_id : expired_sessions) {
            user_sessions_.erase(user_id);
        }
    }
    
    // 登出过期会话的用户
    for (const auto& user_id : expired_sessions) {
        logoutUser(user_id);
    }
}

} // namespace secure_im
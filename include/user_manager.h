#pragma once

#include <string>
#include <vector>
#include <memory>
#include <map>
#include <set>
#include <mutex>
#include <chrono>

namespace secure_im {

/**
 * @brief 用户状态
 */
enum class UserStatus {
    OFFLINE,
    ONLINE,
    AWAY,
    BUSY,
    INVISIBLE
};

/**
 * @brief 用户权限
 */
enum class UserPermission {
    NORMAL_USER,
    ADMINISTRATOR,
    SYSTEM_OPERATOR
};

/**
 * @brief 用户信息结构
 */
struct UserInfo {
    std::string user_id;
    std::string username;
    std::string display_name;
    std::string avatar_url;
    UserStatus status;
    UserPermission permission;
    std::chrono::steady_clock::time_point last_login;
    std::chrono::steady_clock::time_point last_activity;
    std::set<std::string> groups;  // 所属群组
    std::map<std::string, std::string> metadata;  // 扩展元数据
    
    UserInfo() : status(UserStatus::OFFLINE), permission(UserPermission::NORMAL_USER) {
        last_login = std::chrono::steady_clock::now();
        last_activity = last_login;
    }
};

/**
 * @brief 好友关系状态
 */
enum class FriendStatus {
    PENDING,
    ACCEPTED,
    BLOCKED,
    REMOVED
};

/**
 * @brief 好友关系结构
 */
struct FriendRelation {
    std::string user_id;
    std::string friend_id;
    FriendStatus status;
    std::chrono::steady_clock::time_point created_time;
    std::string remark;  // 备注名
    std::string group;   // 好友分组
    
    FriendRelation() : status(FriendStatus::PENDING) {
        created_time = std::chrono::steady_clock::now();
    }
};

/**
 * @brief 群组信息结构
 */
struct GroupInfo {
    std::string group_id;
    std::string group_name;
    std::string description;
    std::string owner_id;
    std::set<std::string> members;
    std::set<std::string> admins;
    std::chrono::steady_clock::time_point created_time;
    
    GroupInfo() {
        created_time = std::chrono::steady_clock::now();
    }
};

/**
 * @brief 用户管理器 - 管理用户、好友和群组
 * 
 * 该类负责：
 * - 用户注册、登录、认证
 * - 用户资料管理
 * - 好友关系管理
 * - 群组管理
 * - 在线状态管理
 */
class UserManager {
public:
    using UserStatusCallback = std::function<void(const std::string&, UserStatus)>;
    using FriendRequestCallback = std::function<void(const FriendRelation&)>;

    UserManager();
    ~UserManager();

    /**
     * @brief 设置用户状态变更回调
     */
    void setUserStatusCallback(UserStatusCallback callback);

    /**
     * @brief 设置好友请求回调
     */
    void setFriendRequestCallback(FriendRequestCallback callback);

    /**
     * @brief 用户注册
     */
    bool registerUser(const std::string& username, const std::string& password,
                     const std::string& display_name = "");

    /**
     * @brief 用户登录
     */
    bool loginUser(const std::string& username, const std::string& password);

    /**
     * @brief 用户登出
     */
    void logoutUser(const std::string& user_id);

    /**
     * @brief 验证用户密码
     */
    bool verifyPassword(const std::string& user_id, const std::string& password);

    /**
     * @brief 更新用户密码
     */
    bool updatePassword(const std::string& user_id, const std::string& old_password,
                       const std::string& new_password);

    /**
     * @brief 获取用户信息
     */
    UserInfo getUserInfo(const std::string& user_id) const;

    /**
     * @brief 更新用户信息
     */
    bool updateUserInfo(const std::string& user_id, const UserInfo& info);

    /**
     * @brief 设置用户在线状态
     */
    void setUserStatus(const std::string& user_id, UserStatus status);

    /**
     * @brief 获取用户在线状态
     */
    UserStatus getUserStatus(const std::string& user_id) const;

    /**
     * @brief 添加好友请求
     */
    bool sendFriendRequest(const std::string& user_id, const std::string& friend_id,
                          const std::string& remark = "");

    /**
     * @brief 接受好友请求
     */
    bool acceptFriendRequest(const std::string& user_id, const std::string& friend_id);

    /**
     * @brief 拒绝好友请求
     */
    bool rejectFriendRequest(const std::string& user_id, const std::string& friend_id);

    /**
     * @brief 删除好友
     */
    bool removeFriend(const std::string& user_id, const std::string& friend_id);

    /**
     * @brief 获取好友列表
     */
    std::vector<FriendRelation> getFriendList(const std::string& user_id) const;

    /**
     * @brief 获取好友信息
     */
    FriendRelation getFriendRelation(const std::string& user_id, 
                                   const std::string& friend_id) const;

    /**
     * @brief 创建群组
     */
    std::string createGroup(const std::string& owner_id, const std::string& group_name,
                           const std::string& description = "");

    /**
     * @brief 加入群组
     */
    bool joinGroup(const std::string& user_id, const std::string& group_id);

    /**
     * @brief 离开群组
     */
    bool leaveGroup(const std::string& user_id, const std::string& group_id);

    /**
     * @brief 获取群组成员
     */
    std::vector<UserInfo> getGroupMembers(const std::string& group_id) const;

    /**
     * @brief 获取用户所在的群组
     */
    std::vector<GroupInfo> getUserGroups(const std::string& user_id) const;

    /**
     * @brief 搜索用户
     */
    std::vector<UserInfo> searchUsers(const std::string& keyword) const;

    /**
     * @brief 检查用户是否存在
     */
    bool userExists(const std::string& user_id) const;

    /**
     * @brief 检查用户是否是好友
     */
    bool isFriend(const std::string& user_id, const std::string& friend_id) const;

    /**
     * @brief 检查用户是否在群组中
     */
    bool isGroupMember(const std::string& user_id, const std::string& group_id) const;

    /**
     * @brief 获取在线用户数量
     */
    size_t getOnlineUserCount() const;

    /**
     * @brief 获取用户统计信息
     */
    struct Statistics {
        size_t total_users;
        size_t online_users;
        size_t total_groups;
        size_t total_friend_relations;
    };
    
    Statistics getStatistics() const;

private:
    /**
     * @brief 生成用户ID
     */
    std::string generateUserId();

    /**
     * @brief 生成群组ID
     */
    std::string generateGroupId();

    /**
     * @brief 哈希密码
     */
    std::string hashPassword(const std::string& password);

    /**
     * @brief 验证密码哈希
     */
    bool verifyPasswordHash(const std::string& password, const std::string& hash);

    /**
     * @brief 通知用户状态变更
     */
    void notifyUserStatusChange(const std::string& user_id, UserStatus status);

    /**
     * @brief 通知好友请求
     */
    void notifyFriendRequest(const FriendRelation& relation);

    /**
     * @brief 清理过期会话
     */
    void cleanupExpiredSessions();

private:
    // 用户数据
    std::map<std::string, UserInfo> users_;
    std::map<std::string, std::string> user_passwords_; // 用户ID -> 密码哈希
    std::map<std::string, std::string> username_to_id_; // 用户名 -> 用户ID
    mutable std::mutex users_mutex_;
    
    // 好友关系
    std::map<std::string, std::map<std::string, FriendRelation>> friend_relations_;
    mutable std::mutex friends_mutex_;
    
    // 群组数据
    std::map<std::string, GroupInfo> groups_;
    mutable std::mutex groups_mutex_;
    
    // 在线用户
    std::set<std::string> online_users_;
    mutable std::mutex online_users_mutex_;
    
    // 回调函数
    UserStatusCallback user_status_callback_;
    FriendRequestCallback friend_request_callback_;
    
    // 会话管理
    std::map<std::string, std::chrono::steady_clock::time_point> user_sessions_;
    mutable std::mutex sessions_mutex_;
    
    // 配置参数
    std::chrono::minutes session_timeout_{30};
};

} // namespace secure_im
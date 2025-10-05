#include <iostream>
#include <vector>
#include <string>
#include <cassert>

// 包含核心头文件进行基本测试
#include "include/crypto_manager.h"
#include "include/message_processor.h"
#include "include/user_manager.h"

using namespace secure_im;

void test_crypto_manager() {
    std::cout << "Testing CryptoManager..." << std::endl;
    
    auto& crypto = CryptoManager::getInstance();
    
    // 测试随机数生成
    auto random_data = crypto.generateRandom(32);
    assert(random_data.size() == 32);
    std::cout << "✓ Random number generation test passed" << std::endl;
    
    // 测试SM3哈希
    std::vector<uint8_t> test_data = {'h', 'e', 'l', 'l', 'o'};
    auto hash = crypto.hashSM3(test_data);
    assert(hash.size() == 32);
    std::cout << "✓ SM3 hash test passed" << std::endl;
    
    // 测试SM2密钥对生成
    auto key_pair = crypto.generateSM2KeyPair();
    assert(key_pair.first.size() == 64);
    assert(key_pair.second.size() == 32);
    std::cout << "✓ SM2 key pair generation test passed" << std::endl;
    
    // 测试SM2签名和验证
    auto signature = crypto.signSM2(test_data, key_pair.second);
    assert(signature.size() == 64);
    bool verified = crypto.verifySM2(test_data, signature, key_pair.first);
    assert(verified);
    std::cout << "✓ SM2 signature test passed" << std::endl;
    
    // 测试SM4加密解密
    std::vector<uint8_t> plaintext = {'t', 'e', 's', 't', ' ', 'd', 'a', 't', 'a'};
    std::vector<uint8_t> key(32, 0x55);
    std::vector<uint8_t> iv(16, 0xAA);
    
    auto ciphertext = crypto.encryptSM4(plaintext, key, iv);
    auto decrypted = crypto.decryptSM4(ciphertext, key, iv);
    
    assert(plaintext == decrypted);
    std::cout << "✓ SM4 encryption/decryption test passed" << std::endl;
}

void test_message_processor() {
    std::cout << "\nTesting MessageProcessor..." << std::endl;
    
    MessageProcessor processor;
    
    // 测试文本消息创建
    auto text_msg = processor.createTextMessage("user1", "user2", "Hello, World!");
    assert(text_msg.header.sender_id == "user1");
    assert(text_msg.header.recipient_id == "user2");
    assert(text_msg.header.type == MessageType::TEXT_MESSAGE);
    std::cout << "✓ Text message creation test passed" << std::endl;
    
    // 测试二进制消息创建
    std::vector<uint8_t> binary_data = {0x01, 0x02, 0x03, 0x04, 0x05};
    auto binary_msg = processor.createBinaryMessage("user1", "user2", binary_data);
    assert(binary_msg.header.type == MessageType::BINARY_MESSAGE);
    assert(binary_msg.payload == binary_data);
    std::cout << "✓ Binary message creation test passed" << std::endl;
    
    // 测试消息序列化和反序列化
    auto serialized = processor.serializeMessage(text_msg);
    assert(!serialized.empty());
    
    auto deserialized = processor.deserializeMessage(serialized);
    assert(deserialized.header.sender_id == text_msg.header.sender_id);
    assert(deserialized.header.recipient_id == text_msg.header.recipient_id);
    assert(deserialized.payload == text_msg.payload);
    std::cout << "✓ Message serialization test passed" << std::endl;
}

void test_user_manager() {
    std::cout << "\nTesting UserManager..." << std::endl;
    
    UserManager user_manager;
    
    // 测试用户注册
    bool registered = user_manager.registerUser("testuser", "password123", "Test User");
    assert(registered);
    std::cout << "✓ User registration test passed" << std::endl;
    
    // 测试用户登录
    bool logged_in = user_manager.loginUser("testuser", "password123");
    assert(logged_in);
    std::cout << "✓ User login test passed" << std::endl;
    
    // 测试用户信息获取
    auto users = user_manager.searchUsers("testuser");
    assert(!users.empty());
    assert(users[0].username == "testuser");
    std::cout << "✓ User search test passed" << std::endl;
    
    // 测试好友添加
    // 先注册第二个用户
    user_manager.registerUser("friend1", "password456", "Friend One");
    bool friend_added = user_manager.sendFriendRequest("testuser", "friend1");
    assert(friend_added);
    std::cout << "✓ Friend request test passed" << std::endl;
    
    // 测试接受好友请求
    bool friend_accepted = user_manager.acceptFriendRequest("friend1", "testuser");
    assert(friend_accepted);
    
    // 验证好友关系
    bool is_friend = user_manager.isFriend("testuser", "friend1");
    assert(is_friend);
    std::cout << "✓ Friend relationship test passed" << std::endl;
    
    // 测试群组创建
    std::string group_id = user_manager.createGroup("testuser", "Test Group", "A test group");
    assert(!group_id.empty());
    std::cout << "✓ Group creation test passed" << std::endl;
    
    // 测试加入群组
    user_manager.registerUser("member1", "password789", "Member One");
    bool joined_group = user_manager.joinGroup("member1", group_id);
    assert(joined_group);
    
    // 验证群组成员
    bool is_member = user_manager.isGroupMember("member1", group_id);
    assert(is_member);
    std::cout << "✓ Group membership test passed" << std::endl;
}

int main() {
    std::cout << "=== Secure Chat Client Basic Tests ===" << std::endl;
    std::cout << "Running basic functionality tests..." << std::endl;
    
    try {
        // 测试加密管理器
        test_crypto_manager();
        
        // 测试消息处理器
        test_message_processor();
        
        // 测试用户管理器
        test_user_manager();
        
        std::cout << "\n✅ All tests passed successfully!" << std::endl;
        std::cout << "The basic functionality of the secure chat client is working correctly." << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
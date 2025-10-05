#pragma once

#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <map>

// Forward declarations for openHiTLS types
extern "C" {
    typedef struct HITLS_Config HITLS_Config;
    typedef struct HITLS_Ctx HITLS_Ctx;
    typedef struct HITLS_CERT_X509 HITLS_CERT_X509;
}

namespace secure_im {

/**
 * @brief 加密管理器 - 基于openHiTLS实现商用密码加密功能
 * 
 * 该类提供了完整的加密功能，包括：
 * - 国密算法支持（SM2/SM3/SM4）
 * - TLS/TLCP协议支持
 * - 端到端加密
 * - 密钥管理
 * - 证书管理
 */
class CryptoManager {
public:
    ~CryptoManager();

    /**
     * @brief 获取加密管理器单例实例
     */
    static CryptoManager& getInstance();

    /**
     * @brief 初始化加密系统
     * @param cert_path 证书路径
     * @param key_path 私钥路径
     * @return 初始化是否成功
     */
    bool initialize(const std::string& cert_path, const std::string& key_path);

    /**
     * @brief 创建TLS客户端配置
     */
    HITLS_Config* createClientConfig();

    /**
     * @brief 创建TLS服务端配置
     */
    HITLS_Config* createServerConfig();

    /**
     * @brief 创建TLS上下文
     */
    HITLS_Ctx* createTlsContext(HITLS_Config* config);

    /**
     * @brief 使用SM4加密数据
     * @param plaintext 明文数据
     * @param key 加密密钥
     * @param iv 初始化向量
     * @return 加密后的数据
     */
    std::vector<uint8_t> encryptSM4(const std::vector<uint8_t>& plaintext, 
                                   const std::vector<uint8_t>& key,
                                   const std::vector<uint8_t>& iv);

    /**
     * @brief 使用SM4解密数据
     * @param ciphertext 密文数据
     * @param key 解密密钥
     * @param iv 初始化向量
     * @return 解密后的数据
     */
    std::vector<uint8_t> decryptSM4(const std::vector<uint8_t>& ciphertext,
                                   const std::vector<uint8_t>& key,
                                   const std::vector<uint8_t>& iv);

    /**
     * @brief 使用SM2加密数据
     * @param plaintext 明文数据
     * @param public_key 公钥
     * @return 加密后的数据
     */
    std::vector<uint8_t> encryptSM2(const std::vector<uint8_t>& plaintext,
                                   const std::vector<uint8_t>& public_key);

    /**
     * @brief 使用SM2解密数据
     * @param ciphertext 密文数据
     * @param private_key 私钥
     * @return 解密后的数据
     */
    std::vector<uint8_t> decryptSM2(const std::vector<uint8_t>& ciphertext,
                                   const std::vector<uint8_t>& private_key);

    /**
     * @brief 使用SM3计算哈希
     * @param data 输入数据
     * @return 哈希值
     */
    std::vector<uint8_t> hashSM3(const std::vector<uint8_t>& data);

    /**
     * @brief 生成随机数
     * @param size 随机数长度
     * @return 随机数
     */
    std::vector<uint8_t> generateRandom(size_t size);

    /**
     * @brief 生成SM2密钥对
     * @return pair<公钥, 私钥>
     */
    std::pair<std::vector<uint8_t>, std::vector<uint8_t>> generateSM2KeyPair();

    /**
     * @brief 使用SM2签名
     * @param data 待签名数据
     * @param private_key 私钥
     * @return 签名
     */
    std::vector<uint8_t> signSM2(const std::vector<uint8_t>& data,
                                const std::vector<uint8_t>& private_key);

    /**
     * @brief 验证SM2签名
     * @param data 原始数据
     * @param signature 签名
     * @param public_key 公钥
     * @return 签名是否有效
     */
    bool verifySM2(const std::vector<uint8_t>& data,
                  const std::vector<uint8_t>& signature,
                  const std::vector<uint8_t>& public_key);

    /**
     * @brief 加载证书
     */
    bool loadCertificate(const std::string& cert_path);

    /**
     * @brief 加载私钥
     */
    bool loadPrivateKey(const std::string& key_path);

private:
    CryptoManager() = default;
    CryptoManager(const CryptoManager&) = delete;
    CryptoManager& operator=(const CryptoManager&) = delete;

    /**
     * @brief 初始化openHiTLS回调函数
     */
    void initializeCallbacks();

    /**
     * @brief 清理资源
     */
    void cleanup();

private:
    bool initialized_ = false;
    std::mutex mutex_;
    
    // openHiTLS相关成员
    HITLS_Config* client_config_ = nullptr;
    HITLS_Config* server_config_ = nullptr;
    HITLS_CERT_X509* certificate_ = nullptr;
    HITLS_CERT_X509* private_key_ = nullptr;
    
    // 缓存的密钥对
    std::map<std::string, std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> key_pairs_;
};

} // namespace secure_im
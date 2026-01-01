// 头文件保护宏，防止重复包含
#ifndef NPROTOCOL_BASE_H
#define NPROTOCOL_BASE_H

// 包含标准库头文件
#include <stddef.h>   // 提供 size_t 类型定义
#include <stdint.h>   // 提供固定宽度整数类型，如 uint8_t

#include <string>     // 提供 std::string 字符串类

/**
 * @class NProtocolBase
 * @brief 网络协议基类，定义了协议解析的基本接口和数据结构
 * 
 * 这个类提供了协议解析的通用框架，支持带固定头尾的协议格式。
 * 派生类需要实现 HandleData 方法来处理具体的协议数据。
 */
class NProtocolBase {
public:
  /**
   * @brief 构造函数
   * @param is_length_knowable 协议长度是否可预知（通过解析头部信息）
   * @param fixed_part_size 协议的固定部分大小（头部+尾部）
   * @param header 协议的固定头部字节序列
   * @param tail 协议的固定尾部字节序列（可选，默认为空）
   */
  NProtocolBase(bool is_length_knowable, size_t fixed_part_size,
                const std::initializer_list<uint8_t> &header,
                const std::initializer_list<uint8_t> &tail = {});
  
  // 虚析构函数，使用默认实现，确保派生类能正确析构
  virtual ~NProtocolBase() = default;

  /**
   * @brief 获取协议包的总长度
   * @return 返回协议包的字节长度
   */
  size_t length() const { return length_; }

  /**
   * @brief 检查协议长度是否可预知
   * @return 如果长度可从协议头部解析得知返回 true，否则返回 false
   */
  bool is_length_knowable() const { return is_length_knowable_; }

  /**
   * @brief 获取固定的协议头部
   * @return 返回协议头部字节序列的字符串表示
   */
  std::string fixed_header() const { return fixed_header_; }

  /**
   * @brief 获取固定的协议尾部
   * @return 返回协议尾部字节序列的字符串表示
   */
  std::string fixed_tail() const { return fixed_tail_; }

protected:
  /**
   * @brief 更新协议包长度（虚函数，可被派生类重写）
   * @param data 指向数据缓冲区的指针
   * @param availableBytes 缓冲区中可用的字节数
   * @return 成功解析并更新长度返回 true，否则返回 false
   * 
   * 派生类可以重写此方法来实现特定协议的长度解析逻辑
   */
  virtual bool UpdateLength(const uint8_t *data, size_t availableBytes);

  /**
   * @brief 验证协议数据的完整性（虚函数，可被派生类重写）
   * @param data 指向完整协议包数据的指针
   * @return 验证通过返回 true，否则返回 false
   * 
   * 可用于校验和检查、CRC验证等完整性检查
   */
  virtual bool Verify(const uint8_t *data);

  /**
   * @brief 处理协议数据的纯虚函数（必须由派生类实现）
   * @param data 指向完整协议包数据的指针
   * 
   * 派生类需要实现此方法来解析和处理具体的协议数据
   */
  virtual void HandleData(const uint8_t *data) = 0;

  /**
   * @brief 设置协议包长度
   * @param length 要设置的长度值
   * @return 如果长度有效（不小于固定部分大小）返回 true，否则返回 false
   */
  bool set_length(size_t length) {
    // 检查长度是否至少包含固定部分（头部+尾部）
    if (length < fixed_part_size_) {
      return false;  // 长度过小，返回失败
    }
    length_ = length;  // 设置协议包长度
    return true;       // 返回成功
  }

private:
  // 标识协议长度是否可通过解析头部信息得知
  bool is_length_knowable_;
  
  // 协议固定部分的大小（头部+尾部），使用 const 确保不可修改
  const size_t fixed_part_size_;
  
  // 当前协议包的总长度
  size_t length_;
  
  // 固定的协议头部字节序列
  std::string fixed_header_;
  
  // 固定的协议尾部字节序列
  std::string fixed_tail_;

  // 友元类声明，允许 NProtocolExtracter 访问私有成员
  friend class NProtocolExtracter;
};

#endif // NPROTOCOL_BASE_H

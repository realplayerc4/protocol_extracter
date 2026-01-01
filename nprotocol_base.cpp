// 包含协议基类的头文件
#include "nprotocol_base.h"

// 包含数值算法库（虽然在当前代码中未使用）
#include <numeric>

/**
 * @brief NProtocolBase 类的构造函数实现
 * @param is_length_knowable 协议长度是否可预知
 * @param fixed_part_size 协议固定部分的大小
 * @param header 协议头部的字节序列（初始化列表）
 * @param tail 协议尾部的字节序列（初始化列表，可选）
 */
NProtocolBase::NProtocolBase(bool is_length_knowable, size_t fixed_part_size,
                             const std::initializer_list<uint8_t> &header,
                             const std::initializer_list<uint8_t> &tail)
    // 初始化列表：设置成员变量的初始值
    : is_length_knowable_(is_length_knowable),    // 设置长度是否可预知标志
      fixed_part_size_(fixed_part_size),          // 设置固定部分大小（const成员必须在初始化列表中初始化）
      length_(fixed_part_size) {                  // 初始化协议长度为固定部分大小
  
  // 遍历头部字节序列，将每个字节添加到固定头部字符串中
  for (auto byte : header) {
    // 将 uint8_t 类型转换为 char 类型并添加到字符串
    fixed_header_.push_back(static_cast<char>(byte));
  }

  // 遍历尾部字节序列，将每个字节添加到固定尾部字符串中
  for (auto byte : tail) {
    // 将 uint8_t 类型转换为 char 类型并添加到字符串
    fixed_tail_.push_back(static_cast<char>(byte));
  }
}

/**
 * @brief 更新协议长度的默认实现
 * @param 未命名参数1 - 指向数据的指针（未使用）
 * @param 未命名参数2 - 可用字节数（未使用）
 * @return 始终返回 true，表示成功
 * 
 * 这是一个默认实现，对于长度不可预知的协议直接返回成功。
 * 派生类可以重写此方法来实现具体的长度解析逻辑。
 */
bool NProtocolBase::UpdateLength(const uint8_t *, size_t) { 
  return true; 
}

/**
 * @brief 验证协议数据的默认实现
 * @param data 指向协议数据的指针（未使用）
 * @return 始终返回 true，表示验证通过
 * 
 * 这是一个默认实现，不进行任何验证直接返回成功。
 * 派生类可以重写此方法来实现校验和、CRC等验证逻辑。
 */
bool NProtocolBase::Verify(const uint8_t *data) { 
  return true; 
}

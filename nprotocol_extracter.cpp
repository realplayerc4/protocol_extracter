// 包含协议提取器的头文件
#include "nprotocol_extracter.h"

// 包含标准算法库，用于 find、sort 等操作
#include <algorithm>
// 包含断言宏，用于调试时的条件检查
#include <cassert>
// 包含输入输出流库（当前代码中主要用于调试输出）
#include <iostream>

/**
 * @brief 将协议添加到 NProtocolExtracter 中，使该协议获取解析支持。
 *
 * @param protocol 指向要添加的协议对象的指针
 * 
 * 功能说明：
 * 1. 检查协议是否已存在（防止重复添加）
 * 2. 将协议添加到协议列表中
 * 3. 更新最大头部大小，用于优化缓冲区处理
 */
void NProtocolExtracter::AddProtocol(NProtocolBase *protocol) {
  // 断言检查：确保协议未被添加过（调试模式下会检查）
  assert(std::find(protocols_.begin(), protocols_.end(), protocol) ==
         protocols_.end());
  
  // 将协议指针添加到协议列表
  protocols_.push_back(protocol);
  
  // 如果新添加协议的头部长度大于当前记录的最大头部长度，则更新
  if (protocol->fixed_header().size() > max_header_size_) {
    max_header_size_ = protocol->fixed_header().size();
  }
}

/**
 * @brief 从 NProtocolExtracter 中移除协议，将不再检测该协议数据。
 *
 * @param protocol 指向要移除的协议对象的指针
 * 
 * 功能说明：
 * 1. 从协议列表中移除指定协议
 * 2. 重新计算最大头部大小
 */
void NProtocolExtracter::RemoveProtocol(NProtocolBase *protocol) {
  // 在协议列表中查找要移除的协议
  auto index = std::find(protocols_.begin(), protocols_.end(), protocol);
  
  // 断言检查：确保协议存在于列表中
  assert(index != protocols_.end());
  
  // 从列表中移除该协议
  protocols_.erase(index);

  // 重新计算剩余协议中的最大头部大小
  int max_size = 0;
  for (auto p : protocols_) {
    if (p->fixed_header().size() > max_size) {
      max_size = p->fixed_header().size();
    }
  }
  // 更新最大头部大小
  max_header_size_ = max_size;
}

/**
 * @brief 添加新获取的数据到 NProtocolExtracter 中进行处理，如数据帧不够长将自动进行拼接。
 *
 * @param data 指向原始字节数据的指针
 * @param data_length 数据的字节长度
 * 
 * 功能说明：将 uint8_t 数组转换为 std::string 后调用字符串版本的处理函数
 */
void NProtocolExtracter::AddNewData(const uint8_t *data, size_t data_length) {
  // 将字节数组转换为字符串，然后调用字符串版本的 AddNewData
  AddNewData(std::string(reinterpret_cast<const char *>(data), data_length));
}

/**
 * @brief 辅助结构体，用于存储协议及其帧头在数据中的位置信息
 */
struct SortInfo {
  NProtocolBase *protocol;  // 协议对象指针
  size_t header_index;      // 帧头在数据中的起始位置
};

/**
 * @brief 核心数据处理函数：解析数据流，提取并处理所有协议帧
 *
 * @param data 新接收到的数据（字符串形式）
 * 
 * 主要流程：
 * 1. 将新数据与上次剩余数据拼接
 * 2. 查找所有已注册协议的帧头位置
 * 3. 按位置和长度排序帧头
 * 4. 依次验证和处理每个完整的协议帧
 * 5. 保留不完整的数据到下次处理
 */
void NProtocolExtracter::AddNewData(const std::string &data) {
  // 如果新数据为空，直接返回
  if (data.empty())
    return;

  // 将上次剩余的数据与新数据拼接，形成完整的待处理数据
  auto data_array = prev_data_array_ + data;
  // 清空上次剩余数据的缓存
  prev_data_array_.clear();

  // 记录因为数据不足导致无法进行校验的帧头位置，需要拼接到下一次数据进行提取
  // 初始化为数据末尾，表示所有数据都已处理完成
  int incomplete_index = data_array.size();

  // ========== 第一步：提取所有协议的帧头位置 ==========
  std::vector<SortInfo> sort_infos;  // 存储所有找到的帧头信息
  
  // 遍历所有已注册的协议
  for (size_t i = 0; i < protocols_.size(); ++i) {
    auto protocol = protocols_.at(i);

    // 获取当前协议的固定帧头
    const auto &fixed_header = protocol->fixed_header();

    // 初始化搜索起始位置（从负数开始是为了第一次搜索从0开始）
    auto header_index = -fixed_header.size();
    
    // 在数据中查找所有该协议的帧头出现位置
    for (;;) {
      // 从上次找到的位置之后继续查找
      header_index =
          data_array.find(fixed_header, header_index + fixed_header.size());
      
      // 如果找到了帧头
      if (header_index != std::string::npos) {
        // 记录协议和帧头位置
        sort_infos.push_back(SortInfo{protocol, header_index});
      } else
        break;  // 没有更多帧头，退出循环
    }
  }

  // ========== 第二步：对找到的帧头按位置和长度排序 ==========
  std::sort(sort_infos.begin(), sort_infos.end(), [](SortInfo a, SortInfo b) {
    // 首先按位置排序（位置靠前的优先）
    if (a.header_index < b.header_index)
      return true;
    // 位置相同时，按协议长度排序（短的优先，避免误匹配长协议）
    else if (a.header_index == b.header_index) {
      if (a.protocol->length() < b.protocol->length()) {
        return true;
      }
    }
    return false;
  });

  // 表示需要处理的数据位置（已处理到的位置）
  int index_begin = 0;

  // ========== 第三步：依次处理每个找到的帧头 ==========
  for (const auto &sort_info : sort_infos) {
    auto header_index = sort_info.header_index;
    
    // 如果该帧头位置已经被之前的协议处理过，跳过
    if (header_index < index_begin)
      continue;
    
    auto protocol = sort_info.protocol;
    
    // 获取从帧头开始的数据指针
    auto data_begin =
        reinterpret_cast<const uint8_t *>(data_array.data()) + header_index;
    
    // 计算从帧头开始还有多少可用数据
    auto available_bytes = data_array.size() - header_index;
    
    // 根据协议类型分别处理
    if (protocol->is_length_knowable()) {
      // ===== 长度可知的协议（绝大部分协议） =====
      // 变长协议也可通过协议中表示长度的部分计算获取
      
      // 尝试更新协议长度（从头部信息中解析）
      if (!protocol->UpdateLength(data_begin, available_bytes)) {
        // 如果数据不足以解析长度，记录位置并跳过
        if (incomplete_index == data_array.size()) {
          incomplete_index = header_index;
        }
        continue;
      }
      
      // 检查剩余数据是否足够一个完整的协议帧
      if (available_bytes < protocol->length()) {
        // 数据不完整，记录位置并跳过
        if (incomplete_index == data_array.size()) {
          incomplete_index = header_index;
        }
        continue;
      }
    } else {
      // ===== 长度不可知的协议（如NMEA类型） =====
      // 仅依靠固定的帧头及帧尾进行判断，直到找到帧尾才可知当前帧实际长度
      
      auto fixed_header = protocol->fixed_header();
      auto fixed_tail = protocol->fixed_tail();
      
      // 在帧头之后查找帧尾
      auto tail_index =
          data_array.find(fixed_tail, header_index + fixed_header.size());
      
      // 如果没有找到帧尾
      if (tail_index == std::string::npos) {
        // 数据不完整，记录位置并跳过
        if (incomplete_index == data_array.size()) {
          incomplete_index = header_index;
        }
        continue;
      }
      
      // 计算并设置协议帧的实际长度
      protocol->set_length(tail_index - header_index + fixed_tail.size());
    }

    // ========== 协议校验 ==========
    if (!protocol->Verify(data_begin)) {
      // 校验失败，跳过该帧（可能是误匹配）
      continue;
    }
    
    // ========== 处理协议数据 ==========
    protocol->HandleData(data_begin);

    // 成功处理一个完整帧，更新不完整位置标记
    incomplete_index = data_array.size();

    // 更新已处理位置（跳过当前协议帧）
    index_begin = header_index + protocol->length();
  }

  // std::cout << "data_array.size(): " << data_array.size() << "\n";

  // ========== 第四步：处理末尾数据，视情况需要保留到下一次计算 ==========
  
  // 如果不完整位置 + 最大头部大小仍在数据范围内
  // 说明后面的数据全部是不完整的，需要保留
  if (incomplete_index + max_header_size_ - 1 <= data_array.size()) {
    prev_data_array_ = data_array.substr(incomplete_index);
  } else {
    // 如果已处理位置 + 最大头部大小在数据范围内
    // 保留最后 max_header_size_ 个字节（可能包含被截断的帧头）
    if (index_begin + max_header_size_ - 1 <= data_array.size()) {
      prev_data_array_ =
          data_array.substr(data_array.size() + 1 - max_header_size_);
    } else {
      // 否则保留从已处理位置到末尾的所有数据
      prev_data_array_ = data_array.substr(index_begin);
    }
  }

  // std::cout << "prev_data_array_.size(): " << prev_data_array_.size() <<
  // "\n";
}

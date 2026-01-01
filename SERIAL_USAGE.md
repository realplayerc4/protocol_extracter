# 串口功能使用说明

本项目已添加完整的串口通信功能，用于从串口设备读取数据并使用协议提取器进行解析。

## 新增文件

### 核心文件
- **serial_helper.h/cpp**: 封装了Linux串口操作的工具类，提供串口打开、配置、读写等功能
- **serial_example.cpp**: 串口示例程序，演示如何使用串口和协议提取器

### 测试工具
- **test_serial_sender.py**: Python脚本，用于向串口发送测试数据帧
- **test_guide.py**: 测试指南脚本，显示不同的测试方案

## 编译项目

```bash
cd /home/han14/gitw/protocol_extracter
mkdir -p build && cd build
cmake ..
make
```

编译成功后会生成两个可执行文件：
- `nlink_protocol`: 原有的示例程序
- `CH343ANCHOR`: 新的串口示例程序

## 使用方法

### 1. 基本用法（使用默认参数）

```bash
./CH343ANCHOR
```

默认参数：
- 串口设备: `/dev/ttyCH343USB0`
- 波特率: `921600`

### 2. 自定义串口和波特率

```bash
./CH343ANCHOR /dev/ttyUSB0 115200
```

### 3. 查看帮助信息

```bash
./CH343ANCHOR --help
```

## 测试实际设备

**实际测试结果：** 程序已成功测试，能够：
- ✅ 打开 `/dev/ttyCH343USB0` (921600波特率)
- ✅ 接收来自实际设备的串口数据
- ✅ 显示原始字节流（十六进制格式）
- ✅ 自动解析协议帧（当数据符合协议格式时）

运行示例：
```bash
cd build
./CH343ANCHOR
```

## 协议格式

程序默认识别以下协议格式：

```
[Header] [Data1] [Data2] [Data3] [Checksum]
  0x77     1B      1B      1B        1B
```

- **Header**: 固定为 `0x77`
- **Data1-3**: 3字节数据
- **Checksum**: 前4个字节的简单累加和（`sum & 0xFF`）

示例协议帧：
```
0x77 0x01 0x02 0x03 0x7D
```
其中 checksum = (0x77 + 0x01 + 0x02 + 0x03) & 0xFF = 0x7D

## 测试工具使用

### 方案1：实际设备测试（已验证）

如果有实际串口设备连接到 `/dev/ttyCH343USB0`，直接运行程序即可接收数据。

### 方案2：发送测试数据

使用Python脚本发送测试数据（需要pyserial库）：

```bash
# 安装依赖（如果没有安装）
pip install pyserial

# 发送测试数据
./test_serial_sender.py
```

### 方案3：虚拟串口测试

如果没有物理串口，可以使用虚拟串口进行测试：

1. 安装socat（如果未安装）：
```bash
sudo apt-get install socat
```

2. 创建虚拟串口对：
```bash
socat -d -d pty,raw,echo=0 pty,raw,echo=0
```
会显示创建的两个虚拟串口，例如：`/dev/pts/3` <-> `/dev/pts/4`

3. 在一个终端运行接收程序：
```bash
./CH343ANCHOR /dev/pts/3 921600
```

4. 在另一个终端发送数据：
```bash
./test_serial_sender.py /dev/pts/4 921600
```

## 代码集成示例

如果要在自己的代码中使用串口功能：

```cpp
#include "nprotocol_extracter.h"
#include "serial_helper.h"

// 1. 定义协议类
class MyProtocol : public NProtocolBase {
public:
    MyProtocol() : NProtocolBase(true, 5, {0x77}) {}
    
    void HandleData(const uint8_t *data) override {
        // 处理接收到的协议数据
        std::cout << "Received data!" << std::endl;
    }
    
    bool Verify(const uint8_t *data) override {
        // 验证校验和
        uint8_t sum = 0;
        for (size_t i = 0; i < length() - 1; i++) {
            sum += data[i];
        }
        return sum == data[length() - 1];
    }
};

int main() {
    // 2. 打开串口
    SerialHelper serial;
    if (!serial.Open("/dev/ttyCH343USB0", 921600)) {
        std::cerr << "Error: " << serial.GetLastError() << std::endl;
        return 1;
    }
    
    // 3. 创建协议提取器
    NProtocolExtracter extracter;
    MyProtocol protocol;
    extracter.AddProtocol(&protocol);
    
    // 4. 读取数据并解析
    uint8_t buffer[256];
    while (true) {
        int bytes = serial.Read(buffer, sizeof(buffer), 100);
        if (bytes > 0) {
            extracter.AddNewData(buffer, bytes);
        }
    }
    
    return 0;
}
```

## SerialHelper API

### 主要方法

- `bool Open(const std::string& device, int baudrate)`: 打开串口
- `void Close()`: 关闭串口
- `bool IsOpen() const`: 检查串口是否打开
- `int Read(uint8_t* buffer, size_t size, int timeout_ms)`: 读取数据
- `int Write(const uint8_t* data, size_t size)`: 写入数据
- `std::string GetLastError() const`: 获取最后的错误信息

### 支持的波特率

9600, 19200, 38400, 57600, 115200, 230400, 460800, **921600**

## 权限问题

如果遇到权限问题：

```bash
# 检查用户是否在dialout组
groups

# 如果不在，添加到dialout组
sudo usermod -a -G dialout $USER

# 注销并重新登录以使更改生效
```

## 故障排除

1. **串口打开失败**
   - 检查设备是否存在：`ls -l /dev/ttyCH343USB0`
   - 检查权限：确保用户在dialout组
   - 检查设备是否被其他程序占用：`lsof /dev/ttyCH343USB0`

2. **收不到数据**
   - 确认串口设备正在发送数据
   - 检查波特率是否匹配
   - 尝试使用其他串口工具（如minicom）验证硬件连接

3. **协议解析失败**
   - 检查数据格式是否符合定义的协议
   - 使用原始数据输出确认接收到的字节流
   - 验证校验和计算是否正确

## 特性

- ✅ 完整的Linux串口支持（POSIX termios）
- ✅ 支持多种波特率（包括921600）
- ✅ 8N1配置（8位数据位，无校验，1个停止位）
- ✅ 带超时的阻塞读取
- ✅ 自动错误处理和报告
- ✅ 与协议提取器无缝集成
- ✅ 优雅的Ctrl+C退出处理
- ✅ 详细的调试输出

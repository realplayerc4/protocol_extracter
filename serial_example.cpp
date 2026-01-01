#include "nprotocol_extracter.h"
#include "serial_helper.h"
#include <iostream>
#include <csignal>
#include <atomic>
#include <iomanip>

// Global flag for graceful shutdown
std::atomic<bool> g_running(true);

// Signal handler for Ctrl+C
void SignalHandler(int signal) {
    if (signal == SIGINT) {
        std::cout << "\nReceived interrupt signal. Shutting down..." << std::endl;
        g_running = false;
    }
}

/**
 * @brief Example protocol class for testing (0x77 header, 5 bytes)
 * 
 * This protocol expects:
 * - Header: 0x77
 * - Fixed length: 5 bytes
 * - Format: [0x77][data1][data2][data3][checksum]
 * - Checksum: simple sum of bytes 0-3
 */
class TestProtocol : public NProtocolBase {
public:
    TestProtocol() : NProtocolBase(true, 5, {0x77}) {}
    
    bool Verify(const uint8_t *data) override {
        // Calculate checksum: sum of first 4 bytes
        uint8_t checksum = 0;
        for (size_t i = 0; i < length() - 1; i++) {
            checksum += data[i];
        }
        return (checksum == data[length() - 1]);
    }
    
    void HandleData(const uint8_t *data) override {
        std::cout << "\n[TestProtocol 0x77] Frame received:" << std::endl;
        std::cout << "  Header: 0x" << std::hex << static_cast<int>(data[0]) << std::dec << std::endl;
        std::cout << "  Data: [" << static_cast<int>(data[1]) 
                 << ", " << static_cast<int>(data[2]) 
                 << ", " << static_cast<int>(data[3]) << "]" << std::endl;
        std::cout << "  Checksum: 0x" << std::hex << static_cast<int>(data[4]) 
                 << std::dec << std::endl;
    }
};

/**
 * @brief Real device protocol class (0x55 header, 33 bytes)
 * 
 * Protocol structure:
 * - Byte 1:      Header 0x55
 * - Byte 2:      Function code
 * - Byte 1-20:   AOA ANCHER data (20 bytes)
 * - Byte 21-32:  TAG data (12 bytes)
 * - Byte 33:     Checksum
 */
class DeviceProtocol : public NProtocolBase {
private:
    uint32_t frame_count_ = 0;  // 帧计数器
    bool verbose_ = false;       // 详细输出开关
    
public:
    DeviceProtocol(bool verbose = false) : NProtocolBase(true, 33, {0x55}), verbose_(verbose) {}
    
    void SetVerbose(bool verbose) { verbose_ = verbose; }
    
    bool Verify(const uint8_t *data) override {
        // Calculate checksum: sum of first 32 bytes
        uint8_t checksum = 0;
        for (size_t i = 0; i < length() - 1; i++) {
            checksum += data[i];
        }
        bool valid = (checksum == data[length() - 1]);
        
        if (!valid) {
            std::cout << "[警告] 校验和验证失败! 计算值: 0x" << std::hex 
                     << static_cast<int>(checksum) << ", 接收值: 0x" 
                     << static_cast<int>(data[length() - 1]) << std::dec << std::endl;
        }
        return valid;
    }
    
    void HandleData(const uint8_t *data) override {
        frame_count_++;
        
        if (verbose_) {
            // ========== 详细输出模式 ==========
            std::cout << "\n========== 设备协议帧 #" << frame_count_ << " ==========\n";
            
            // Display full frame in hex
            std::cout << "原始数据: ";
            for (size_t i = 0; i < length(); i++) {
                std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0') 
                         << static_cast<int>(data[i]) << " ";
                if ((i + 1) % 16 == 0) std::cout << "\n          ";
            }
            std::cout << std::dec << "\n\n";
            
            // 逐字节详细解析
            std::cout << "逐字节解析:\n";
            std::cout << "  字节  1 (帧头):   0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[0]) << std::dec << std::endl;
            std::cout << "  字节  2 (功能码): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[1]) << std::dec << std::endl;
            
            // AOA ANCHER 数据 (字节3-21) - 字节3实际是data[2]
            std::cout << "\nAOA ANCHER数据 (字节3-21):\n";
            
            // 数据长度 uint16 (字节3-4, 即data[2-3])
            uint16_t data_length = (data[2] << 8) | data[3];
            std::cout << "  字节  3-4  (数据长度): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[2]) << " " << std::setw(2) << static_cast<int>(data[3]) 
                     << std::dec << " (" << data_length << ")" << std::endl;
            
            // ANCHER ROLE (字节5, 即data[4])
            std::cout << "  字节  5    (ANCHER role): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[4]) << std::dec << " (" << static_cast<int>(data[4]) << ")" << std::endl;
            
            // ANCHER ID (字节6, 即data[5])
            std::cout << "  字节  6    (ANCHER id):   0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[5]) << std::dec << " (" << static_cast<int>(data[5]) << ")" << std::endl;
            
            // 地方时间 uint32 (字节7-10, 即data[6-9]) - 小端序
            uint32_t local_time = data[6] | (data[7] << 8) | (data[8] << 16) | (data[9] << 24);
            std::cout << "  字节  7-10 (地方时间): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[6]) << " " << std::setw(2) << static_cast<int>(data[7]) 
                     << " " << std::setw(2) << static_cast<int>(data[8]) << " " << std::setw(2) << static_cast<int>(data[9])
                     << std::dec << " (" << local_time << ")" << std::endl;
            
            // 系统时间 uint32 (字节11-14, 即data[10-13]) - 小端序
            uint32_t system_time = data[10] | (data[11] << 8) | (data[12] << 16) | (data[13] << 24);
            std::cout << "  字节 11-14 (系统时间): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[10]) << " " << std::setw(2) << static_cast<int>(data[11]) 
                     << " " << std::setw(2) << static_cast<int>(data[12]) << " " << std::setw(2) << static_cast<int>(data[13])
                     << std::dec << " (" << system_time << ")" << std::endl;
            
            // 保留字节 (字节15-18, 即data[14-17])
            std::cout << "  字节 15-18 (保留):     0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[14]) << " " << std::setw(2) << static_cast<int>(data[15]) 
                     << " " << std::setw(2) << static_cast<int>(data[16]) << " " << std::setw(2) << static_cast<int>(data[17])
                     << std::dec << std::endl;
            
            // 电压 uint16 (字节19-20, 即data[18-19]) - 小端序：低位在前，高位在后
            uint16_t voltage = data[18] | (data[19] << 8);
            std::cout << "  字节 19-20 (电压):     0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[18]) << " " << std::setw(2) << static_cast<int>(data[19]) 
                     << std::dec << " (" << voltage << " mV)" << std::endl;
            
            // 节点数 (字节21, 即data[20])
            std::cout << "  字节 21    (节点数):   0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[20]) << std::dec << " (" << static_cast<int>(data[20]) << ")" << std::endl;
            
            // TAG 数据 (字节21-32) - 字节21实际是data[20]
            std::cout << "\nTAG数据 (字节21-32):\n";
            std::cout << "  字节 21 (保留):    0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[20]) << std::dec << " (" << std::setw(3) << static_cast<int>(data[20]) << ")" << std::endl;
            std::cout << "  字节 22 (role):    0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[21]) << std::dec << " (" << std::setw(3) << static_cast<int>(data[21]) << ")" << std::endl;
            std::cout << "  字节 23 (id):      0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[22]) << std::dec << " (" << std::setw(3) << static_cast<int>(data[22]) << ")" << std::endl;
            
            // 距离 int24 (字节24-26, 即data[23-25]) - 小端序
            int32_t distance = data[23] | (data[24] << 8) | (data[25] << 16);
            // 处理有符号24位数
            if (distance & 0x800000) distance |= 0xFF000000;
            std::cout << "  字节 24-26 (距离): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[23]) << " " << std::setw(2) << static_cast<int>(data[24]) 
                     << " " << std::setw(2) << static_cast<int>(data[25]) 
                     << std::dec << " (" << distance << " mm)" << std::endl;
            
            // 角度 int16 (字节27-28, 即data[26-27]) - 小端序，数值是角度的100倍
            int16_t angle_raw = data[26] | (data[27] << 8);
            float angle = angle_raw / 100.0f;
            std::cout << "  字节 27-28 (角度): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[26]) << " " << std::setw(2) << static_cast<int>(data[27]) 
                     << std::dec << " (" << std::fixed << std::setprecision(2) << angle << "°)" << std::endl;
            
            std::cout << "  字节 29 (fp_db):   0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[28]) << std::dec << " (" << std::setw(3) << static_cast<int>(data[28]) << ")" << std::endl;
            std::cout << "  字节 30 (rx_db):   0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[29]) << std::dec << " (" << std::setw(3) << static_cast<int>(data[29]) << ")" << std::endl;
            std::cout << "  字节 31-32 (保留): 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[30]) << " " << std::setw(2) << static_cast<int>(data[31]) 
                     << std::dec << std::endl;
            
            std::cout << "\n校验和: 0x" << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(data[32]) << std::dec << " ✓" << std::endl;
            
            std::cout << "====================================\n" << std::endl;
        } else {
            // ========== 简洁输出模式 ==========
            // 提取ANCHER关键信息
            uint16_t data_length = (data[2] << 8) | data[3];
            uint8_t ancher_role = data[4];
            uint8_t ancher_id = data[5];
            uint16_t voltage = data[18] | (data[19] << 8);  // 小端序
            uint8_t node_count = data[20];
            
            // 提取TAG关键信息
            uint8_t tag_role = data[21];
            uint8_t tag_id = data[22];
            int32_t distance = data[23] | (data[24] << 8) | (data[25] << 16);  // 小端序
            if (distance & 0x800000) distance |= 0xFF000000;  // 处理有符号24位
            int16_t angle_raw = data[26] | (data[27] << 8);  // 小端序
            float angle = angle_raw / 100.0f;  // 数值是角度的100倍
            
            std::cout << "[协议 0x55 #" << std::setw(4) << std::setfill('0') << frame_count_ << "] "
                     << "功能码:0x" << std::hex << static_cast<int>(data[1]) << std::dec
                     << " ANCHER[role:" << static_cast<int>(ancher_role)
                     << " id:" << static_cast<int>(ancher_id)
                     << " 电压:" << voltage << "mV"
                     << " 节点:" << static_cast<int>(node_count) << "]"
                     << " TAG[role:" << static_cast<int>(tag_role)
                     << " id:" << static_cast<int>(tag_id)
                     << " 距离:" << distance << "mm"
                     << " 角度:" << std::fixed << std::setprecision(2) << angle << "°]"
                     << " ✓" << std::endl;
        }
    }
    
    uint32_t GetFrameCount() const { return frame_count_; }
    void ResetFrameCount() { frame_count_ = 0; }
};

/**
 * @brief No TAG protocol class (0x55 header, 22 bytes)
 * 
 * This protocol handles frames without TAG data:
 * - Byte 1:      Header 0x55
 * - Byte 2:      Function code
 * - Byte 3-21:   AOA ANCHER data (19 bytes)
 * - Byte 22:     Checksum
 */
class NoTagProtocol : public NProtocolBase {
private:
    uint32_t frame_count_ = 0;
    bool verbose_ = false;
    
public:
    NoTagProtocol(bool verbose = false) : NProtocolBase(true, 22, {0x55}), verbose_(verbose) {}
    
    void SetVerbose(bool verbose) { verbose_ = verbose; }
    
    bool Verify(const uint8_t *data) override {
        // Calculate checksum: sum of first 21 bytes
        uint8_t checksum = 0;
        for (size_t i = 0; i < length() - 1; i++) {
            checksum += data[i];
        }
        bool valid = (checksum == data[length() - 1]);
        
        if (!valid) {
            std::cout << "[警告] 校验和验证失败! 计算值: 0x" << std::hex 
                     << static_cast<int>(checksum) << ", 接收值: 0x" 
                     << static_cast<int>(data[length() - 1]) << std::dec << std::endl;
        }
        return valid;
    }
    
    void HandleData(const uint8_t *data) override {
        frame_count_++;
        
        if (verbose_) {
            // 详细输出模式
            std::cout << "\n========== 无TAG协议帧 #" << frame_count_ << " ==========\n";
            
            // Display full frame in hex
            std::cout << "原始数据: ";
            for (size_t i = 0; i < length(); i++) {
                std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0') 
                         << static_cast<int>(data[i]) << " ";
                if ((i + 1) % 16 == 0) std::cout << "\n          ";
            }
            std::cout << std::dec << "\n\n";
            
            std::cout << "状态: 未找到标签 (No TAG found)\n";
            std::cout << "功能码: 0x" << std::hex << static_cast<int>(data[1]) << std::dec << std::endl;
            
            // ANCHER数据简要信息
            uint8_t ancher_role = data[4];
            uint8_t ancher_id = data[5];
            uint16_t voltage = data[18] | (data[19] << 8);
            uint8_t node_count = data[20];
            
            std::cout << "ANCHER: role=" << static_cast<int>(ancher_role)
                     << " id=" << static_cast<int>(ancher_id)
                     << " voltage=" << voltage << "mV"
                     << " nodes=" << static_cast<int>(node_count) << std::endl;
            
            std::cout << "====================================\n" << std::endl;
        } else {
            // 简洁输出模式
            uint8_t ancher_role = data[4];
            uint8_t ancher_id = data[5];
            uint16_t voltage = data[18] | (data[19] << 8);
            uint8_t node_count = data[20];
            
            std::cout << "[协议 0x55 #" << std::setw(4) << std::setfill('0') << frame_count_ << "] "
                     << "功能码:0x" << std::hex << static_cast<int>(data[1]) << std::dec
                     << " ANCHER[role:" << static_cast<int>(ancher_role)
                     << " id:" << static_cast<int>(ancher_id)
                     << " 电压:" << voltage << "mV"
                     << " 节点:" << static_cast<int>(node_count) << "]"
                     << " [未找到标签] ✓" << std::endl;
        }
    }
    
    uint32_t GetFrameCount() const { return frame_count_; }
    void ResetFrameCount() { frame_count_ = 0; }
};

/**
 * @brief Display usage information
 */
void PrintUsage(const char* program_name) {
    std::cout << "Usage: " << program_name << " [serial_device] [baudrate] [options]" << std::endl;
    std::cout << std::endl;
    std::cout << "Default values:" << std::endl;
    std::cout << "  serial_device: /dev/ttyCH343USB0" << std::endl;
    std::cout << "  baudrate: 921600" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -v, --verbose    显示详细的协议解析信息" << std::endl;
    std::cout << "  -h, --help       显示此帮助信息" << std::endl;
    std::cout << std::endl;
    std::cout << "Example:" << std::endl;
    std::cout << "  " << program_name << std::endl;
    std::cout << "  " << program_name << " /dev/ttyUSB0 115200" << std::endl;
    std::cout << "  " << program_name << " /dev/ttyCH343USB0 921600 -v" << std::endl;
}

int main(int argc, char* argv[]) {
    // Parse command line arguments
    std::string serial_device = "/dev/ttyCH343USB0";
    int baudrate = 921600;
    bool verbose = true;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            PrintUsage(argv[0]);
            return 0;
        } else if (arg == "-v" || arg == "--verbose") {
            verbose = true;
        } else if (i == 1) {
            serial_device = argv[i];
        } else if (i == 2) {
            try {
                baudrate = std::stoi(argv[i]);
            } catch (...) {
                std::cerr << "Error: Invalid baudrate '" << argv[i] << "'" << std::endl;
                return 1;
            }
        }
    }
    
    std::cout << "========================================" << std::endl;
    std::cout << "Serial Protocol Extracter Example" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Device: " << serial_device << std::endl;
    std::cout << "Baudrate: " << baudrate << std::endl;
    std::cout << "Output Mode: " << (verbose ? "详细 (Verbose)" : "简洁 (Compact)") << std::endl;
    std::cout << "Protocols:" << std::endl;
    std::cout << "  - 0x77 Protocol (5 bytes, test)" << std::endl;
    std::cout << "  - 0x55 Protocol (33 bytes, with TAG)" << std::endl;
    std::cout << "  - 0x55 Protocol (22 bytes, no TAG)" << std::endl;
    std::cout << "Press Ctrl+C to stop" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    // Setup signal handler for graceful shutdown
    signal(SIGINT, SignalHandler);
    
    // Create serial helper
    SerialHelper serial;
    
    // Open serial port
    std::cout << "Opening serial port..." << std::endl;
    if (!serial.Open(serial_device, baudrate)) {
        std::cerr << "Error: " << serial.GetLastError() << std::endl;
        return 1;
    }
    std::cout << "Serial port opened successfully!" << std::endl;
    std::cout << std::endl;
    
    // Create protocol extracter
    NProtocolExtracter extracter;
    
    // Add protocols (order matters: add longer protocol first)
    TestProtocol testProtocol;
    DeviceProtocol deviceProtocol(verbose);      // 33 bytes with TAG
    NoTagProtocol noTagProtocol(verbose);        // 22 bytes without TAG
    extracter.AddProtocol(&testProtocol);
    extracter.AddProtocol(&deviceProtocol);
    extracter.AddProtocol(&noTagProtocol);
    
    std::cout << "Waiting for serial data..." << std::endl;
    if (!verbose) {
        std::cout << "提示: 使用 -v 参数查看详细解析信息" << std::endl;
    }
    std::cout << std::endl;
    std::cout << std::endl;
    
    // Buffer for reading serial data
    uint8_t buffer[256];
    size_t total_bytes = 0;
    int no_data_count = 0;  // 计数连续无数据次数
    
    // Main loop: read serial data and feed to protocol extracter
    while (g_running) {
        // Read data from serial port (100ms timeout)
        int bytes_read = serial.Read(buffer, sizeof(buffer), 100);
        
        if (bytes_read < 0) {
            std::cerr << "Error reading from serial port: " << serial.GetLastError() << std::endl;
            break;
        }
        
        if (bytes_read > 0) {
            total_bytes += bytes_read;
            no_data_count = 0;  // 重置无数据计数
            
            // Display raw data only in verbose mode
            if (verbose) {
                std::cout << "[Serial] Received " << bytes_read << " bytes: ";
                for (int i = 0; i < bytes_read; i++) {
                    std::cout << "0x" << std::hex << std::setw(2) << std::setfill('0') 
                             << static_cast<int>(buffer[i]) << " ";
                }
                std::cout << std::dec << std::endl;
            }
            
            // Feed data to protocol extracter
            extracter.AddNewData(buffer, bytes_read);
        } else {
            // 超时未收到数据
            no_data_count++;
            if (no_data_count >= 10) {  // 1秒无数据（10次x100ms）
                std::cout << "nofind" << std::endl;
                no_data_count = 0;  // 重置计数，避免频繁输出
            }
        }
    }
    
    // Cleanup
    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "统计信息:" << std::endl;
    std::cout << "  接收字节数: " << total_bytes << std::endl;
    std::cout << "  解析帧数:   " << deviceProtocol.GetFrameCount() << std::endl;
    if (deviceProtocol.GetFrameCount() > 0) {
        std::cout << "  平均帧长:   " << (total_bytes / deviceProtocol.GetFrameCount()) << " 字节" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    std::cout << "Closing serial port..." << std::endl;
    serial.Close();
    std::cout << "Done." << std::endl;
    
    return 0;
}

#include "serial_helper.h"
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <errno.h>
#include <cstring>
#include <sys/select.h>

SerialHelper::SerialHelper() : fd_(-1), last_error_("") {
}

SerialHelper::~SerialHelper() {
    Close();
}

bool SerialHelper::Open(const std::string& device, int baudrate) {
    // Close if already open
    if (IsOpen()) {
        Close();
    }
    
    // Open serial port device
    fd_ = open(device.c_str(), O_RDWR | O_NOCTTY | O_NDELAY);
    if (fd_ == -1) {
        last_error_ = "Failed to open " + device + ": " + std::string(strerror(errno));
        return false;
    }
    
    // Configure serial port parameters
    if (!Configure(baudrate)) {
        close(fd_);
        fd_ = -1;
        return false;
    }
    
    // Flush any existing data
    tcflush(fd_, TCIOFLUSH);
    
    last_error_ = "";
    return true;
}

void SerialHelper::Close() {
    if (IsOpen()) {
        close(fd_);
        fd_ = -1;
    }
}

bool SerialHelper::IsOpen() const {
    return fd_ != -1;
}

bool SerialHelper::Configure(int baudrate) {
    struct termios options;
    
    // Get current configuration
    if (tcgetattr(fd_, &options) != 0) {
        last_error_ = "Failed to get serial port attributes: " + std::string(strerror(errno));
        return false;
    }
    
    // Get baud rate constant
    speed_t baud = GetBaudRateConstant(baudrate);
    if (baud == 0) {
        last_error_ = "Unsupported baud rate: " + std::to_string(baudrate);
        return false;
    }
    
    // Set baud rate
    cfsetispeed(&options, baud);
    cfsetospeed(&options, baud);
    
    // Configure: 8N1 (8 data bits, no parity, 1 stop bit)
    options.c_cflag |= (CLOCAL | CREAD);    // Enable receiver, set local mode
    options.c_cflag &= ~PARENB;              // No parity
    options.c_cflag &= ~CSTOPB;              // 1 stop bit
    options.c_cflag &= ~CSIZE;               // Clear data size bits
    options.c_cflag |= CS8;                  // 8 data bits
    options.c_cflag &= ~CRTSCTS;             // No hardware flow control
    
    // Raw input mode
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    
    // Raw output mode
    options.c_oflag &= ~OPOST;
    
    // Input mode: disable software flow control
    options.c_iflag &= ~(IXON | IXOFF | IXANY);
    options.c_iflag &= ~(INLCR | ICRNL);
    
    // Timeout and minimum bytes
    options.c_cc[VTIME] = 0;    // No timeout (will use select for timeout)
    options.c_cc[VMIN] = 0;     // Return immediately with available data
    
    // Apply configuration
    if (tcsetattr(fd_, TCSANOW, &options) != 0) {
        last_error_ = "Failed to set serial port attributes: " + std::string(strerror(errno));
        return false;
    }
    
    return true;
}

speed_t SerialHelper::GetBaudRateConstant(int baudrate) {
    switch (baudrate) {
        case 9600:    return B9600;
        case 19200:   return B19200;
        case 38400:   return B38400;
        case 57600:   return B57600;
        case 115200:  return B115200;
        case 230400:  return B230400;
        case 460800:  return B460800;
        case 921600:  return B921600;
        default:      return 0;
    }
}

int SerialHelper::Read(uint8_t* buffer, size_t size, int timeout_ms) {
    if (!IsOpen()) {
        last_error_ = "Serial port is not open";
        return -1;
    }
    
    if (timeout_ms > 0) {
        // Use select for timeout
        fd_set readfds;
        struct timeval timeout;
        
        FD_ZERO(&readfds);
        FD_SET(fd_, &readfds);
        
        timeout.tv_sec = timeout_ms / 1000;
        timeout.tv_usec = (timeout_ms % 1000) * 1000;
        
        int ret = select(fd_ + 1, &readfds, NULL, NULL, &timeout);
        if (ret == 0) {
            // Timeout - not an error, just no data
            return 0;
        } else if (ret < 0) {
            last_error_ = "Select error: " + std::string(strerror(errno));
            return -1;
        }
    }
    
    // Read data
    int bytes = read(fd_, buffer, size);
    if (bytes < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // No data available (non-blocking mode)
            return 0;
        }
        last_error_ = "Read error: " + std::string(strerror(errno));
        return -1;
    }
    
    return bytes;
}

int SerialHelper::Write(const uint8_t* data, size_t size) {
    if (!IsOpen()) {
        last_error_ = "Serial port is not open";
        return -1;
    }
    
    int bytes = write(fd_, data, size);
    if (bytes < 0) {
        last_error_ = "Write error: " + std::string(strerror(errno));
        return -1;
    }
    
    return bytes;
}

std::string SerialHelper::GetLastError() const {
    return last_error_;
}

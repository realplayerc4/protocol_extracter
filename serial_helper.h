#ifndef SERIAL_HELPER_H
#define SERIAL_HELPER_H

#include <stdint.h>
#include <string>
#include <termios.h>

/**
 * @brief Serial port configuration and I/O helper class
 * 
 * This class provides a simple interface for Linux serial port operations
 * using POSIX termios API.
 */
class SerialHelper {
public:
    /**
     * @brief Constructor
     */
    SerialHelper();
    
    /**
     * @brief Destructor - automatically closes the serial port
     */
    ~SerialHelper();
    
    /**
     * @brief Open and configure a serial port
     * 
     * @param device Serial device path (e.g., "/dev/ttyCH343USB0")
     * @param baudrate Baud rate (e.g., 9600, 115200, 921600)
     * @return true if successful, false otherwise
     */
    bool Open(const std::string& device, int baudrate);
    
    /**
     * @brief Close the serial port
     */
    void Close();
    
    /**
     * @brief Check if the serial port is open
     * 
     * @return true if open, false otherwise
     */
    bool IsOpen() const;
    
    /**
     * @brief Read data from serial port
     * 
     * @param buffer Buffer to store received data
     * @param size Maximum number of bytes to read
     * @param timeout_ms Timeout in milliseconds (0 = non-blocking, -1 = blocking)
     * @return Number of bytes read, or -1 on error
     */
    int Read(uint8_t* buffer, size_t size, int timeout_ms = 100);
    
    /**
     * @brief Write data to serial port
     * 
     * @param data Data to write
     * @param size Number of bytes to write
     * @return Number of bytes written, or -1 on error
     */
    int Write(const uint8_t* data, size_t size);
    
    /**
     * @brief Get the last error message
     * 
     * @return Error message string
     */
    std::string GetLastError() const;

private:
    int fd_;                    // File descriptor for the serial port
    std::string last_error_;    // Last error message
    
    /**
     * @brief Configure serial port parameters
     * 
     * @param baudrate Baud rate to set
     * @return true if successful, false otherwise
     */
    bool Configure(int baudrate);
    
    /**
     * @brief Convert baud rate value to termios constant
     * 
     * @param baudrate Baud rate value
     * @return termios baud rate constant, or 0 if invalid
     */
    speed_t GetBaudRateConstant(int baudrate);
};

#endif // SERIAL_HELPER_H

#pragma once

#include <Windows.h>
#include <string>
#include <vector>

struct ComPortInfo {
    int number;            // e.g. 3 for COM3
    std::string name;      // "COM3"
    std::string friendlyName;
};

class Serial
{
public:
    Serial();
    ~Serial();

    bool open(const char* portName);
    void close();

    int  readData(char* buffer, unsigned int nbChar);
    bool writeData(const char* buffer, unsigned int nbChar);
    bool isConnected() const { return connected; }
    const std::string& lastError() const { return lastErr; }

    static std::vector<ComPortInfo> enumeratePorts();

private:
    HANDLE       hSerial = INVALID_HANDLE_VALUE;
    bool         connected = false;
    COMSTAT      status{};
    DWORD        errors = 0;
    std::string  lastErr;
};

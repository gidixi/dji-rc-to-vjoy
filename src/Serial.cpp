#include "Serial.h"

#include <SetupAPI.h>
#include <devguid.h>
#include <algorithm>
#include <regex>

#pragma comment(lib, "setupapi.lib")

Serial::Serial() = default;

Serial::~Serial() { close(); }

bool Serial::open(const char* portName)
{
    close();
    lastErr.clear();

    // Use \\.\COMx form so ports above COM9 work too
    char path[32];
    snprintf(path, sizeof(path), "\\\\.\\%s", portName);

    hSerial = CreateFileA(path,
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (hSerial == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) {
            lastErr = std::string(portName) + " not available";
        } else {
            lastErr = "CreateFile failed (" + std::to_string(err) + ")";
        }
        return false;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(hSerial, &dcb)) {
        lastErr = "GetCommState failed";
        CloseHandle(hSerial);
        hSerial = INVALID_HANDLE_VALUE;
        return false;
    }
    dcb.BaudRate = 115200;
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity   = NOPARITY;

    if (!SetCommState(hSerial, &dcb)) {
        lastErr = "SetCommState failed";
        CloseHandle(hSerial);
        hSerial = INVALID_HANDLE_VALUE;
        return false;
    }

    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout         = MAXDWORD;
    to.ReadTotalTimeoutConstant    = 0;
    to.ReadTotalTimeoutMultiplier  = 0;
    to.WriteTotalTimeoutConstant   = 50;
    to.WriteTotalTimeoutMultiplier = 10;
    SetCommTimeouts(hSerial, &to);

    PurgeComm(hSerial, PURGE_RXCLEAR | PURGE_TXCLEAR);
    connected = true;
    return true;
}

void Serial::close()
{
    if (hSerial != INVALID_HANDLE_VALUE) {
        CloseHandle(hSerial);
        hSerial = INVALID_HANDLE_VALUE;
    }
    connected = false;
}

int Serial::readData(char* buffer, unsigned int nbChar)
{
    if (!connected) return -1;

    ClearCommError(hSerial, &errors, &status);

    if (status.cbInQue > 0) {
        unsigned int toRead = (status.cbInQue > nbChar) ? nbChar : status.cbInQue;
        DWORD bytesRead = 0;
        if (ReadFile(hSerial, buffer, toRead, &bytesRead, nullptr) && bytesRead != 0) {
            return (int)bytesRead;
        }
    }
    return -1;
}

bool Serial::writeData(const char* buffer, unsigned int nbChar)
{
    if (!connected) return false;

    DWORD bytesSent = 0;
    if (!WriteFile(hSerial, buffer, nbChar, &bytesSent, nullptr)) {
        ClearCommError(hSerial, &errors, &status);
        return false;
    }
    return true;
}

std::vector<ComPortInfo> Serial::enumeratePorts()
{
    std::vector<ComPortInfo> result;

    HDEVINFO devInfo = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT);
    if (devInfo == INVALID_HANDLE_VALUE) return result;

    SP_DEVINFO_DATA data{};
    data.cbSize = sizeof(data);

    std::regex comRe("(COM\\d+)");

    for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &data); ++i) {
        char friendly[256] = {0};
        SetupDiGetDeviceRegistryPropertyA(devInfo, &data, SPDRP_FRIENDLYNAME,
            nullptr, (PBYTE)friendly, sizeof(friendly), nullptr);

        std::string fn = friendly;
        std::smatch m;
        if (std::regex_search(fn, m, comRe)) {
            ComPortInfo info;
            info.name = m[1].str();
            info.number = std::atoi(info.name.c_str() + 3);
            info.friendlyName = fn;
            result.push_back(info);
        }
    }

    SetupDiDestroyDeviceInfoList(devInfo);

    std::sort(result.begin(), result.end(),
        [](const ComPortInfo& a, const ComPortInfo& b){ return a.number < b.number; });
    return result;
}

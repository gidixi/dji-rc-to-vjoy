#include "Joystick.h"

#include <Windows.h>
#include "vjoyinterface.h"

namespace {
std::string narrow(const wchar_t* w) {
    if (!w) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) return {};
    std::string s(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), len, nullptr, nullptr);
    return s;
}
}

Joystick::~Joystick() { release(); }

bool Joystick::acquire(unsigned int id)
{
    release();
    lastErr.clear();
    interfaceId = id;

    if (!vJoyEnabled()) {
        lastErr = "vJoy driver not enabled or not installed";
        return false;
    }

    // vJoy returns PVOID but the strings are wchar_t* in a UNICODE build.
    auto asW = [](void* p) { return reinterpret_cast<const wchar_t*>(p); };
    driverDesc = "Vendor: "    + narrow(asW(GetvJoyManufacturerString()))
               + " | Product: " + narrow(asW(GetvJoyProductString()))
               + " | Ver: "     + narrow(asW(GetvJoySerialNumberString()));

    VjdStat status = GetVJDStatus(interfaceId);
    switch (status) {
    case VJD_STAT_OWN:
    case VJD_STAT_FREE:
        break;
    case VJD_STAT_BUSY:
        lastErr = "vJoy device " + std::to_string(interfaceId) + " is owned by another feeder";
        return false;
    case VJD_STAT_MISS:
        lastErr = "vJoy device " + std::to_string(interfaceId) + " is not installed or disabled";
        return false;
    default:
        lastErr = "vJoy device " + std::to_string(interfaceId) + " general error";
        return false;
    }

    if (!AcquireVJD(interfaceId)) {
        lastErr = "Failed to acquire vJoy device " + std::to_string(interfaceId);
        return false;
    }
    ResetVJD(interfaceId);
    connected = true;
    return true;
}

void Joystick::release()
{
    if (connected) {
        RelinquishVJD(interfaceId);
        connected = false;
    }
}

void Joystick::push(JoystickState& s)
{
    // Map the three lever positions (-780 / 0 / +780) to three booleans each.
    // Tolerate small jitter around the nominal values.
    auto mapLever = [](int v, bool& low, bool& mid, bool& high) {
        if      (v < -500) { low = true;  mid = false; high = false; }
        else if (v >  500) { low = false; mid = false; high = true;  }
        else if (v >= -200 && v <= 200) { low = false; mid = true; high = false; }
        // else: keep previous state (stick is mid-transition)
    };

    mapLever(s.leftLever,  s.buttons[0], s.buttons[1], s.buttons[2]);
    mapLever(s.rightLever, s.buttons[3], s.buttons[4], s.buttons[5]);

    if (!connected) return;

    // vJoy axes use 0..0x8000. Controller sends -1000..+1000 → scale ×16 with offset.
    auto scale = [](int v) { return (v + 1000) * 16; };

    SetAxis(scale(s.leftHorizontal),  interfaceId, HID_USAGE_X);
    SetAxis(scale(s.leftVertical),    interfaceId, HID_USAGE_Y);
    SetAxis(scale(s.rightHorizontal), interfaceId, HID_USAGE_Z);
    SetAxis(scale(s.rightVertical),   interfaceId, HID_USAGE_RX);
    SetAxis(scale(s.camera),          interfaceId, HID_USAGE_RY);

    for (int i = 0; i < 6; ++i)
        SetBtn(s.buttons[i], interfaceId, i + 1);
}

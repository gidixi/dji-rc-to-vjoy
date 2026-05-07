#pragma once

#include <array>
#include <string>

#define HID_USAGE_X  0x30
#define HID_USAGE_Y  0x31
#define HID_USAGE_Z  0x32
#define HID_USAGE_RX 0x33
#define HID_USAGE_RY 0x34
#define HID_USAGE_RZ 0x35

// Snapshot of the latest stick / button state.
// "raw*" fields are the values straight from the controller (-1000..+1000 nominal).
// The other fields are post-calibration values actually sent to vJoy.
struct JoystickState {
    int  rawLeftH  = 0, rawLeftV  = 0;
    int  rawRightH = 0, rawRightV = 0;
    int  rawCamera = 0;

    int  leftHorizontal  = 0;
    int  leftVertical    = 0;
    int  rightHorizontal = 0;
    int  rightVertical   = 0;
    int  camera          = 0;

    int  leftLever       = 0;
    int  rightLever      = 0;
    std::array<bool, 6> buttons{};
};

class Joystick
{
public:
    Joystick() = default;
    ~Joystick();

    bool acquire(unsigned int interfaceId);
    void release();

    // Push a new state to vJoy. Updates `state` so callers can read back
    // the values that were just sent.
    void push(JoystickState& state);

    bool isConnected() const { return connected; }
    const std::string& lastError() const { return lastErr; }
    const std::string& driverInfo() const { return driverDesc; }

private:
    bool         connected = false;
    unsigned int interfaceId = 0;
    std::string  lastErr;
    std::string  driverDesc;
};

#include "Controller.h"
#include "Serial.h"

#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cstdint>

namespace {

short littleEndianToShort(unsigned char low, unsigned char high)
{
    return (short)((high << 8) | low);
}

constexpr unsigned char kInitData[] = {
    0x55, 0xaa, 0x55, 0xaa, 0x1e, 0x00, 0x01, 0x00, 0x00, 0x01, 0x01, 0x00,
    0x80, 0x00, 0x04, 0x04, 0x74, 0x94, 0x35, 0x00, 0xd8, 0xc0, 0x41, 0x00,
    0x30, 0xf6, 0x08, 0x00, 0x00, 0xf6, 0x69, 0x9c, 0x01, 0xe8
};
constexpr unsigned char kPingData[] = {
    0x55, 0xaa, 0x55, 0xaa, 0x1e, 0x00, 0x01, 0x00, 0x00, 0x1c, 0x02, 0x00,
    0x80, 0x00, 0x06, 0x01, 0x28, 0x97, 0xae, 0x03, 0x28, 0x36, 0xa4, 0x03,
    0x28, 0x36, 0xa4, 0x03, 0xab, 0xa7, 0x30, 0x00, 0x03, 0x53
};

constexpr int kFrameSize = 76;

}  // namespace

Controller::Controller() = default;

Controller::~Controller() { stop(); }

void Controller::start(const std::string& portName, unsigned int vjoyId)
{
    stop();
    stopFlag = false;
    st = ControllerStatus::Starting;
    worker = std::thread(&Controller::run, this, portName, vjoyId);
}

void Controller::stop()
{
    if (worker.joinable()) {
        stopFlag = true;
        worker.join();
    }
    st = ControllerStatus::Idle;
}

std::string Controller::lastError()
{
    std::lock_guard<std::mutex> lk(errMx);
    return lastErr;
}

JoystickState Controller::snapshot()
{
    std::lock_guard<std::mutex> lk(stateMx);
    return state;
}

std::vector<std::string> Controller::drainLog()
{
    std::lock_guard<std::mutex> lk(logMx);
    std::vector<std::string> out(logLines.begin(), logLines.end());
    logLines.clear();
    return out;
}

void Controller::log(std::string line)
{
    std::lock_guard<std::mutex> lk(logMx);
    logLines.push_back(std::move(line));
    while (logLines.size() > 500) logLines.pop_front();
}

void Controller::setProfile(const CalibrationProfile& p)
{
    std::lock_guard<std::mutex> lk(profileMx);
    profile = p;
}

void Controller::beginCenterCapture()
{
    {
        std::lock_guard<std::mutex> lk(capMx);
        capSumLH = capSumLV = capSumRH = capSumRV = capSumCam = 0;
        capSamples = 0;
    }
    capCenter = true;
}

void Controller::endCenterCapture(CalibrationProfile& dst)
{
    capCenter = false;
    std::lock_guard<std::mutex> lk(capMx);
    if (capSamples == 0) return;
    dst.leftH.rawCenter  = (int)(capSumLH  / capSamples);
    dst.leftV.rawCenter  = (int)(capSumLV  / capSamples);
    dst.rightH.rawCenter = (int)(capSumRH  / capSamples);
    dst.rightV.rawCenter = (int)(capSumRV  / capSamples);
    dst.camera.rawCenter = (int)(capSumCam / capSamples);
}

void Controller::beginRangeCapture()
{
    {
        std::lock_guard<std::mutex> lk(capMx);
        capMinLH = capMaxLH = 0;
        capMinLV = capMaxLV = 0;
        capMinRH = capMaxRH = 0;
        capMinRV = capMaxRV = 0;
        capMinCam = capMaxCam = 0;
        // Seed with current snapshot so unsampled axes don't yield 0 range.
        std::lock_guard<std::mutex> lk2(stateMx);
        capMinLH = capMaxLH = state.rawLeftH;
        capMinLV = capMaxLV = state.rawLeftV;
        capMinRH = capMaxRH = state.rawRightH;
        capMinRV = capMaxRV = state.rawRightV;
        capMinCam = capMaxCam = state.rawCamera;
    }
    capRange = true;
}

void Controller::endRangeCapture(CalibrationProfile& dst)
{
    capRange = false;
    std::lock_guard<std::mutex> lk(capMx);
    dst.leftH.rawMin  = capMinLH;  dst.leftH.rawMax  = capMaxLH;
    dst.leftV.rawMin  = capMinLV;  dst.leftV.rawMax  = capMaxLV;
    dst.rightH.rawMin = capMinRH;  dst.rightH.rawMax = capMaxRH;
    dst.rightV.rawMin = capMinRV;  dst.rightV.rawMax = capMaxRV;
    dst.camera.rawMin = capMinCam; dst.camera.rawMax = capMaxCam;
}

void Controller::run(std::string portName, unsigned int vjoyId)
{
    auto setError = [&](const std::string& msg) {
        std::lock_guard<std::mutex> lk(errMx);
        lastErr = msg;
        log("ERROR: " + msg);
    };

    Joystick joy;
    if (!joy.acquire(vjoyId)) {
        setError(joy.lastError());
        st = ControllerStatus::Error;
        return;
    }
    log("vJoy device " + std::to_string(vjoyId) + " acquired");
    log(joy.driverInfo());

    Serial serial;
    if (!serial.open(portName.c_str())) {
        setError("Serial: " + serial.lastError());
        st = ControllerStatus::Error;
        return;
    }
    log("Connected to " + portName + " @115200 8N1");

    serial.writeData(reinterpret_cast<const char*>(kInitData), sizeof(kInitData));
    log("Init handshake sent");

    st = ControllerStatus::Running;

    char buffer[256];
    auto lastPing = std::chrono::steady_clock::now();

    while (!stopFlag.load()) {
        auto now = std::chrono::steady_clock::now();
        if (now - lastPing >= std::chrono::milliseconds(50)) {
            serial.writeData(reinterpret_cast<const char*>(kPingData), sizeof(kPingData));
            lastPing = now;
        }

        int n = serial.readData(buffer, sizeof(buffer));
        if (n == kFrameSize && (unsigned char)buffer[0] == 0x55) {
            JoystickState ns;
            auto u = reinterpret_cast<unsigned char*>(buffer);
            ns.rawRightV  = littleEndianToShort(u[39], u[40]);
            ns.rawLeftH   = littleEndianToShort(u[43], u[44]);
            ns.rawRightH  = littleEndianToShort(u[31], u[32]);
            ns.rawLeftV   = littleEndianToShort(u[35], u[36]);
            ns.leftLever  = littleEndianToShort(u[47], u[48]);
            ns.rightLever = littleEndianToShort(u[51], u[52]);
            ns.rawCamera  = littleEndianToShort(u[55], u[56]);

            // Calibration capture taps off the raw stream.
            if (capCenter.load()) {
                std::lock_guard<std::mutex> lk(capMx);
                capSumLH  += ns.rawLeftH;
                capSumLV  += ns.rawLeftV;
                capSumRH  += ns.rawRightH;
                capSumRV  += ns.rawRightV;
                capSumCam += ns.rawCamera;
                capSamples++;
            }
            if (capRange.load()) {
                std::lock_guard<std::mutex> lk(capMx);
                capMinLH = std::min(capMinLH, ns.rawLeftH);  capMaxLH = std::max(capMaxLH, ns.rawLeftH);
                capMinLV = std::min(capMinLV, ns.rawLeftV);  capMaxLV = std::max(capMaxLV, ns.rawLeftV);
                capMinRH = std::min(capMinRH, ns.rawRightH); capMaxRH = std::max(capMaxRH, ns.rawRightH);
                capMinRV = std::min(capMinRV, ns.rawRightV); capMaxRV = std::max(capMaxRV, ns.rawRightV);
                capMinCam = std::min(capMinCam, ns.rawCamera); capMaxCam = std::max(capMaxCam, ns.rawCamera);
            }

            // Apply calibration.
            CalibrationProfile p;
            { std::lock_guard<std::mutex> lk(profileMx); p = profile; }
            ns.leftHorizontal  = CalibrationProfile::apply(ns.rawLeftH,   p.leftH);
            ns.leftVertical    = CalibrationProfile::apply(ns.rawLeftV,   p.leftV);
            ns.rightHorizontal = CalibrationProfile::apply(ns.rawRightH,  p.rightH);
            ns.rightVertical   = CalibrationProfile::apply(ns.rawRightV,  p.rightV);
            ns.camera          = CalibrationProfile::apply(ns.rawCamera,  p.camera);

            // Carry button state forward so mapLever can keep previous values
            // while a lever transitions.
            {
                std::lock_guard<std::mutex> lk(stateMx);
                ns.buttons = state.buttons;
            }
            joy.push(ns);
            {
                std::lock_guard<std::mutex> lk(stateMx);
                state = ns;
            }
        }

        Sleep(5);
    }

    st = ControllerStatus::Stopping;
    serial.close();
    joy.release();
    log("Stopped");
    st = ControllerStatus::Idle;
}

#pragma once

#include "Calibration.h"
#include "Joystick.h"

#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

enum class ControllerStatus {
    Idle,
    Starting,
    Running,
    Stopping,
    Error
};

// Owns the worker thread that reads bytes from the DJI controller and
// feeds vJoy. The GUI thread interacts with it through `start`/`stop`
// and reads `snapshot`/`status`/`drainLog` to update the UI.
class Controller
{
public:
    Controller();
    ~Controller();

    void start(const std::string& portName, unsigned int vjoyId);
    void stop();

    ControllerStatus status() const { return st.load(); }
    std::string      lastError();
    JoystickState    snapshot();

    // Pop log lines produced since the last call. Safe to call from the GUI.
    std::vector<std::string> drainLog();

    // Hot-swap the calibration profile; safe to call while running.
    void setProfile(const CalibrationProfile& p);

    // Calibration wizard helpers — driven from the GUI thread.
    // beginCenterCapture / endCenterCapture: bracket a 1-second average.
    // beginRangeCapture  / endRangeCapture:  bracket the min/max sweep.
    void beginCenterCapture();
    void endCenterCapture(CalibrationProfile& dst);
    void beginRangeCapture();
    void endRangeCapture(CalibrationProfile& dst);

private:
    void run(std::string portName, unsigned int vjoyId);
    void log(std::string line);

    std::thread                     worker;
    std::atomic<ControllerStatus>   st{ControllerStatus::Idle};
    std::atomic<bool>               stopFlag{false};

    std::mutex                      stateMx;
    JoystickState                   state;

    std::mutex                      logMx;
    std::deque<std::string>         logLines;

    std::mutex                      errMx;
    std::string                     lastErr;

    std::mutex                      profileMx;
    CalibrationProfile              profile;

    // Calibration capture state (atomic flags + accumulators behind a mutex).
    std::atomic<bool>               capCenter{false};
    std::atomic<bool>               capRange{false};
    std::mutex                      capMx;
    long long                       capSumLH = 0, capSumLV = 0, capSumRH = 0, capSumRV = 0, capSumCam = 0;
    int                             capSamples = 0;
    int                             capMinLH = 0, capMaxLH = 0;
    int                             capMinLV = 0, capMaxLV = 0;
    int                             capMinRH = 0, capMaxRH = 0;
    int                             capMinRV = 0, capMaxRV = 0;
    int                             capMinCam = 0, capMaxCam = 0;
};

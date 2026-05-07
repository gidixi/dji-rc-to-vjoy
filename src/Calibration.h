#pragma once

#include <string>
#include <vector>

struct AxisCalibration {
    int  rawCenter = 0;
    int  rawMin    = -1000;
    int  rawMax    = +1000;
    int  deadzone  = 0;       // 0..200, applied symmetrically around center
    bool invert    = false;
};

// One profile = one full set of axis calibrations.
struct CalibrationProfile {
    CalibrationProfile() {
        // The DJI camera wheel feels naturally inverted vs vJoy convention,
        // so default invert=true to preserve legacy behaviour.
        camera.invert = true;
    }

    std::string     name = "Default";
    AxisCalibration leftH;
    AxisCalibration leftV;
    AxisCalibration rightH;
    AxisCalibration rightV;
    AxisCalibration camera;

    // Map a raw axis value (-1000..+1000 nominal) to the calibrated range
    // -1000..+1000 according to this calibration.
    static int apply(int raw, const AxisCalibration& c);

    bool saveToFile(const std::string& path) const;
    bool loadFromFile(const std::string& path);
};

// Profile storage helpers (files live in %APPDATA%/dji-rc-to-vjoy/profiles).
namespace ProfileStore {
    std::string              folder();                       // creates if missing
    std::string              pathFor(const std::string& name);
    std::vector<std::string> list();
    bool                     removeProfile(const std::string& name);
}

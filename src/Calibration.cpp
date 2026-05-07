#include "Calibration.h"

#include <Windows.h>
#include <ShlObj.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#pragma comment(lib, "shell32.lib")

namespace fs = std::filesystem;

int CalibrationProfile::apply(int raw, const AxisCalibration& c)
{
    int centered = raw - c.rawCenter;
    int posSpan  = std::max(1, c.rawMax - c.rawCenter);
    int negSpan  = std::max(1, c.rawCenter - c.rawMin);
    int span     = (centered >= 0) ? posSpan : negSpan;

    long scaled = (long)centered * 1000 / span;
    if (scaled > 1000)  scaled = 1000;
    if (scaled < -1000) scaled = -1000;

    if (std::abs(scaled) < c.deadzone) scaled = 0;
    if (c.invert) scaled = -scaled;
    return (int)scaled;
}

namespace {
void writeAxis(std::ostream& os, const char* prefix, const AxisCalibration& a) {
    os << prefix << "_center="   << a.rawCenter << "\n"
       << prefix << "_min="      << a.rawMin    << "\n"
       << prefix << "_max="      << a.rawMax    << "\n"
       << prefix << "_deadzone=" << a.deadzone  << "\n"
       << prefix << "_invert="   << (a.invert ? 1 : 0) << "\n";
}
} // namespace

bool CalibrationProfile::saveToFile(const std::string& path) const
{
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;

    f << "# dji-rc-to-vjoy calibration profile\n";
    f << "name=" << name << "\n";
    writeAxis(f, "leftH",  leftH);
    writeAxis(f, "leftV",  leftV);
    writeAxis(f, "rightH", rightH);
    writeAxis(f, "rightV", rightV);
    writeAxis(f, "camera", camera);
    return true;
}

bool CalibrationProfile::loadFromFile(const std::string& path)
{
    std::ifstream f(path);
    if (!f) return false;

    auto axisFor = [&](const std::string& prefix) -> AxisCalibration* {
        if (prefix == "leftH")  return &leftH;
        if (prefix == "leftV")  return &leftV;
        if (prefix == "rightH") return &rightH;
        if (prefix == "rightV") return &rightV;
        if (prefix == "camera") return &camera;
        return nullptr;
    };

    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);

        if (key == "name") { name = val; continue; }

        auto sep = key.find('_');
        if (sep == std::string::npos) continue;
        std::string prefix = key.substr(0, sep);
        std::string field  = key.substr(sep + 1);

        AxisCalibration* a = axisFor(prefix);
        if (!a) continue;

        if      (field == "center")   a->rawCenter = std::atoi(val.c_str());
        else if (field == "min")      a->rawMin    = std::atoi(val.c_str());
        else if (field == "max")      a->rawMax    = std::atoi(val.c_str());
        else if (field == "deadzone") a->deadzone  = std::atoi(val.c_str());
        else if (field == "invert")   a->invert    = (val == "1");
    }
    return true;
}

std::string ProfileStore::folder()
{
    PWSTR roaming = nullptr;
    std::string base = ".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming))) {
        char buf[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, roaming, -1, buf, sizeof(buf), nullptr, nullptr);
        base = buf;
        CoTaskMemFree(roaming);
    }
    std::string path = base + "\\dji-rc-to-vjoy\\profiles";
    fs::create_directories(path);
    return path;
}

std::string ProfileStore::pathFor(const std::string& name)
{
    return folder() + "\\" + name + ".ini";
}

std::vector<std::string> ProfileStore::list()
{
    std::vector<std::string> out;
    std::error_code ec;
    for (auto& entry : fs::directory_iterator(folder(), ec)) {
        if (!entry.is_regular_file()) continue;
        auto p = entry.path();
        if (p.extension() != ".ini") continue;
        out.push_back(p.stem().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool ProfileStore::removeProfile(const std::string& name)
{
    std::error_code ec;
    return fs::remove(pathFor(name), ec);
}

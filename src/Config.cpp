#include "Config.h"

#include <Windows.h>
#include <ShlObj.h>
#include <fstream>
#include <sstream>

#pragma comment(lib, "shell32.lib")

std::string Config::filePath()
{
    PWSTR roaming = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming))) {
        return "config.ini";
    }
    char dir[MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, roaming, -1, dir, sizeof(dir), nullptr, nullptr);
    CoTaskMemFree(roaming);

    std::string folder = std::string(dir) + "\\dji-rc-to-vjoy";
    CreateDirectoryA(folder.c_str(), nullptr);
    return folder + "\\config.ini";
}

Config Config::load()
{
    Config c;
    std::ifstream f(filePath());
    if (!f) return c;

    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if      (key == "port")          c.lastPort      = val;
        else if (key == "vjoyId")        c.vjoyId        = std::atoi(val.c_str());
        else if (key == "autoStart")     c.autoStart     = (val == "1");
        else if (key == "activeProfile") c.activeProfile = val;
    }
    return c;
}

void Config::save() const
{
    std::ofstream f(filePath(), std::ios::trunc);
    if (!f) return;
    f << "port="          << lastPort      << "\n"
      << "vjoyId="        << vjoyId        << "\n"
      << "autoStart="     << (autoStart ? 1 : 0) << "\n"
      << "activeProfile=" << activeProfile << "\n";
}

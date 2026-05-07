#pragma once

#include <string>

struct Config {
    std::string lastPort = "COM3";
    int         vjoyId   = 1;
    bool        autoStart = false;
    std::string activeProfile = "Default";

    static Config load();
    void save() const;

private:
    static std::string filePath();
};

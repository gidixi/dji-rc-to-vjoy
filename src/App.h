#pragma once

#include "Calibration.h"
#include "Config.h"
#include "Controller.h"
#include "Serial.h"

#include <Windows.h>
#include <shellapi.h>
#include <chrono>
#include <d3d11.h>
#include <vector>
#include <string>

class App
{
public:
    int run(HINSTANCE hInstance);

private:
    bool createDeviceD3D(HWND hWnd);
    void cleanupDeviceD3D();
    void createRenderTarget();
    void cleanupRenderTarget();
    void renderFrame();

    void drawUI();
    void drawConnectionPanel();
    void drawProfilePanel();
    void drawStickPanel(const char* label, int x, int y);
    void drawButtonsPanel();
    void drawAxisSettingsPanel();
    void drawLogPanel();
    void drawCalibrationWizard();

    void refreshPorts();
    void refreshProfiles();
    void loadActiveProfile();
    void saveActiveProfile();

    void showTrayIcon();
    void hideTrayIcon();
    void minimizeToTray();
    void restoreFromTray();
    void showTrayMenu();

    static LRESULT WINAPI WndProc(HWND, UINT, WPARAM, LPARAM);

    static constexpr UINT WM_APP_TRAY   = WM_APP + 1;
    static constexpr UINT IDM_TRAY_SHOW = 1001;
    static constexpr UINT IDM_TRAY_QUIT = 1002;

private:
    enum class WizardStep { None, AskCenter, CapturingCenter, AskRange, CapturingRange, Done };

    HWND                     hwnd = nullptr;
    ID3D11Device*            device = nullptr;
    ID3D11DeviceContext*     deviceContext = nullptr;
    IDXGISwapChain*          swapChain = nullptr;
    ID3D11RenderTargetView*  rtv = nullptr;
    bool                     swapChainOccluded = false;
    UINT                     resizeWidth = 0;
    UINT                     resizeHeight = 0;

    Config                   config;
    Controller               controller;
    std::vector<ComPortInfo> ports;
    int                      selectedPort = -1;
    std::vector<std::string> logBuffer;
    bool                     autoScrollLog = true;

    std::vector<std::string> profileNames;
    int                      selectedProfile = -1;
    CalibrationProfile       profile;
    bool                     profileDirty = false;
    char                     newProfileName[64] = "";

    WizardStep                                       wizard = WizardStep::None;
    CalibrationProfile                               wizardScratch;
    std::chrono::steady_clock::time_point            wizardCenterStart;

    NOTIFYICONDATAW                                  nid{};
    bool                                             inTray = false;
};

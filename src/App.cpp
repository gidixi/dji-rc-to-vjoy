#include "App.h"

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"

#include <tchar.h>
#include <algorithm>
#include <cmath>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {
App* g_app = nullptr;
}

LRESULT WINAPI App::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (g_app && wParam != SIZE_MINIMIZED) {
            g_app->resizeWidth  = (UINT)LOWORD(lParam);
            g_app->resizeHeight = (UINT)HIWORD(lParam);
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_MINIMIZE && g_app) {
            g_app->minimizeToTray();
            return 0;
        }
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;  // disable ALT menu
        break;
    case App::WM_APP_TRAY:
        if (g_app) {
            UINT ev = LOWORD(lParam);
            if (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK || ev == NIN_SELECT) {
                g_app->restoreFromTray();
            } else if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
                g_app->showTrayMenu();
            }
        }
        return 0;
    case WM_COMMAND:
        if (g_app && LOWORD(wParam) == App::IDM_TRAY_SHOW) {
            g_app->restoreFromTray();
            return 0;
        }
        if (LOWORD(wParam) == App::IDM_TRAY_QUIT) {
            PostQuitMessage(0);
            return 0;
        }
        break;
    case WM_DESTROY:
        if (g_app) g_app->hideTrayIcon();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

bool App::createDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        createFlags, levels, _countof(levels), D3D11_SDK_VERSION,
        &sd, &swapChain, &device, &featureLevel, &deviceContext);
    if (hr == DXGI_ERROR_UNSUPPORTED) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
            createFlags, levels, _countof(levels), D3D11_SDK_VERSION,
            &sd, &swapChain, &device, &featureLevel, &deviceContext);
    }
    if (FAILED(hr)) return false;

    createRenderTarget();
    return true;
}

void App::cleanupDeviceD3D()
{
    cleanupRenderTarget();
    if (swapChain)     { swapChain->Release();     swapChain = nullptr; }
    if (deviceContext) { deviceContext->Release(); deviceContext = nullptr; }
    if (device)        { device->Release();        device = nullptr; }
}

void App::createRenderTarget()
{
    ID3D11Texture2D* backBuffer = nullptr;
    swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    if (backBuffer) {
        device->CreateRenderTargetView(backBuffer, nullptr, &rtv);
        backBuffer->Release();
    }
}

void App::cleanupRenderTarget()
{
    if (rtv) { rtv->Release(); rtv = nullptr; }
}

void App::refreshPorts()
{
    ports = Serial::enumeratePorts();
    selectedPort = -1;
    for (size_t i = 0; i < ports.size(); ++i) {
        if (ports[i].name == config.lastPort) {
            selectedPort = (int)i;
            break;
        }
    }
    if (selectedPort < 0 && !ports.empty()) selectedPort = 0;
}

void App::refreshProfiles()
{
    profileNames = ProfileStore::list();
    if (profileNames.empty()) {
        // Seed a Default profile on first run.
        CalibrationProfile def;
        def.name = "Default";
        def.saveToFile(ProfileStore::pathFor("Default"));
        profileNames.push_back("Default");
    }

    selectedProfile = -1;
    for (size_t i = 0; i < profileNames.size(); ++i) {
        if (profileNames[i] == config.activeProfile) { selectedProfile = (int)i; break; }
    }
    if (selectedProfile < 0) selectedProfile = 0;

    config.activeProfile = profileNames[selectedProfile];
    loadActiveProfile();
}

void App::loadActiveProfile()
{
    profile = CalibrationProfile{};
    profile.loadFromFile(ProfileStore::pathFor(config.activeProfile));
    profile.name = config.activeProfile;
    profileDirty = false;
    controller.setProfile(profile);
}

void App::saveActiveProfile()
{
    profile.saveToFile(ProfileStore::pathFor(config.activeProfile));
    profileDirty = false;
}

void App::showTrayIcon()
{
    nid = {};
    nid.cbSize           = sizeof(nid);
    nid.hWnd             = hwnd;
    nid.uID              = 1;
    nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon            = (HICON)LoadImageW(nullptr, IDI_APPLICATION,
                              IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
    wcscpy_s(nid.szTip, L"DJI RC to vJoy");
    Shell_NotifyIconW(NIM_ADD, &nid);
}

void App::hideTrayIcon()
{
    if (nid.hWnd) {
        Shell_NotifyIconW(NIM_DELETE, &nid);
        nid.hWnd = nullptr;
    }
}

void App::minimizeToTray()
{
    ShowWindow(hwnd, SW_HIDE);
    showTrayIcon();
    inTray = true;
}

void App::restoreFromTray()
{
    hideTrayIcon();
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    inTray = false;
}

void App::showTrayMenu()
{
    POINT pt;
    GetCursorPos(&pt);

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING,    IDM_TRAY_SHOW, L"Show");
    AppendMenuW(menu, MF_SEPARATOR, 0,             nullptr);
    AppendMenuW(menu, MF_STRING,    IDM_TRAY_QUIT, L"Quit");

    // Required so the menu dismisses when the user clicks outside it.
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void App::drawConnectionPanel()
{
    ImGui::SeparatorText("Connection");

    const bool busy = controller.status() != ControllerStatus::Idle &&
                      controller.status() != ControllerStatus::Error;

    ImGui::BeginDisabled(busy);
    ImGui::SetNextItemWidth(220);
    const char* preview = (selectedPort >= 0 && selectedPort < (int)ports.size())
        ? ports[selectedPort].friendlyName.c_str()
        : "(no ports)";
    if (ImGui::BeginCombo("COM port", preview)) {
        for (int i = 0; i < (int)ports.size(); ++i) {
            const bool selected = (selectedPort == i);
            if (ImGui::Selectable(ports[i].friendlyName.c_str(), selected))
                selectedPort = i;
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) refreshPorts();

    ImGui::SetNextItemWidth(120);
    ImGui::InputInt("vJoy ID", &config.vjoyId);
    if (config.vjoyId < 1)  config.vjoyId = 1;
    if (config.vjoyId > 16) config.vjoyId = 16;

    ImGui::Checkbox("Auto-start on launch", &config.autoStart);
    ImGui::EndDisabled();

    ImGui::Spacing();

    auto status = controller.status();
    const char* label = "Idle";
    ImVec4 color(0.7f, 0.7f, 0.7f, 1.0f);
    switch (status) {
        case ControllerStatus::Idle:     label = "Idle";     color = ImVec4(0.7f,0.7f,0.7f,1); break;
        case ControllerStatus::Starting: label = "Starting"; color = ImVec4(1.0f,0.8f,0.2f,1); break;
        case ControllerStatus::Running:  label = "Running";  color = ImVec4(0.3f,0.9f,0.3f,1); break;
        case ControllerStatus::Stopping: label = "Stopping"; color = ImVec4(1.0f,0.8f,0.2f,1); break;
        case ControllerStatus::Error:    label = "Error";    color = ImVec4(1.0f,0.4f,0.4f,1); break;
    }
    ImGui::TextUnformatted("Status: ");
    ImGui::SameLine();
    ImGui::TextColored(color, "%s", label);

    if (status == ControllerStatus::Error) {
        ImGui::TextColored(ImVec4(1,0.4f,0.4f,1), "%s", controller.lastError().c_str());
    }

    ImGui::Spacing();

    if (status == ControllerStatus::Idle || status == ControllerStatus::Error) {
        const bool canStart = (selectedPort >= 0);
        ImGui::BeginDisabled(!canStart);
        if (ImGui::Button("Connect", ImVec2(120, 0))) {
            config.lastPort = ports[selectedPort].name;
            config.save();
            controller.start(config.lastPort, (unsigned)config.vjoyId);
        }
        ImGui::EndDisabled();
    } else {
        if (ImGui::Button("Disconnect", ImVec2(120, 0))) {
            controller.stop();
        }
    }
}

void App::drawStickPanel(const char* label, int x, int y)
{
    ImGui::BeginGroup();
    ImGui::TextUnformatted(label);

    const float size = 140.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 center = ImVec2(origin.x + size * 0.5f, origin.y + size * 0.5f);

    // Background + crosshair
    dl->AddRectFilled(origin,
        ImVec2(origin.x + size, origin.y + size),
        IM_COL32(30, 30, 36, 255), 6.0f);
    dl->AddRect(origin,
        ImVec2(origin.x + size, origin.y + size),
        IM_COL32(80, 80, 90, 255), 6.0f);
    dl->AddLine(ImVec2(origin.x, center.y), ImVec2(origin.x + size, center.y), IM_COL32(60,60,70,255));
    dl->AddLine(ImVec2(center.x, origin.y), ImVec2(center.x, origin.y + size), IM_COL32(60,60,70,255));
    dl->AddCircle(center, size * 0.4f, IM_COL32(60,60,70,255), 32);

    // Stick dot: -1000..1000 maps to -size/2..+size/2
    float clampedX = std::max(-1000.0f, std::min(1000.0f, (float)x));
    float clampedY = std::max(-1000.0f, std::min(1000.0f, (float)y));
    ImVec2 dot = ImVec2(
        center.x + (clampedX / 1000.0f) * (size * 0.45f),
        center.y - (clampedY / 1000.0f) * (size * 0.45f)
    );
    dl->AddCircleFilled(dot, 8.0f, IM_COL32(80, 200, 255, 255));
    dl->AddCircle(dot, 8.0f, IM_COL32(255, 255, 255, 200));

    ImGui::Dummy(ImVec2(size, size));
    ImGui::Text("X: %+5d   Y: %+5d", x, y);
    ImGui::EndGroup();
}

void App::drawButtonsPanel()
{
    ImGui::SeparatorText("Levers / Buttons");

    auto state = controller.snapshot();

    auto led = [](const char* label, bool on) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        float r = 8.0f;
        ImU32 col = on ? IM_COL32(80, 230, 120, 255) : IM_COL32(60, 60, 70, 255);
        dl->AddCircleFilled(ImVec2(p.x + r, p.y + r + 2), r, col);
        dl->AddCircle(ImVec2(p.x + r, p.y + r + 2), r, IM_COL32(20,20,25,255));
        ImGui::Dummy(ImVec2(r * 2 + 4, r * 2 + 4));
        ImGui::SameLine();
        ImGui::TextUnformatted(label);
    };

    ImGui::Text("Left lever (raw: %+d)", state.leftLever);
    ImGui::Indent();
    led("OFF (btn 1)", state.buttons[0]);
    led("CL  (btn 2)", state.buttons[1]);
    led("HL  (btn 3)", state.buttons[2]);
    ImGui::Unindent();

    ImGui::Spacing();
    ImGui::Text("Right lever (raw: %+d)", state.rightLever);
    ImGui::Indent();
    led("GPS  (btn 4)", state.buttons[3]);
    led("ATTI (btn 5)", state.buttons[4]);
    led("F    (btn 6)", state.buttons[5]);
    ImGui::Unindent();

    ImGui::Spacing();
    ImGui::Text("Camera wheel:");
    float cam = std::max(-1000.0f, std::min(1000.0f, (float)state.camera));
    float t = (cam + 1000.0f) / 2000.0f;
    ImGui::ProgressBar(t, ImVec2(220, 0), "");
    ImGui::SameLine();
    ImGui::Text("%+5d", state.camera);
}

void App::drawLogPanel()
{
    ImGui::SeparatorText("Log");
    ImGui::Checkbox("Auto-scroll", &autoScrollLog);
    ImGui::SameLine();
    if (ImGui::Button("Clear")) logBuffer.clear();

    ImGui::BeginChild("##log", ImVec2(0, 0), ImGuiChildFlags_Borders);
    for (const auto& line : logBuffer) {
        ImGui::TextUnformatted(line.c_str());
    }
    if (autoScrollLog && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
}

void App::drawProfilePanel()
{
    ImGui::SeparatorText("Profile");

    ImGui::SetNextItemWidth(200);
    const char* preview = (selectedProfile >= 0 && selectedProfile < (int)profileNames.size())
        ? profileNames[selectedProfile].c_str()
        : "(none)";
    if (ImGui::BeginCombo("Active", preview)) {
        for (int i = 0; i < (int)profileNames.size(); ++i) {
            bool sel = (selectedProfile == i);
            if (ImGui::Selectable(profileNames[i].c_str(), sel)) {
                if (profileDirty) saveActiveProfile();
                selectedProfile = i;
                config.activeProfile = profileNames[i];
                config.save();
                loadActiveProfile();
            }
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    ImGui::SameLine();
    if (ImGui::Button("Save")) saveActiveProfile();
    ImGui::SameLine();
    if (profileDirty) ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "(unsaved)");

    ImGui::SetNextItemWidth(160);
    ImGui::InputTextWithHint("##newname", "new profile name", newProfileName, sizeof(newProfileName));
    ImGui::SameLine();
    if (ImGui::Button("New")) {
        std::string n(newProfileName);
        if (!n.empty()) {
            CalibrationProfile p;
            p.name = n;
            p.saveToFile(ProfileStore::pathFor(n));
            config.activeProfile = n;
            config.save();
            newProfileName[0] = 0;
            refreshProfiles();
        }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(profileNames.size() <= 1);
    if (ImGui::Button("Delete")) ImGui::OpenPopup("Confirm delete");
    ImGui::EndDisabled();

    if (ImGui::BeginPopupModal("Confirm delete", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete profile \"%s\"?", config.activeProfile.c_str());
        if (ImGui::Button("Delete", ImVec2(120, 0))) {
            ProfileStore::removeProfile(config.activeProfile);
            // Pick a remaining profile as active.
            auto remaining = ProfileStore::list();
            config.activeProfile = remaining.empty() ? "Default" : remaining.front();
            config.save();
            refreshProfiles();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    ImGui::Spacing();
    if (ImGui::Button("Calibrate...", ImVec2(180, 0))) {
        wizard = WizardStep::AskCenter;
        wizardScratch = profile;
        ImGui::OpenPopup("Calibration");
    }
}

void App::drawAxisSettingsPanel()
{
    ImGui::SeparatorText("Axis settings");

    auto axisRow = [&](const char* label, AxisCalibration& a) {
        ImGui::PushID(label);
        ImGui::Text("%s", label);
        ImGui::SameLine(120);

        ImGui::SetNextItemWidth(140);
        if (ImGui::SliderInt("deadzone", &a.deadzone, 0, 200)) profileDirty = true;

        ImGui::SameLine();
        if (ImGui::Checkbox("invert", &a.invert)) profileDirty = true;

        ImGui::SameLine();
        ImGui::TextDisabled("ctr=%d  [%d..%d]", a.rawCenter, a.rawMin, a.rawMax);
        ImGui::PopID();
    };

    axisRow("Left X",    profile.leftH);
    axisRow("Left Y",    profile.leftV);
    axisRow("Right X",   profile.rightH);
    axisRow("Right Y",   profile.rightV);
    axisRow("Camera",    profile.camera);

    if (profileDirty) controller.setProfile(profile);
}

void App::drawCalibrationWizard()
{
    if (wizard == WizardStep::None) return;

    ImGui::SetNextWindowSize(ImVec2(420, 220), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Calibration", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    auto state = controller.snapshot();
    const bool running = (controller.status() == ControllerStatus::Running);

    if (!running) {
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1),
            "Connect to the controller first, then start the wizard.");
        if (ImGui::Button("Close")) {
            wizard = WizardStep::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
        return;
    }

    switch (wizard) {
    case WizardStep::AskCenter:
        ImGui::TextWrapped("Step 1/2 - CENTER");
        ImGui::Spacing();
        ImGui::TextWrapped("Leave both sticks and the camera wheel at their resting (center) "
                           "position, then click Capture. The next second is averaged to find "
                           "the true zero of each axis.");
        ImGui::Spacing();
        if (ImGui::Button("Capture (1s)", ImVec2(160, 0))) {
            controller.beginCenterCapture();
            wizardCenterStart = std::chrono::steady_clock::now();
            wizard = WizardStep::CapturingCenter;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            wizard = WizardStep::None;
            ImGui::CloseCurrentPopup();
        }
        break;

    case WizardStep::CapturingCenter: {
        auto elapsed = std::chrono::steady_clock::now() - wizardCenterStart;
        float t = std::chrono::duration<float>(elapsed).count();
        ImGui::Text("Sampling center... keep sticks still");
        ImGui::ProgressBar(std::min(1.0f, t / 1.0f));
        ImGui::Text("Live raw  L:(%+5d,%+5d)  R:(%+5d,%+5d)  cam:%+5d",
            state.rawLeftH, state.rawLeftV, state.rawRightH, state.rawRightV, state.rawCamera);
        if (t >= 1.0f) {
            controller.endCenterCapture(wizardScratch);
            wizard = WizardStep::AskRange;
        }
        break;
    }

    case WizardStep::AskRange:
        ImGui::TextWrapped("Step 2/2 - RANGE");
        ImGui::Spacing();
        ImGui::TextWrapped("Move both sticks slowly through their full range (full circles, "
                           "all four corners) and roll the camera wheel from end to end. "
                           "Click Done when you're satisfied with the captured min/max.");
        ImGui::Spacing();
        if (ImGui::Button("Start sweep", ImVec2(160, 0))) {
            controller.beginRangeCapture();
            wizard = WizardStep::CapturingRange;
        }
        ImGui::SameLine();
        if (ImGui::Button("Back")) wizard = WizardStep::AskCenter;
        break;

    case WizardStep::CapturingRange:
        ImGui::Text("Move sticks to extremes...");
        ImGui::Text("Live raw  L:(%+5d,%+5d)  R:(%+5d,%+5d)  cam:%+5d",
            state.rawLeftH, state.rawLeftV, state.rawRightH, state.rawRightV, state.rawCamera);
        ImGui::Separator();
        if (ImGui::Button("Done", ImVec2(160, 0))) {
            controller.endRangeCapture(wizardScratch);
            wizard = WizardStep::Done;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            controller.endRangeCapture(wizardScratch);  // stop capture
            wizard = WizardStep::None;
            ImGui::CloseCurrentPopup();
        }
        break;

    case WizardStep::Done:
        ImGui::Text("Captured values:");
        ImGui::Indent();
        ImGui::Text("Left X:  ctr=%-5d  [%d .. %d]",
            wizardScratch.leftH.rawCenter, wizardScratch.leftH.rawMin, wizardScratch.leftH.rawMax);
        ImGui::Text("Left Y:  ctr=%-5d  [%d .. %d]",
            wizardScratch.leftV.rawCenter, wizardScratch.leftV.rawMin, wizardScratch.leftV.rawMax);
        ImGui::Text("Right X: ctr=%-5d  [%d .. %d]",
            wizardScratch.rightH.rawCenter, wizardScratch.rightH.rawMin, wizardScratch.rightH.rawMax);
        ImGui::Text("Right Y: ctr=%-5d  [%d .. %d]",
            wizardScratch.rightV.rawCenter, wizardScratch.rightV.rawMin, wizardScratch.rightV.rawMax);
        ImGui::Text("Camera:  ctr=%-5d  [%d .. %d]",
            wizardScratch.camera.rawCenter, wizardScratch.camera.rawMin, wizardScratch.camera.rawMax);
        ImGui::Unindent();
        ImGui::Spacing();
        if (ImGui::Button("Apply & save", ImVec2(160, 0))) {
            // Preserve user-set deadzone/invert from the live profile.
            auto carry = [](AxisCalibration& dst, const AxisCalibration& src) {
                dst.deadzone = src.deadzone;
                dst.invert   = src.invert;
            };
            carry(wizardScratch.leftH,  profile.leftH);
            carry(wizardScratch.leftV,  profile.leftV);
            carry(wizardScratch.rightH, profile.rightH);
            carry(wizardScratch.rightV, profile.rightV);
            carry(wizardScratch.camera, profile.camera);
            wizardScratch.name = profile.name;
            profile = wizardScratch;
            controller.setProfile(profile);
            saveActiveProfile();
            wizard = WizardStep::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard")) {
            wizard = WizardStep::None;
            ImGui::CloseCurrentPopup();
        }
        break;

    default:
        break;
    }

    ImGui::EndPopup();
}

void App::drawUI()
{
    // Pull new log lines from the controller worker thread.
    auto fresh = controller.drainLog();
    for (auto& l : fresh) logBuffer.push_back(std::move(l));
    while (logBuffer.size() > 1000) logBuffer.erase(logBuffer.begin());

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("DJI RC to vJoy", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove     | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImGui::Columns(2, nullptr, true);

    drawConnectionPanel();
    ImGui::Spacing();
    drawProfilePanel();

    ImGui::Spacing();
    ImGui::SeparatorText("Sticks");
    auto state = controller.snapshot();
    drawStickPanel("Left",  state.leftHorizontal,  state.leftVertical);
    ImGui::SameLine();
    drawStickPanel("Right", state.rightHorizontal, state.rightVertical);

    ImGui::Spacing();
    drawAxisSettingsPanel();

    ImGui::Spacing();
    drawButtonsPanel();

    ImGui::NextColumn();
    drawLogPanel();

    ImGui::Columns(1);

    drawCalibrationWizard();

    ImGui::End();
}

void App::renderFrame()
{
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    drawUI();

    ImGui::Render();
    const float clear[4] = { 0.10f, 0.10f, 0.12f, 1.0f };
    deviceContext->OMSetRenderTargets(1, &rtv, nullptr);
    deviceContext->ClearRenderTargetView(rtv, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    HRESULT hr = swapChain->Present(1, 0);
    swapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
}

int App::run(HINSTANCE hInstance)
{
    g_app = this;

    config = Config::load();

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_CLASSDC;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"DjiRcToVjoyWnd";
    RegisterClassExW(&wc);

    hwnd = CreateWindowExW(0, wc.lpszClassName, L"DJI RC to vJoy",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 980, 640,
        nullptr, nullptr, hInstance, nullptr);

    if (!createDeviceD3D(hwnd)) {
        cleanupDeviceD3D();
        UnregisterClassW(wc.lpszClassName, hInstance);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;  // we manage persistence via Config

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding  = 4.0f;
    style.GrabRounding   = 4.0f;
    style.WindowPadding  = ImVec2(12, 12);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(device, deviceContext);

    refreshPorts();
    refreshProfiles();
    if (config.autoStart && selectedPort >= 0) {
        controller.start(ports[selectedPort].name, (unsigned)config.vjoyId);
    }

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (inTray) {
            // Hidden in the system tray — skip rendering until restored.
            Sleep(50);
            continue;
        }

        if (swapChainOccluded && swapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
            Sleep(10);
            continue;
        }
        swapChainOccluded = false;

        if (resizeWidth != 0 && resizeHeight != 0) {
            cleanupRenderTarget();
            swapChain->ResizeBuffers(0, resizeWidth, resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            resizeWidth = resizeHeight = 0;
            createRenderTarget();
        }

        renderFrame();
    }

    controller.stop();
    config.save();
    hideTrayIcon();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    cleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInstance);
    return 0;
}

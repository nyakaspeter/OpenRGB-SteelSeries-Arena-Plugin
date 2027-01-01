// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "OpenRGBPluginInterface.h"
#include "RGBController_Virtual.h"
#include <QCoreApplication>

class Host : public OpenRGBPluginAPIInterface
{
public:
    RGBControllerInterface* device = nullptr;
    RGBControllerInterface* second = nullptr;
    void LogEntry(const char*, int, unsigned int, const char*, ...) override {}
    RGBControllerInterface* CreateVirtualRGBController(RGBController_Setup* s) override
    {
        return new RGBController_Virtual(s);
    }
    void RegisterVirtualRGBController(RGBControllerInterface* c) override
    {
        QMetaObject::invokeMethod(qApp, [this,c] { (device ? second : device) = c; }, Qt::BlockingQueuedConnection);
    }
    void UnregisterVirtualRGBController(RGBControllerInterface* c) override
    {
        c->ClearCallbacks();
        QMetaObject::invokeMethod(qApp, [this,c] { (device == c ? device : second) = nullptr; }, Qt::BlockingQueuedConnection);
    }
    void DeleteVirtualRGBController(RGBControllerInterface* c) override
    {
        delete static_cast<RGBController_Virtual*>(c);
    }
    void RegisterVirtualRGBControllerInThread(RGBControllerInterface* rgb_controller) override { std::abort(); }
    void UpdateVirtualRGBController(RGBControllerInterface* rgb_controller, RGBController_Setup* setup) override { std::abort(); }
    void UnregisterVirtualRGBControllerInThread(RGBControllerInterface* rgb_controller) override { std::abort(); }
    void ClearActiveProfile() override { std::abort(); }
    std::vector<std::string> GetProfileList() override { std::abort(); }
    bool LoadProfile(std::string profile_name) override { std::abort(); }
    bool SaveProfileFromPlugin(std::string profile_name, std::string plugin_name, nlohmann::json plugin_data) override { std::abort(); }
    filesystem::path GetConfigurationDirectory() override { std::abort(); }
    bool GetDetectionEnabled() override { std::abort(); }
    unsigned int GetDetectionPercent() override { std::abort(); }
    std::string GetDetectionString() override { std::abort(); }
    void RescanDevices() override { std::abort(); }
    void WaitForDetection() override { std::abort(); }
    std::vector<RGBControllerInterface*> GetRGBControllers() override { std::abort(); }
    nlohmann::json GetDeviceDescriptionJSON(RGBControllerInterface* controller) override { std::abort(); }
    nlohmann::json GetLEDDescriptionJSON(led led) override { std::abort(); }
    nlohmann::json GetMatrixMapDescriptionJSON(matrix_map_type matrix_map) override { std::abort(); }
    nlohmann::json GetModeDescriptionJSON(mode mode) override { std::abort(); }
    nlohmann::json GetSegmentDescriptionJSON(segment segment) override { std::abort(); }
    nlohmann::json GetZoneDescriptionJSON(zone zone) override { std::abort(); }
    RGBControllerInterface* SetDeviceDescriptionJSON(nlohmann::json controller_json) override { std::abort(); }
    led SetLEDDescriptionJSON(nlohmann::json led_json) override { std::abort(); }
    matrix_map_type SetMatrixMapDescriptionJSON(nlohmann::json matrix_map_json) override { std::abort(); }
    mode SetModeDescriptionJSON(nlohmann::json mode_json) override { std::abort(); }
    segment SetSegmentDescriptionJSON(nlohmann::json segment_json) override { std::abort(); }
    zone SetZoneDescriptionJSON(nlohmann::json zone_json) override { std::abort(); }
    bool CompareControllers(RGBControllerInterface* controller_1, RGBControllerInterface* controller_2) override { std::abort(); }
    std::string DeviceTypeToString(device_type type) override { std::abort(); }
    bool SetModeValuesFromMode(mode& destination, mode& source) override { std::abort(); }
    // Lighting timeout must never be cached in OpenRGB settings.
    nlohmann::json GetSettings(std::string) override { std::abort(); }
    void SaveSettings() override { std::abort(); }
    void SetSettings(std::string, nlohmann::json) override { std::abort(); }
};

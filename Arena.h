// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <condition_variable>
#include <mutex>
#include <chrono>
#include <optional>
#include <hidapi.h>
#include "Model.h"
#include "Protocol.h"
#include <QAbstractNativeEventFilter>
#include <QThread>
#include "OpenRGBPluginInterface.h"

class Arena final : public QObject, public OpenRGBPluginInterface, public QAbstractNativeEventFilter
{
    Q_OBJECT
    // Keep the embedded version synchronized with GetPluginInfo().
    Q_PLUGIN_METADATA(IID OpenRGBPluginInterface_IID FILE "Arena.json")
    Q_INTERFACES(OpenRGBPluginInterface)

public:
    ~Arena() override { Unload(); }
    unsigned int GetPluginAPIVersion() override { return OPENRGB_PLUGIN_API_VERSION; }
    OpenRGBPluginInfo GetPluginInfo() override;
    void Load(OpenRGBPluginAPIInterface* host) override;
    void Unload() override;
    QWidget* GetWidget() override;
    QMenu* GetTrayMenu() override { return nullptr; }
    void OnProfileAboutToLoad() override;
    void OnProfileLoad(nlohmann::json data) override;
    nlohmann::json OnProfileSave() override;
    unsigned char* OnSDKCommand(unsigned int, unsigned char*, unsigned int* size) override
    {
        if(size) *size = 0;
        return nullptr;
    }
    void ProfileManagerUpdated(unsigned int) override {}
    void ResourceManagerUpdated(unsigned int) override {}
    void SettingsManagerUpdated(unsigned int) override {}
    bool nativeEventFilter(const QByteArray&, void*, qintptr*) override;

signals:
    void Detected(int product);

private:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;

    struct Device
    {
        Arena* owner;
        arena::Model model;
        RGBControllerInterface* controller = nullptr;
        nlohmann::json pending;
        bool dirty = false;
        bool profile_loaded = false;
        int pending_timeout = -1;
        bool timeout_edit = false;
        std::optional<arena::Report> preset, curve;
        Time eq_due = Time::max();

        // Only the USB worker accesses the transport and scheduler state.
        hid_device* handle = nullptr;
        Time retry{};
        Time next_write{};
        Time save_at = Time::max();
        bool hardware = false;
        bool failed = false;
        std::optional<arena::Report> sent, previous;
        std::string status;

        void Log(unsigned int level, const std::string& message);
        void Open();
        void Close();
        void Apply(std::unique_lock<std::mutex>& lock);
    };

    Device devices[2]{{this, arena::Seven}, {this, arena::Nine}};
    QWidget* Settings(Device& d);
    void Run();
    static void Update(void* self);
    static void UpdateIndexed(void* self, int);

    OpenRGBPluginAPIInterface* api = nullptr;
    QThread* worker = nullptr;
    std::mutex mutex;
    std::mutex profile_mutex;
    std::condition_variable changed;
    bool stopping = false;
    bool reopen = false;
};

// SPDX-License-Identifier: GPL-2.0-or-later
#include "Arena.h"
#include "Controller.h"
#include "LogManager.h"
#include <QCoreApplication>
#include <QEvent>
#include <QComboBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QSlider>
#include <QSignalBlocker>
#include <QScrollArea>
#include <chrono>
#include <optional>
#include <hidapi.h>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dbt.h>
#endif

using namespace std::chrono_literals;
static_assert(OPENRGB_PLUGIN_API_VERSION == 5);

OpenRGBPluginInfo Arena::GetPluginInfo()
{
    OpenRGBPluginInfo info{};
    info.Name        = "SteelSeries Arena";
    info.Description = "USB lighting for Arena 7 and Arena 9";
    info.Version     = "0.5.1";
    info.Location    = OPENRGB_PLUGIN_LOCATION_SETTINGS;
    info.Label       = info.Name;
    return info;
}

QWidget* Arena::Settings(Device& d)
{
    auto* box = new QGroupBox(QString::fromUtf8(d.model.name));
    auto* grid = new QGridLayout(box);
    grid->setVerticalSpacing(8);
    auto* save = new QPushButton(tr("Save"));
    save->setEnabled(false);
    save->setToolTip(tr("In Direct mode, onboard saving waits for a hardware lighting mode."));
    grid->addWidget(save, 5, 0, 1, 10, Qt::AlignRight);
    auto* presets = new QComboBox;
    presets->setObjectName("presets");
    presets->addItems({tr("Flat"), tr("Bass Boost"), tr("Smiley"), tr("Excite"), tr("Focus"), tr("Custom")});
    presets->setPlaceholderText(tr("Unchanged"));
    presets->setCurrentIndex(-1);
    grid->addWidget(new QLabel(tr("Equalizer")), 0, 0, 1, 3);
    grid->addWidget(presets, 0, 3, 1, 7);

    constexpr const char* frequencies[] = {"32", "64", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"};
    std::array<QSlider*, 10> sliders{};
    std::array<QLabel*, 10> values{};
    for(int i = 0; i < 10; ++i)
    {
        auto* slider = sliders[i] = new QSlider(Qt::Vertical);
        slider->setRange(-20, 20);
        slider->setPageStep(2);
        slider->setTickInterval(10);
        slider->setTickPosition(QSlider::TicksRight);
        slider->setMinimumHeight(130);
        slider->setEnabled(false);
        slider->setAccessibleName(tr("%1 Hz gain").arg(frequencies[i]));
        values[i] = new QLabel("-");
        grid->setColumnStretch(i, 1);
        grid->setColumnMinimumWidth(i, 36);
        grid->addWidget(new QLabel(frequencies[i]), 1, i, Qt::AlignCenter);
        grid->addWidget(slider, 2, i, Qt::AlignHCenter);
        grid->addWidget(values[i], 3, i, Qt::AlignCenter);
    }
    const auto display = [](int v) { return QString::number(v / 2.0, 'f', v % 2 ? 1 : 0); };
    for(int i = 0; i < 10; ++i)
    {
        connect(sliders[i], &QSlider::valueChanged, this, [=](int value)
        {
            if(presets->currentIndex() != arena::Custom) return;
            values[i]->setText(display(value));
            presets->setProperty("edited", true);
            save->setEnabled(true);
        });
    }
    connect(presets, &QComboBox::activated, this, [=, custom = arena::Gains{}](int index) mutable
    {
        if(index < 0 || index > arena::Custom) return;
        const bool editable = index == arena::Custom;
        for(int i = 0; i < 10; ++i)
        {
            QSignalBlocker block(sliders[i]);
            if(sliders[i]->isEnabled()) custom[i] = sliders[i]->value();
            const int v = editable ? custom[i] : arena::PresetCurves[index][i];
            sliders[i]->setValue(v);
            sliders[i]->setEnabled(editable);
            values[i]->setText(display(v));
        }
        presets->setProperty("edited", true);
        save->setEnabled(true);
    });

    auto* timeout = new QComboBox;
    timeout->setObjectName("timeout");
    timeout->addItems({tr("Never"), tr("10 seconds"), tr("1 minute"), tr("5 minutes"),
                       tr("10 minutes"), tr("15 minutes"), tr("30 minutes"), tr("60 minutes")});
    timeout->setPlaceholderText(tr("Unchanged"));
    timeout->setCurrentIndex(d.pending_timeout);
    grid->addWidget(new QLabel(tr("Lighting timeout")), 4, 0, 1, 3);
    grid->addWidget(timeout, 4, 3, 1, 7);
    connect(timeout, &QComboBox::activated, this, [=](int index)
    {
        if(index < 0 || index > 7) return;
        timeout->setProperty("edited", true);
        save->setEnabled(true);
    });
    connect(save, &QPushButton::clicked, this, [=, &d]()
    {
        const int index = presets->property("edited").toBool() ? presets->currentIndex() : -1;
        const int timeout_index = timeout->property("edited").toBool() ? timeout->currentIndex() : -1;
        arena::Gains gains{};
        for(size_t j = 0; j < gains.size(); ++j) gains[j] = sliders[j]->value();
        presets->setProperty("edited", false);
        timeout->setProperty("edited", false);
        save->setEnabled(false);
        std::lock_guard guard(mutex);
        if(index >= 0)
        {
            d.preset = arena::Preset(static_cast<uint8_t>(index));
            d.curve.reset();
            if(index == arena::Custom) d.curve = arena::Equalizer(gains);
            d.eq_due = Clock::now();
        }
        if(timeout_index >= 0)
        {
            d.pending_timeout = timeout_index;
            d.timeout_edit = true;
        }
        changed.notify_one();
    });
    return box;
}

QWidget* Arena::GetWidget()
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* waiting = new QLabel(tr("Waiting for Arena speakers"));
    layout->addWidget(waiting);
    std::scoped_lock lock(profile_mutex, mutex);
    for(auto& d : devices)
    {
        auto* box = Settings(d);
        layout->addWidget(box);
        box->setVisible(d.controller != nullptr);
        if(d.controller) waiting->hide();
        connect(this, &Arena::Detected, page, [=, product = d.model.product](int id)
        {
            if(product != id) return;
            waiting->hide();
            box->show();
        });
    }
    layout->addStretch();
    scroll->setWidget(page);
    return scroll;
}

void Arena::OnProfileAboutToLoad()
{
    std::lock_guard lock(profile_mutex);
    for(auto& d : devices) d.pending = nullptr;
}

void Arena::OnProfileLoad(nlohmann::json data)
{
    const auto valid = [](const nlohmann::json& n, unsigned int max)
    {
        return n.is_number_integer() && n >= 0 && n <= max;
    };
    std::scoped_lock lock(profile_mutex, mutex);
    for(auto& d : devices)
    {
        if(!data.contains(d.model.name)) continue;
        if(d.controller)
        {
            // The host restores the controller itself once registered.
            d.profile_loaded = d.dirty = true;
            changed.notify_one();
            continue;
        }
        auto& state = data[d.model.name];
        if(!state.is_object() || !valid(state["mode"], arena::Visualizer) ||
           !valid(state["brightness"], arena::MaxLevel)) continue;
        if(state.contains("speed") && !valid(state["speed"], 10)) continue;
        const auto& colors = state["colors"];
        if(!colors.is_array() || colors.size() != 4 ||
           !std::all_of(colors.begin(), colors.end(), [&](const auto& c) { return valid(c, 0xFFFFFF); })) continue;
        d.pending = std::move(state);
    }
}

nlohmann::json Arena::OnProfileSave()
{
    std::lock_guard lock(profile_mutex);
    auto data = nlohmann::json::object();
    for(auto& d : devices)
    {
        auto* c = d.controller;
        if(!c)
        {
            if(!d.pending.is_null()) data[d.model.name] = d.pending;
            continue;
        }
        const int active = c->GetActiveMode();
        auto& state = data[d.model.name];
        state["mode"] = active;
        state["brightness"] = c->GetModeBrightness(active);
        if(active == arena::Breathe || active == arena::ColorShift)
            state["speed"] = c->GetModeSpeed(active);
        for(unsigned int i = 0; i < 4; ++i) state["colors"].push_back(c->GetColor(i));
    }
    return data;
}

void Arena::Load(OpenRGBPluginAPIInterface* host)
{
    if(worker) return;
    api = host;
    stopping = reopen = false;
    for(auto& d : devices) d = Device{this, d.model};
    QCoreApplication::instance()->installNativeEventFilter(this);
    worker = QThread::create([this] { Run(); });
    // Let PluginManager finish scanning and populating its ActivePlugins vector.
    // The queued start is cancelled if the worker is deleted before dispatch.
    QMetaObject::invokeMethod(worker, [this] { worker->start(); }, Qt::QueuedConnection);
}

void Arena::Unload()
{
    if(!worker) return;
    if(auto* app = QCoreApplication::instance()) app->removeNativeEventFilter(this);
    {
        std::lock_guard lock(mutex);
        stopping = true;
    }
    changed.notify_one();

    // OpenRGB and Effects synchronously invoke GUI slots on device list changes.
    // Drain queued method calls while joining, without accepting new user input.
    while(!worker->wait(5))
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
    }
    delete worker;
    worker = nullptr;
    api = nullptr;
    OnProfileAboutToLoad();
}

void Arena::Update(void* self)
{
    auto& d = *static_cast<Device*>(self);
    std::lock_guard lock(d.owner->mutex);
    d.dirty = true;
    d.owner->changed.notify_one();
}

void Arena::UpdateIndexed(void* self, int)
{
    Update(self);
}

bool Arena::nativeEventFilter(const QByteArray&, void* message, qintptr*)
{
#ifdef Q_OS_WIN
    const auto* msg = static_cast<MSG*>(message);
    if((msg->message == WM_POWERBROADCAST &&
        (msg->wParam == PBT_APMRESUMEAUTOMATIC || msg->wParam == PBT_APMRESUMESUSPEND)) ||
       (msg->message == WM_DEVICECHANGE && msg->wParam == DBT_DEVNODES_CHANGED))
    {
        std::lock_guard guard(mutex);
        reopen = true;
        changed.notify_one();
    }
#else
    Q_UNUSED(message)
#endif
    return false;
}

void Arena::Device::Log(unsigned int level, const std::string& message)
{
    if(status == message) return;
    status = message;
    owner->api->LogEntry(__FILE__, __LINE__, level, "[Arena] %s: %s", model.name, message.c_str());
}

void Arena::Device::Close()
{
    if(handle) hid_close(handle);
    handle = nullptr;
    sent.reset();
}

void Arena::Device::Open()
{
    bool matched = false;
    auto* list = hid_enumerate(arena::Vendor, model.product);
    for(auto* item = list; item && !handle; item = item->next)
    {
        if(item->vendor_id != arena::Vendor || item->product_id != model.product ||
           item->usage_page != arena::UsagePage || item->interface_number != 4 ||
           item->bus_type != HID_API_BUS_USB || !item->path) continue;
        matched = true;
        handle = hid_open_path(item->path);
    }
    hid_free_enumeration(list);
    if(!handle)
    {
        Log(matched ? LL_WARNING : LL_INFO, matched ? "Cannot open lighting interface" :
            std::string("Waiting for ") + model.location);
        retry = Clock::now() + 5s;
#ifdef Q_OS_WIN
        // New USB attachments wake both models through WM_DEVICECHANGE.
        if(!matched && !controller) retry = Time::max();
#endif
        return;
    }
    if(!failed) Log(LL_INFO, "Connected to lighting interface");
    if(controller) return;
    auto setup = arena::Setup(model, this, Update, UpdateIndexed);
    auto* c = owner->api->CreateVirtualRGBController(&setup);
    if(!c)
    {
        Log(LL_ERROR, "Virtual controller creation failed");
        Close();
        retry = Clock::now() + 5s;
        return;
    }
    owner->api->RegisterVirtualRGBController(c);
    nlohmann::json saved;
    {
        std::lock_guard guard(owner->profile_mutex);
        controller = c;
        saved.swap(pending);
    }
    emit owner->Detected(model.product);
    if(qEnvironmentVariable(model.test_key) == "RGBW")
    {
        c->SetModeBrightness(0, arena::MaxLevel);
        c->SetColor(0, ToRGBColor(255, 0, 0));
        c->SetColor(1, ToRGBColor(0, 255, 0));
        c->SetColor(2, ToRGBColor(0, 0, 255));
        c->SetColor(3, ToRGBColor(255, 255, 255));
        c->SetActiveMode(0);
        c->UpdateLEDs();
    }
    else if(!saved.is_null())
    {
        const int active = saved["mode"].get<int>();
        c->SetModeBrightness(active, saved["brightness"].get<unsigned int>());
        if(saved.contains("speed")) c->SetModeSpeed(active, saved["speed"].get<unsigned int>());
        for(unsigned int i = 0; i < 4; ++i) c->SetColor(i, saved["colors"][i].get<RGBColor>());
        c->SetActiveMode(active);
        c->UpdateLEDs();
    }
}

void Arena::Run()
{
    if(hid_init() != 0)
    {
        api->LogEntry(__FILE__, __LINE__, LL_ERROR, "[Arena] HIDAPI initialization failed");
        return;
    }
    std::unique_lock lock(mutex);
    while(!stopping)
    {
        if(reopen)
        {
            reopen = false;
            for(auto& d : devices)
            {
                d.Close();
                d.retry = Clock::now() + 500ms;
            }
        }

        for(auto& d : devices)
        {
            if(stopping || reopen) break;
            if(!d.handle && Clock::now() >= d.retry)
            {
                lock.unlock();
                d.Open();
                lock.lock();
                d.dirty |= d.previous.has_value();
            }
            if(d.handle && !stopping && !reopen && Clock::now() >= d.next_write &&
               (d.dirty || d.timeout_edit || Clock::now() >= std::min(d.save_at, d.eq_due)))
                d.Apply(lock);
        }
        // Recompute after unlocked I/O so callbacks for either model cannot be lost.
        if(stopping || reopen) continue;
        auto wake = Time::max();
        for(const auto& d : devices)
        {
            if(!d.handle) wake = std::min(wake, d.retry);
            else if(d.dirty || d.timeout_edit) wake = std::min(wake, d.next_write);
            else wake = std::min(wake, std::max(std::min(d.save_at, d.eq_due), d.next_write));
        }
        if(wake == Time::max()) changed.wait(lock);
        else if(wake > Clock::now()) changed.wait_until(lock, wake);
    }
    lock.unlock();

    for(auto& d : devices)
    {
        d.Close();
        RGBControllerInterface* c;
        {
            std::lock_guard guard(profile_mutex);
            c = d.controller;
            d.controller = nullptr;
        }
        if(c)
        {
            api->UnregisterVirtualRGBController(c);
            api->DeleteVirtualRGBController(c);
        }
    }
    hid_exit();
}

void Arena::Device::Apply(std::unique_lock<std::mutex>& lock)
{
    // Only explicit EQ edits enqueue audio reports. Opening settings, profiles
    // and ordinary reconnects must never overwrite the existing sound.
    if(eq_due != Time::max()) save_at = Time::max();
    if(Clock::now() >= eq_due)
    {
        auto& pending_report = preset ? preset : curve;
        const auto report = *pending_report;
        pending_report.reset();
        eq_due = curve ? Clock::now() + 60ms : Time::max();
        lock.unlock();
        const bool ok = hid_send_output_report(handle, report.data(), report.size()) == int(report.size());
        if(!ok)
        {
            Log(LL_WARNING, "EQ write failed, select the preset again");
            Close();
            retry = Clock::now() + 3s;
        }
        lock.lock();
        if(!ok)
        {
            preset.reset();
            curve.reset();
            eq_due = Time::max();
        }
        else
        {
            next_write = Clock::now() + 16667us;
            // Save is shared with RGB. Never commit a Direct effect frame.
            if(hardware) save_at = Clock::now() + 1s;
        }
        return;
    }
    const bool timeout_only = timeout_edit && !dirty;
    if(timeout_only && !hardware)
    {
        timeout_edit = false;
        return;
    }
    dirty = false;
    lock.unlock();

    // Take a fresh snapshot even at the save deadline. Direct and Screen Off
    // must never commit a previously queued edit or a streaming frame.
    const int active = controller->GetActiveMode();
    const auto frame = arena::ReadFrame(model, *controller, active);
    const bool persistent = active > 0 && active <= arena::Visualizer;
    lock.lock();
    if(owner->stopping || owner->reopen || dirty) return;
    // A profile may reapply the same color after another app changed the device.
    // Reassert the frame before saving, even on an identical profile reload.
    if(profile_loaded) sent.reset();
    const bool edited = profile_loaded || hardware != persistent || previous != frame;
    hardware = persistent;
    previous = frame;
    if(!hardware)
        save_at = Clock::time_point::max();
    else if(edited || timeout_edit)
        save_at = Clock::now() + 1s;
    profile_loaded = timeout_edit = false;
    const bool commit = Clock::now() >= save_at;
    const int timeout = commit ? pending_timeout : -1;
    lock.unlock();

    auto write = [&](const arena::Report& report)
    {
        return hid_send_output_report(handle, report.data(), report.size()) == int(report.size());
    };
    bool ok = true;
    if(!sent || *sent != frame)
    {
        next_write = Clock::now() + 16667us;
        ok = write(frame);
        if(ok)
        {
            if(!sent) owner->api->LogEntry(__FILE__, __LINE__, LL_INFO,
                "[Arena] %s: SET_REPORT accepted (command %02X)", model.name, frame[1]);
            sent = frame;
        }
    }
    if(ok && timeout >= 0) ok = write(arena::Timeout(static_cast<uint8_t>(timeout)));
    lock.lock();
    if(ok && commit)
    {
        // Allow the last successful SET_REPORT to settle before Save.
        if(owner->changed.wait_for(lock, 60ms, [this] {
            return dirty || owner->stopping || owner->reopen || timeout_edit || eq_due != Time::max();
        }))
            return;
        lock.unlock();
        ok = write(arena::Save);
        lock.lock();
        if(ok)
        {
            save_at = Clock::time_point::max();
            if(timeout == pending_timeout) pending_timeout = -1;
            lock.unlock();
            owner->api->LogEntry(__FILE__, __LINE__, LL_INFO, "[Arena] %s: Onboard save accepted (mode %d, timeout index %d)", model.name, active, timeout);
            lock.lock();
        }
    }
    if(!ok)
    {
        lock.unlock();
        const auto* error = hid_error(handle);
        Log(LL_WARNING, "SET_REPORT failed: " +
            QString::fromWCharArray(error ? error : L"short write").toStdString());
        failed = true;
        if(commit && timeout >= 0) save_at = Clock::now() + 1s;
        Close();
        retry = Clock::now() + 3s;
        lock.lock();
    }
    else if(failed)
    {
        lock.unlock();
        Log(LL_INFO, "Output restored");
        failed = false;
        lock.lock();
    }
}

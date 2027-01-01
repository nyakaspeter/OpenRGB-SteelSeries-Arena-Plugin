// SPDX-License-Identifier: GPL-2.0-or-later
#include "Host.h"
#include "Protocol.h"
#include "LogManager.h"
#include <QPluginLoader>
#include <QElapsedTimer>
#include <QFile>
#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QSlider>
#include <QThread>
#include <cstdio>

// Only logging is stubbed within the upstream controller sources.
LogManager::LogManager() = default;
LogManager::~LogManager() = default;
LogManager* LogManager::get() { static LogManager logger; return &logger; }
void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}

#define CHECK(x) do { if(!(x)) qFatal("Failed: %s", #x); } while(false)

template<class F> void Await(F ready)
{
    QElapsedTimer timer;
    timer.start();
    while(!ready())
    {
        CHECK(timer.elapsed() < 6000);
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
}

int main(int argc, char** argv)
{
    if(qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    for(int test : {0, 7, 9})
    {
        const char* name = test ? "TestArena.dll" : "OpenRGBSteelSeriesArena.dll";
        const bool nine = test == 9;
        qputenv("ARENA_MOCK", QByteArray::number(test));
        const char* key = nine ? "OPENRGB_ARENA9_TEST" : "OPENRGB_ARENA7_TEST";
        const char* model = nine ? "SteelSeries Arena 9" : "SteelSeries Arena 7";
        qunsetenv(key);
        QPluginLoader loader(QCoreApplication::applicationDirPath() + "/" + name);
        const auto metadata = loader.metaData()["MetaData"].toObject();
        CHECK(metadata["OpenRGBPluginAPIVersion"].toInt() == 5);
        CHECK(metadata["Id"].toString() == "org.openrgb.plugins.arena");
        auto* plugin = qobject_cast<OpenRGBPluginInterface*>(loader.instance());
        if(!plugin) qFatal("%s", qPrintable(loader.errorString()));
        CHECK(plugin->GetPluginAPIVersion() == 5);
        CHECK(metadata["VersionStr"].toString().toStdString() == plugin->GetPluginInfo().Version);
        CHECK(plugin->GetPluginInfo().Name == "SteelSeries Arena");
        if(name[0] == 'T')
        {
            QFile reports(nine ? "reports9.bin" : "reports7.bin");
            if(reports.exists()) CHECK(reports.remove());
            Host host;
            plugin->Load(&host);
            Await([&] { return host.device != nullptr; });
            auto* c = host.device;
            CHECK(c->GetName() == model);
            CHECK(c->GetLocation() == (nine ? "HID: 1038:1A05 FFC0" : "HID: 1038:1A00 FFC0"));
            CHECK(!c->GetHidden() && c->GetModeName(0) == "Direct");
            CHECK(c->GetZoneCount() == 4 && c->GetLEDCount() == 4);
            for(unsigned int i = 0; i < 4; ++i)
            {
                CHECK(c->GetZoneStartIndex(i) == i && c->GetZoneLEDsCount(i) == 1);
                c->SetColor(i, ToRGBColor((i+1), 2, 3));
            }
            c->SetActiveMode(0);
            c->UpdateLEDs();
            Await([&] { return reports.size() == 64; });
            for(int i = 0; i < 100; ++i) c->UpdateLEDs();
            QThread::msleep(100);
            CHECK(reports.size() == 64);
            c->SetZoneColor(1, 0, ToRGBColor(99, 88, 77));
            c->UpdateZoneLEDs(1); // simulated write failure, then retry
            Await([&] { return reports.size() == 128; });
            c->SetModeBrightness(0, 4);
            c->UpdateMode();
            Await([&] { return reports.size() == 192; });
            c->SetColor(3, ToRGBColor(23, 24, 25));
            c->UpdateSingleLED(3);
            Await([&] { return reports.size() == 256; });
            c->SetActiveMode(1);
            c->UpdateMode();
            Await([&] { return reports.size() == 320; });
            plugin->Unload();
            CHECK(!host.device);
            CHECK(reports.open(QIODevice::ReadOnly));
            auto bytes = reports.readAll();
            if(nine)
            {
                CHECK(bytes[3] == 1 && bytes[12] == 4);
                CHECK(bytes[70] == 99 && bytes[71] == 88 && bytes[72] == 77);
                CHECK(bytes[134] == 40 && bytes[135] == 35 && bytes[136] == 31);
                CHECK(bytes[204] == 9 && bytes[205] == 10 && bytes[206] == 10);
                CHECK(bytes[261] == 0 && bytes[263] == 10);
            }
            else
            {
                CHECK(bytes[2] == 1 && bytes[20] == 4 && bytes[7] == 10);
                CHECK(bytes[72] == 99 && bytes[73] == 88 && bytes[74] == 77);
                CHECK(bytes[135] == 4);
                CHECK(bytes[212] == 23 && bytes[213] == 24 && bytes[214] == 25);
                CHECK(bytes[261] == 0 && bytes[263] == 10);
            }
            plugin->Load(&host);
            plugin->Unload(); // disabled before queued startup
            QCoreApplication::processEvents();
            CHECK(!host.device);
            reports.close();
            CHECK(reports.remove());
            qputenv(key, "RGBW");
            plugin->Load(&host);
            Await([&] { return reports.size() == 64; });
            plugin->Unload();
            CHECK(reports.open(QIODevice::ReadOnly));
            const arena::Colors pattern{{{255,0,0},{0,255,0},{0,0,255},{255,255,255}}};
            const auto expected = nine ? arena::EncodeLive(pattern, 10) : arena::EncodeStatic(pattern, 10);
            CHECK(reports.readAll() == QByteArray(reinterpret_cast<const char*>(expected.data()), 64));
            qunsetenv(key);
            reports.close();
            CHECK(reports.remove());
            plugin->Load(&host);
            plugin->OnProfileAboutToLoad();
            plugin->OnProfileLoad({{model, {{"colors",{1,2}},{"mode",0},{"brightness",10}}}});
            CHECK(plugin->OnProfileSave().empty());
            const nlohmann::json saved = {{"colors",{18060,18060,18060,18060}},{"mode",0},{"brightness",10}};
            plugin->OnProfileLoad({{model, saved}});
            CHECK(plugin->OnProfileSave()[model] == saved);
            Await([&] { return reports.size() == 64; });
            QThread::msleep(1200);
            CHECK(reports.size() == 64); // Direct profile never commits
            CHECK(plugin->OnProfileSave()[model] == saved);
            auto description = RGBController::GetDeviceDescriptionJSON(static_cast<RGBController*>(host.device));
            CHECK(description["colors"] == saved["colors"]);
            CHECK(description["modes"][0]["brightness"] == 10);
            plugin->Unload();
            CHECK(reports.open(QIODevice::ReadOnly));
            const auto orange = reports.readAll();
            for(int i = 0; i < 4; ++i)
            {
                const int offset = nine ? 3 + i * 3 : 2 + i * 6;
                CHECK((unsigned char)orange[offset] == 140 && orange[offset+1] == 70);
                CHECK(orange[offset+2] == 0);
                if(!nine) CHECK(orange[offset+5] == 10);
            }
            QFile record(nine ? "controller9.json" : "controller7.json");
            CHECK(record.open(QIODevice::WriteOnly));
            record.write(QByteArray::fromStdString(description.dump(4)));
            CHECK(description["modes"].size() == 6);
            {
                reports.close();
                CHECK(reports.remove());
                plugin->Load(&host);
                auto orangeProfile = saved;
                orangeProfile["mode"] = arena::Static;
                plugin->OnProfileAboutToLoad();
                plugin->OnProfileLoad({{model, orangeProfile}});
                Await([&] { return reports.size() == 64; });
                c = host.device;
                CHECK(c->GetModeCount() == 6 && c->GetModeName(2) == "Static");
                CHECK(plugin->OnProfileSave()[model] == orangeProfile);
                const auto fixed = arena::EncodeStatic({{{140,70,0},{140,70,0},{140,70,0},{140,70,0}}},10);
                const auto pair = QByteArray(reinterpret_cast<const char*>(fixed.data()),64)
                                + QByteArray::fromHex("0609") + QByteArray(62, 0);
                auto read = [&] {
                    QFile file(reports.fileName());
                    CHECK(file.open(QIODevice::ReadOnly));
                    return file.readAll();
                };
                Await([&] { return reports.size() == 128; });
                CHECK(read() == pair); // hardware startup profile
                plugin->OnProfileAboutToLoad();
                plugin->OnProfileLoad({{model, orangeProfile}});
                Await([&] { return reports.size() == 256; });
                CHECK(read() == pair + pair); // identical profile reload

                c->SetActiveMode(arena::Breathe);
                c->SetModeSpeed(arena::Breathe, 2);
                c->SetModeBrightness(arena::Breathe, 6);
                c->UpdateMode();
                Await([&] { return reports.size() > 256; });
                c->SetModeSpeed(arena::Breathe, 5);
                c->UpdateMode();
                QThread::msleep(1300);
                auto output = read();
                CHECK(output.right(64) == QByteArray::fromHex("0609") + QByteArray(62, 0));
                CHECK(output.right(128).mid(5,3) == QByteArray::fromHex("021106"));
                int saves = 0;
                for(int pos = 1; pos < output.size(); pos += 64) saves += output[pos] == 9;
                CHECK(saves == 3); // two profiles, one debounced hardware edit

                // OpenRGB's slider reapplies the active mode on each edit.
                constexpr int delays[] = {30,27,24,20,17,14,11,7,4,1};
                for(auto mode : {arena::Breathe, arena::ColorShift})
                {
                    for(int speed = 1; speed <= 10; ++speed)
                    {
                        c->SetModeSpeed(mode, speed);
                        c->SetActiveMode(mode);
                        if(mode == arena::Breathe) c->UpdateLEDs();
                        Await([&] { return reports.size() == output.size() + 64; });
                        output = read();
                        for(int offset : {6,12,18,24})
                            CHECK(output.right(64)[offset] == delays[speed-1]);
                    }
                }
                plugin->OnProfileAboutToLoad();
                c->SetCustomMode();
                c->SetAllColors(0);
                c->UpdateLEDs();
                QThread::msleep(1200);
                CHECK(c->GetActiveMode() == 0);
                output = read();
                if(nine) CHECK(output.right(64).mid(3) == QByteArray(61, 0));
                else CHECK(output.right(64).mid(2,6) == QByteArray::fromHex("000000011e00"));
                auto* page = plugin->GetWidget();
                auto* combo = page->findChildren<QComboBox*>("timeout").at(nine ? 1 : 0);
                CHECK(combo && combo->count() == 8 && combo->currentIndex() == -1);
                CHECK(combo->placeholderText() == "Unchanged");
                CHECK(!combo->isHidden());
                auto* save = combo->parentWidget()->findChild<QPushButton*>();
                CHECK(save && !save->isEnabled());
                combo->setCurrentIndex(4);
                combo->activated(4);
                CHECK(save->isEnabled());
                save->click();
                CHECK(!save->isEnabled());
                QThread::msleep(1200);
                CHECK(read() == output); // no save while Direct is active
                auto* presets = page->findChildren<QComboBox*>("presets").at(nine ? 1 : 0);
                const auto bands = presets->parentWidget()->findChildren<QSlider*>();
                CHECK(presets->currentIndex() == -1 && presets->count() == 6);
                CHECK(bands.size() == 10 && !bands[0]->isEnabled());
                for(int index = 0; index < 5; ++index)
                {
                    presets->setCurrentIndex(index);
                    presets->activated(index);
                    for(int i = 0; i < 10; ++i)
                        CHECK(!bands[i]->isEnabled() && bands[i]->value() == arena::PresetCurves[index][i]);
                    QThread::msleep(100);
                    CHECK(read() == output && save->isEnabled());
                    save->click();
                    Await([&] { return reports.size() == output.size() + 64; });
                    output = read();
                    CHECK(output.right(64)[1] == 0x2E && output.right(64)[2] == index);
                }
                presets->setCurrentIndex(5);
                presets->activated(5);
                CHECK(bands[0]->isEnabled());
                save->click();
                Await([&] { return reports.size() == output.size() + 128; });
                output = read();
                CHECK(output.right(128)[2] == 5 && output.right(64)[1] == 0x33);
                bands[0]->setValue(-20);
                bands[9]->setValue(3);
                QThread::msleep(1200);
                CHECK(read() == output);
                save->click();
                Await([&] { return reports.size() == output.size() + 128; });
                output = read();
                CHECK(output.right(64)[1] == 0x33 && output.right(64)[2] == 0 && output.right(64)[11] == 23);
                c->SetActiveMode(arena::Visualizer);
                Await([&] { return reports.size() >= output.size() + 192; });
                output = read();
                CHECK(output.right(192)[5] == 4);
                CHECK(output.right(128).left(3) == QByteArray::fromHex("068f04"));
                CHECK(output.right(64)[1] == 9);
                presets->setCurrentIndex(0);
                presets->activated(0);
                combo->setCurrentIndex(2);
                combo->activated(2);
                QThread::msleep(1200);
                CHECK(read() == output);
                save->click();
                Await([&] { return reports.size() == output.size() + 192; });
                output = read();
                CHECK(output.right(192)[1] == 0x2E && output.right(192)[2] == 0);
                CHECK(output.right(128).left(3) == QByteArray::fromHex("068f02"));
                CHECK(output.right(64)[1] == 9);
                presets->activated(0);
                save->click();
                Await([&] { return reports.size() == output.size() + 128; });
                output = read();
                CHECK(output.right(128)[1] == 0x2E && output.right(128)[2] == 0 && output.right(64)[1] == 9);
                CHECK(!bands[9]->isEnabled());
                delete page;
                page = plugin->GetWidget();
                CHECK(page->findChildren<QComboBox*>("timeout").at(nine ? 1 : 0)->currentIndex() == -1);
                delete page;
                plugin->OnProfileAboutToLoad();
                for(int i = 0; i < 4; ++i) c->SetColor(i, 18060);
                c->SetActiveMode(arena::Static);
                plugin->OnProfileLoad({{model, orangeProfile}});
                QThread::msleep(1300);
                CHECK(read().right(128) == pair);
                CHECK(plugin->OnProfileSave()[model] == orangeProfile);
                plugin->Unload();
            }
        }
        if(nine)
        {
            qputenv("ARENA_MOCK", "79");
            Host host;
            QFile seven("reports7.bin"), other("reports9.bin");
            CHECK(seven.remove() && other.remove());
            plugin->Load(&host);
            Await([&] { return host.device && host.second; });
            CHECK(host.device->GetName() == "SteelSeries Arena 7");
            CHECK(host.second->GetName() == "SteelSeries Arena 9");
            host.device->SetAllColors(18060);
            host.device->SetActiveMode(arena::Direct);
            host.second->SetActiveMode(arena::ColorShift);
            Await([&] { return seven.size() == 64 && other.size() == 128; });
            auto states = plugin->OnProfileSave();
            CHECK(states["SteelSeries Arena 7"]["mode"] == 0);
            CHECK(states["SteelSeries Arena 9"]["mode"] == 4);
            CHECK(states["SteelSeries Arena 7"]["colors"][0] == 18060);
            CHECK(other.open(QIODevice::ReadOnly));
            auto bytes = other.readAll();
            CHECK(bytes[5] == 3 && bytes[65] == 9);
            plugin->Unload();
            CHECK(!host.device && !host.second);
        }
        CHECK(loader.unload());
        std::printf("%s passed\n", name);
    }
    std::puts("Plugin loading and virtual controller tests passed");
}

// SPDX-License-Identifier: GPL-2.0-or-later
#include <hidapi.h>
#include <QByteArray>
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct hid_device_ { const char* file; int attempts; };
static hid_device seven{"reports7.bin", 0}, nine{"reports9.bin", 0};

int hid_init() { return 0; }
int hid_exit() { return 0; }
hid_device_info* hid_enumerate(unsigned short vid, unsigned short pid)
{
    if(vid != 0x1038 || (pid != 0x1A00 && pid != 0x1A05)) std::abort();
    if(!qgetenv("ARENA_MOCK").contains(pid == 0x1A00 ? '7' : '9')) return nullptr;
    static hid_device_info devices[4]{};
    static char audio[] = "other", lights7[] = "lights7", lights9[] = "lights9";
    for(int i = 0; i < 4; ++i)
    {
        devices[i].vendor_id = vid;
        devices[i].product_id = pid;
        devices[i].path = i == 3 ? (pid == 0x1A00 ? lights7 : lights9) : audio;
        devices[i].bus_type = HID_API_BUS_USB;
        devices[i].usage_page = 0xFFC0;
        devices[i].interface_number = 4;
        if(i < 3) devices[i].next = &devices[i+1];
    }
    devices[0].usage_page = 0x0C;
    devices[1].product_id = pid == 0x1A00 ? 0x1A05 : 0x1A00;
    devices[2].bus_type = HID_API_BUS_BLUETOOTH;
    if(pid == 0x1A05)
    {
        devices[2].bus_type = HID_API_BUS_USB;
        devices[2].interface_number = 3;
    }
    return devices;
}
void hid_free_enumeration(hid_device_info*) {}
hid_device* hid_open_path(const char* path)
{
    if(!std::strcmp(path, "lights7")) return &seven;
    if(!std::strcmp(path, "lights9")) return &nine;
    std::abort();
}
void hid_close(hid_device*) {}
const wchar_t* hid_error(hid_device*) { return L"simulated disconnect"; }
int hid_send_output_report(hid_device* handle, const unsigned char* data, size_t length)
{
    if(length != 64) std::abort();
    if(++handle->attempts == 2) return -1;
    auto* out = std::fopen(handle->file, "ab");
    if(!out) std::abort();
    std::fwrite(data, 1, length, out);
    std::fclose(out);
    return int(length);
}

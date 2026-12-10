#pragma once

#include <windows.h>
#include <initguid.h>
#include <usbiodef.h>
#include <Cfgmgr32.h>
#include <string>
#include <fstream>
#include <ctime>
#include <iomanip>
#include <iostream>

struct UsbDevice {
    std::wstring path;
    std::wstring vendorId;
    std::wstring productId;
    std::wstring uniqueId;
};

class DeviceMonitoring {
public:
    DeviceMonitoring() = default;
    ~DeviceMonitoring();

    bool StartMonitoring();
    void StopMonitoring();

private:
    HCMNOTIFICATION notificationHandle = nullptr;

    static DWORD CALLBACK OnNotification(
        HCMNOTIFICATION,
        PVOID,
        CM_NOTIFY_ACTION,
        PCM_NOTIFY_EVENT_DATA,
        DWORD);

    static void LogEventToFile(const UsbDevice& device, bool connected);

    static UsbDevice ParsePath(const std::wstring& path);

    HCMNOTIFICATION notification_ = nullptr;
};

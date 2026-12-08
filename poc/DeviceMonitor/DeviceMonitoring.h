#ifndef ENVCHECKER_DEVICEMONITOR_H
#define ENVCHECKER_DEVICEMONITOR_H

#include <Windows.h>
#include <Cfgmgr32.h>
#include <Usbiodef.h>

class DeviceMonitoring {
public:
    DeviceMonitoring();
    void StartMonitoring();

    void StopMonitoring();

private:
    HCMNOTIFICATION notificationHandle = nullptr;

    static DWORD CALLBACK OnDeviceChanged(
        HCMNOTIFICATION notification,
        PVOID context,
        CM_NOTIFY_ACTION action,
        PCM_NOTIFY_EVENT_DATA eventData,
        DWORD eventDataSize);
};


#endif //ENVCHECKER_DEVICEMONITOR_H

#include "DeviceMonitoring.h"

#include <filesystem>


DeviceMonitoring::~DeviceMonitoring() {
    StopMonitoring();
}


bool DeviceMonitoring::StartMonitoring() {
    if (notification_) return true; // déjà abonné

    CM_NOTIFY_FILTER filter = {};
    filter.cbSize = sizeof(filter);
    filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
    filter.u.DeviceInterface.ClassGuid = GUID_DEVINTERFACE_USB_DEVICE;

    return CM_Register_Notification(&filter, this, OnNotification, &notification_) == CR_SUCCESS;
}

void DeviceMonitoring::StopMonitoring() {
    if (!notification_) return;
    CM_Unregister_Notification(notification_);
    notification_ = nullptr;
}

DWORD CALLBACK DeviceMonitoring::OnNotification(HCMNOTIFICATION, PVOID context, CM_NOTIFY_ACTION action,
                                                PCM_NOTIFY_EVENT_DATA data, DWORD) {
    const bool connected = action == CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL;
    if (!connected && action != CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL) return ERROR_SUCCESS;

    LogEventToFile(ParsePath(data->u.DeviceInterface.SymbolicLink), connected);
    return ERROR_SUCCESS;
}

void DeviceMonitoring::LogEventToFile(const UsbDevice &device, bool connected) {
    std::cout << "Event connected: " << (connected ? "Connected" : "Disconnected") <<std::endl;

    const std::time_t now = std::time(nullptr);
    std::tm local = {};
    localtime_s(&local, &now);

    std::wofstream logFile("reports/device_events.log", std::ios::app);
    if (!logFile.is_open()) {
        std::cerr << "Log file not opened" << std::endl;
        return;
    }
    logFile << std::put_time(&local, L"%Y-%m-%d %H:%M:%S")
            << L" | VID: " << device.vendorId
            << L" | PID: " << device.productId
            << L" | UID: " << device.uniqueId
            << L" | Type: " << (connected ? L"Connected" : L"Disconnected")
            << std::endl;
    logFile.close();
}

UsbDevice DeviceMonitoring::ParsePath(const std::wstring &path) {
    std::wstring upper = path;
    for (auto &c: upper) c = towupper(c);

    auto valueAfter = [&upper](const std::wstring &tag) -> std::wstring {
        const size_t pos = upper.find(tag);
        return pos == std::wstring::npos ? L"" : upper.substr(pos + tag.size(), 4);
    };

    UsbDevice device;
    device.path = path;
    device.vendorId = valueAfter(L"VID_");
    device.productId = valueAfter(L"PID_");

    const size_t first = upper.find(L'#');
    const size_t second = first == std::wstring::npos ? first : upper.find(L'#', first + 1);
    const size_t third = second == std::wstring::npos ? second : upper.find(L'#', second + 1);
    if (third != std::wstring::npos) {
        device.uniqueId = upper.substr(second + 1, third - second - 1);
    }

    return device;
}

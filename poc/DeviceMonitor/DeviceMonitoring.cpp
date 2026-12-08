#include "DeviceMonitoring.h"

#include <iostream>


DeviceMonitoring::DeviceMonitoring() = default;

void DeviceMonitoring::StartMonitoring() {
    CM_NOTIFY_FILTER filter{};

    filter.cbSize = sizeof(filter);
    filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
    filter.u.DeviceInterface.ClassGuid = GUID_DEVINTERFACE_USB_DEVICE;

    CONFIGRET result = CM_Register_Notification(
            &filter,
            this,
            OnDeviceChanged,
            &notificationHandle
        );

    //If result succed print succes
    if (result == CR_SUCCESS) {
        std::cout << "Successfully registered!" << std::endl;
    } else {
        std::cout << "Failed to register! error: " << result << std::endl;
    }
}

void DeviceMonitoring::StopMonitoring() {
    if (notificationHandle != nullptr) {
        CM_Unregister_Notification(notificationHandle);
        notificationHandle = nullptr;
    }
}

DWORD DeviceMonitoring::OnDeviceChanged(HCMNOTIFICATION notification, PVOID context, CM_NOTIFY_ACTION action,
                                       PCM_NOTIFY_EVENT_DATA eventData, DWORD eventDataSize) {
    switch (action) {
        case CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL:
            std::cout << "Type : Connexion" << std::endl;
            break;

        case CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL:
            std::cout << "Type : Deconnexion" << std::endl;
            break;

        case CM_NOTIFY_ACTION_DEVICEINSTANCESTARTED:
            std::cout << "Type : Peripherique demarre" << std::endl;
            break;

        case CM_NOTIFY_ACTION_DEVICEINSTANCEREMOVED:
            std::cout << "Type : Peripherique retire" << std::endl;
            break;

        default:
            std::cout << "Type : Autre evenement" << std::endl;
            break;
    }
    return ERROR_SUCCESS;
}
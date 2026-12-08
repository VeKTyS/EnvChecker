#include <iostream>

#include "poc/DeviceMonitor/DeviceMonitoring.h"

int main() {
    DeviceMonitoring deviceMonitoring;
    deviceMonitoring.StartMonitoring();

    std::cout << "Surveillance des peripheriques activee." << std::endl;
    std::cout << "Appuyez sur Entree pour arreter..." << std::endl;

    std::cin.get();


    deviceMonitoring.StopMonitoring();

    return 0;
}

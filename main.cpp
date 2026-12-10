#include <iostream>

#include "poc/DeviceMonitor/DeviceMonitoring.h"
int main() {
    DeviceMonitoring monitoring;

    if (!monitoring.StartMonitoring()) {
        std::cerr << "Impossible de demarrer la surveillance" << std::endl;
        return 1;
    }

    std::cout << "Surveillance active (Entree pour quitter)" << std::endl;
    std::cin.get();   // attend que tu appuies sur Entrée

    monitoring.StopMonitoring();
    return 0;
}
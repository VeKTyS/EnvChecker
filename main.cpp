#include <iostream>

#include "poc/audit/EnvAudit.h"
#include "poc/DeviceMonitor/DeviceMonitoring.h"
#include "poc/WindowsReactions/SessionLocker.h"

int DemoDeviceMonitoring() {
    DeviceMonitoring monitoring;

    if (!monitoring.StartMonitoring()) {
        std::cerr << "Impossible de demarrer la surveillance" << std::endl;
        return 1;
    }

    std::cout << "Surveillance active (Entree pour quitter)" << std::endl;

    std::cin.ignore();
    std::cin.get();

    monitoring.StopMonitoring();
    return 0;
}

int DemoEnvAudit() {
    return envchecker::audit::runAuditCommand();
}

int DemoSessionLocker() {
    return SessionLocker::LockSession();
}

int main() {
    int choice = 0;

    while (true) {
        std::cout << "\n===== DEMO =====" << std::endl;
        std::cout << "1. DeviceMonitoring" << std::endl;
        std::cout << "2. DemoEnvAudit" << std::endl;
        std::cout << "3. Fonctionnalite 3" << std::endl;
        std::cout << "Votre choix : ";

        std::cin >> choice;

        switch (choice) {
            case 1:
                DemoDeviceMonitoring();
                break;

            case 2:
                DemoEnvAudit();
                break;

            case 3:
                DemoSessionLocker();
                break;

            default:
                std::cout << "Fermeture du programme." << std::endl;
                return 0;
        }
    }
}

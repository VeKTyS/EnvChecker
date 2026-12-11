#include "./SessionLocker.h"
#include <iostream>
#include <string>
#include <windows.h>

int SessionLocker::LockSession()
{
    std::string confirmation;

    std::cout << "Attention : cette action va verrouiller "
                 "votre session Windows.\n";

    std::cout << "Voulez-vous continuer ? (oui/non) : ";
    std::cin >> confirmation;

    if (confirmation != "oui")
    {
        std::cout << "Operation annulee.\n";
        return 0;
    }

    std::cout << "Verrouillage de la session...\n";

    if (LockWorkStation())
    {
        std::cout << "Demande de verrouillage envoyee.\n";
    }
    else
    {
        std::cerr << "Erreur lors du verrouillage : "
                  << GetLastError() << '\n';
        return 1;
    }

    return 0;
}
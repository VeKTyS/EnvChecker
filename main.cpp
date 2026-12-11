#include <iostream>
#include "poc/WindowsReactions/SessionLocker.h"

int main() {
    std::cout << "Hello world!";

    SessionLocker::LockSession_CLI();
    return 0;
}

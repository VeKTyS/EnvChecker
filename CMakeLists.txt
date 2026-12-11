cmake_minimum_required(VERSION 4.4)
project(EnvChecker)

set(CMAKE_CXX_STANDARD 20)

add_executable(EnvChecker main.cpp
        poc/DeviceMonitor/DeviceMonitoring.cpp
        poc/DeviceMonitor/DeviceMonitoring.h
        poc/WindowsReactions/SessionLocker.cpp
        poc/WindowsReactions/SessionLocker.h
        poc/audit/EnvAudit.cpp
        poc/audit/EnvAudit.h
        poc/audit/tests/EnvAuditTests.cpp
)

target_compile_definitions(EnvChecker PRIVATE
        _WIN32_WINNT=0x0A00
        WINVER=0x0A00
)

target_link_libraries(EnvChecker PRIVATE
        Cfgmgr32
        SetupAPI
        wbemuuid)
cmake_minimum_required(VERSION 4.4)
project(EnvChecker)

set(CMAKE_CXX_STANDARD 20)

add_executable(EnvChecker main.cpp
        poc/WindowsReactions/SessionLocker.cpp
        poc/WindowsReactions/SessionLocker.h)

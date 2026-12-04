cmake_minimum_required(VERSION 3.16)
project(PhoneBook LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(phonebook_core
    src/core/phonebook.cpp
    src/core/text.cpp
    src/core/validator.cpp)
target_include_directories(phonebook_core PUBLIC src)

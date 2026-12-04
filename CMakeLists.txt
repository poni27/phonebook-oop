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

add_library(phonebook_file src/storage/file_store.cpp)
target_link_libraries(phonebook_file PUBLIC phonebook_core)

add_executable(phonebook-console src/console/main.cpp src/console/menu.cpp)
target_link_libraries(phonebook-console PRIVATE phonebook_file)

include(CTest)
if(BUILD_TESTING)
    add_executable(phonebook-tests tests/phonebook_tests.cpp src/console/menu.cpp)
    target_link_libraries(phonebook-tests PRIVATE phonebook_file)
    foreach(group validation storage queries console)
        add_test(NAME phonebook-${group} COMMAND phonebook-tests ${group})
    endforeach()
endif()

cmake_minimum_required(VERSION 3.16)

project(long-sum LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/O2)
else()
    add_compile_options(-O3 -march=native)
endif()

add_executable(long-sum main.cpp CMakeLists.txt shiftmatrixmultiplier.h shiftmatrixmultiplier.cpp)

include(GNUInstallDirs)
install(TARGETS long-sum
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
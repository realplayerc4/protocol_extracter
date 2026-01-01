cmake_minimum_required(VERSION 3.0.0)
project(nlink_protocol VERSION 0.1.0)

include(CTest)
enable_testing()

add_executable(nlink_protocol
    example.cpp
    nprotocol_base.cpp
    nprotocol_extracter.cpp
)

# Serial port example executable
add_executable(CH343ANCHOR
    serial_example.cpp
    serial_helper.cpp
    nprotocol_base.cpp
    nprotocol_extracter.cpp
)

target_link_libraries(CH343ANCHOR pthread)
install(TARGETS nlink_protocol CH343ANCHOR
        RUNTIME DESTINATION bin)
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)

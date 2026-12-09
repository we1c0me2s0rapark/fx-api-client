cmake_minimum_required(VERSION 3.16)

project(FxApiClient
    VERSION 1.0
    DESCRIPTION "Standalone C++ FX API Client"
    LANGUAGES CXX
)

# C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find dependencies
find_package(CURL REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

# Executable
add_executable(fx_api_client
    src/main.cpp
)

# Header directory
target_include_directories(fx_api_client
    PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)

# Link libraries
target_link_libraries(fx_api_client
    PRIVATE
    CURL::libcurl
    nlohmann_json::nlohmann_json
)

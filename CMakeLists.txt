cmake_minimum_required(VERSION 3.10)
project(ZeusSpark)

set(CMAKE_CXX_STANDARD 17)

# Find Packages
find_package(OpenCV REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(SDL2 REQUIRED)
find_package(SDL2_image REQUIRED)
find_package(SDL2_ttf REQUIRED)

# Executable
add_executable(zeus_spark 
    src/main.cpp 
    src/vision_nerve.cpp 
    src/motor_cortex.cpp
)

# Include Directories
target_include_directories(zeus_spark PRIVATE src)
target_include_directories(zeus_spark PRIVATE 
    ${OpenCV_INCLUDE_DIRS} 
    ${OPENSSL_INCLUDE_DIR}
    ${SDL2_INCLUDE_DIRS}
)

# Link Libraries
target_link_libraries(zeus_spark PRIVATE 
    ${OpenCV_LIBS} 
    OpenSSL::SSL 
    OpenSSL::Crypto
    Threads::Threads
    nlohmann_json::nlohmann_json
    SDL2::SDL2
    SDL2::SDL2main
    SDL2_image::SDL2_image
    SDL2_ttf::SDL2_ttf
)

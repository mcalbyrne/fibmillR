cmake_minimum_required(VERSION 3.16)
project(FibmillR VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/dist/bin)

# Add GUI subdirectory
add_subdirectory(gui)

# Python environment setup
set(PYTHON_VENV_DIR ${CMAKE_BINARY_DIR}/dist/fibmillr_env)

# Create Python virtual environment and install package
add_custom_target(python_env ALL
    COMMAND ${CMAKE_COMMAND} -E echo "Setting up Python environment..."
    COMMAND python3 -m venv ${PYTHON_VENV_DIR}
    COMMAND ${PYTHON_VENV_DIR}/bin/pip install --upgrade pip
    COMMAND ${PYTHON_VENV_DIR}/bin/pip install -e ${CMAKE_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Creating Python virtual environment and installing fibmillR"
)

# Configure launcher script
configure_file(
    ${CMAKE_SOURCE_DIR}/FibmillR_Launcher.sh.in
    ${CMAKE_BINARY_DIR}/dist/FibmillR_Launcher.sh
    @ONLY
)

# Make launcher executable
add_custom_command(TARGET python_env POST_BUILD
    COMMAND chmod +x ${CMAKE_BINARY_DIR}/dist/FibmillR_Launcher.sh
    COMMENT "Making launcher script executable"
)

# Installation
install(TARGETS FibmillR-GUI DESTINATION bin)
install(DIRECTORY ${PYTHON_VENV_DIR} DESTINATION .)
install(FILES ${CMAKE_BINARY_DIR}/dist/FibmillR_Launcher.sh
    DESTINATION .
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE
                GROUP_READ GROUP_EXECUTE
                WORLD_READ WORLD_EXECUTE)

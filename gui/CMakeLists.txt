# GUI CMakeLists.txt

set(GUI_SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/ImageViewer.cpp
    src/JobController.cpp
    src/WizardController.cpp
)

set(GUI_HEADERS
    include/MainWindow.h
    include/ImageViewer.h
    include/JobController.h
    include/WizardController.h
)

set(GUI_RESOURCES
    resources/resources.qrc
)

# Create executable
add_executable(FibmillR-GUI
    ${GUI_SOURCES}
    ${GUI_HEADERS}
    ${GUI_RESOURCES}
)

# Include directories
target_include_directories(FibmillR-GUI PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Link Qt libraries
target_link_libraries(FibmillR-GUI PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
)

# macOS specific settings
if(APPLE)
    set_target_properties(FibmillR-GUI PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER com.fibmillr.gui
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    )
endif()

cmake_minimum_required(VERSION 3.24)
project(RaindropWallpaper VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Qt6 6.9 REQUIRED COMPONENTS Quick)
find_package(OpenGL REQUIRED COMPONENTS OpenGL EGL)
find_program(NODE_EXECUTABLE node REQUIRED)

set(stage "${CMAKE_BINARY_DIR}/com.raindropfx.wallpaper")
add_custom_target(wallpaper_package ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/package" "${stage}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${stage}/LICENSE"
    VERBATIM)

file(GLOB upstream_simulation CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/upstream/src/*.ts")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/simulation.js"
    COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-simulation.mjs" "${CMAKE_BINARY_DIR}/simulation.js"
    DEPENDS tools/build-simulation.mjs tools/simulation-adapter.js ${upstream_simulation}
    VERBATIM)
set_source_files_properties("${CMAKE_BINARY_DIR}/simulation.js" PROPERTIES GENERATED TRUE)

add_library(rainengine STATIC native/engine.cpp)
target_link_libraries(rainengine PUBLIC Qt6::Quick OpenGL::OpenGL)
file(GLOB shaders CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/upstream/src/shader/*.glsl")
qt_add_resources(rainengine upstream PREFIX "/rain" BASE upstream FILES
    ${shaders} upstream/assets/img/raindrop.png)
qt_add_resources(rainengine simulation PREFIX "/rain" BASE "${CMAKE_BINARY_DIR}" FILES
    "${CMAKE_BINARY_DIR}/simulation.js")

add_library(rainplugin MODULE native/plugin.cpp)
target_link_libraries(rainplugin PRIVATE rainengine)
set_target_properties(rainplugin PROPERTIES CXX_VISIBILITY_PRESET hidden LIBRARY_OUTPUT_DIRECTORY "${stage}/contents/ui/Native")
add_dependencies(rainplugin wallpaper_package)

include(CTest)
if(BUILD_TESTING)
    add_executable(render_test tests/render.cpp)
    target_include_directories(render_test PRIVATE native)
    target_link_libraries(render_test PRIVATE rainengine OpenGL::EGL)
    add_test(NAME render COMMAND render_test "${CMAKE_BINARY_DIR}")
    set_tests_properties(render PROPERTIES ENVIRONMENT "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1;QT_QPA_PLATFORM=offscreen")
    add_executable(qml_test tests/qml.cpp)
    target_link_libraries(qml_test PRIVATE Qt6::Quick)
    add_dependencies(qml_test rainplugin)
    add_test(NAME qml COMMAND qml_test "${stage}")
    set_tests_properties(qml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()

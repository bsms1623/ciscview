cmake_minimum_required(VERSION 3.16)

project(ciscview LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate Qt meta-object code, UI headers, and embedded resources.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find Qt and the numerical and NIfTI libraries used by the application.
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Charts)
find_package(GSL REQUIRED)

#zlib caused issues in the past with picking the dynamic lib so be specific here
set(ZLIB_INCLUDE_DIR "/toolchain/install-qt6.8/include")
set(ZLIB_LIBRARY "/toolchain/install-qt6.8/lib/libzs.a")
find_package(ZLIB REQUIRED)

find_path(NIFTI_INCLUDE_DIR nifti1_io.h PATH_SUFFIXES nifti)
find_library(NIFTIIO_LIBRARY NAMES niftiio)
find_library(NIFTICDF_LIBRARY NAMES nifticdf)
find_library(ZNZ_LIBRARY NAMES znz)
if(NOT NIFTI_INCLUDE_DIR OR NOT NIFTIIO_LIBRARY OR NOT NIFTICDF_LIBRARY OR NOT ZNZ_LIBRARY)
    message(FATAL_ERROR "NIfTI development files (headers, niftiio, nifticdf, and znz) are required")
endif()

# Use the nearest Git tag/commit as the app version, or label source archives.
execute_process(
    COMMAND git describe --tags --always
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE CISCVIEW_GIT_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE GIT_DESCRIBE_RESULT
)
if(NOT GIT_DESCRIBE_RESULT EQUAL 0)
    set(CISCVIEW_GIT_VERSION "source archive")
endif()

# Build the application from C++ sources, Designer forms, and Qt resources.
add_executable(ciscview
    OrthogonalViews.cpp
    clickablegraphicsscene.cpp
    configdialog.cpp
    fft3d.cpp
    main.cpp
    mainwindow.cpp
    mwdata.cpp
    niftiimage.cpp
    pluginmanager.cpp
    processmanager.cpp
    sharedmemorymanager.cpp
    showtext.cpp
    smoothing.cpp
    spectrumview.cpp
    OrthogonalViews.h
    clickablegraphicsscene.h
    configdialog.h
    mainwindow.h
    mwdata.h
    niftiimage.h
    pluginmanager.h
    processmanager.h
    sharedmemorymanager.h
    showtext.h
    spectrumview.h
    configdialog.ui
    mainwindow.ui
    showtext.ui
    spectrumview.ui
    resources.qrc
)

# Expose the version to the About dialog and link required libraries.
target_include_directories(ciscview PRIVATE ${NIFTI_INCLUDE_DIR})
target_compile_definitions(ciscview PRIVATE APP_VERSION=\"${CISCVIEW_GIT_VERSION}\")
target_link_libraries(ciscview PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Charts
    GSL::gsl
    GSL::gslcblas
    ${NIFTIIO_LIBRARY}
    ${NIFTICDF_LIBRARY}
    ${ZNZ_LIBRARY}
    ZLIB::ZLIB
)

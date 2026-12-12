cmake_minimum_required(VERSION 3.21)
project(MicAnalyzer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)  # Clementine's analyzers use <numbers>
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Multimedia)
qt_standard_project_setup()

set(ANALYZERS
  src/analyzers/analyzerbase.cpp      src/analyzers/analyzerbase.h
  src/analyzers/analyzercontainer.cpp src/analyzers/analyzercontainer.h
  src/analyzers/baranalyzer.cpp       src/analyzers/baranalyzer.h
  src/analyzers/blockanalyzer.cpp     src/analyzers/blockanalyzer.h
  src/analyzers/boomanalyzer.cpp      src/analyzers/boomanalyzer.h
  src/analyzers/fht.cpp               src/analyzers/fht.h
  src/analyzers/rainbowanalyzer.cpp   src/analyzers/rainbowanalyzer.h
  src/analyzers/sonogram.cpp          src/analyzers/sonogram.h
  src/analyzers/turbine.cpp           src/analyzers/turbine.h
)

# Amarok 1.4's OpenGL analyzers, ported to QPainter.
set(AMAROK_GL
  src/amarok/glport.cpp      src/amarok/glport.h
  src/amarok/glbase.cpp      src/amarok/glbase.h
  src/amarok/glanalyzer.cpp  src/amarok/glanalyzer.h
  src/amarok/glanalyzer2.cpp src/amarok/glanalyzer2.h
  src/amarok/glanalyzer3.cpp src/amarok/glanalyzer3.h
)

qt_add_executable(mic-analyzer MACOSX_BUNDLE
  src/main.cpp
  src/mainwindow.cpp src/mainwindow.h
  src/themes.cpp     src/themes.h
  src/micengine.cpp  src/micengine.h
  src/levelmeter.cpp src/levelmeter.h
  src/touchbaranalyzer.cpp src/touchbaranalyzer.h
  src/zoomview.cpp src/zoomview.h
  ${ANALYZERS}
  ${AMAROK_GL}
  src/strawberry/waverubberanalyzer.cpp src/strawberry/waverubberanalyzer.h
)

# The Rainbow analyzers load ":/nyancat.png" and ":/rainbowdash.png".
qt_add_resources(mic-analyzer "clementine_data"
  PREFIX "/"
  BASE data
  FILES data/nyancat.png data/rainbowdash.png
)

# Window icon on Linux and Windows (macOS takes the bundle's .icns).
qt_add_resources(mic-analyzer "app_icon"
  PREFIX "/"
  BASE icons
  FILES icons/mic-analyzer-256.png icons/mic-analyzer-32.png
)

# Their textures, from Amarok 1.4.10 src/data, as ":/amarok/<name>.png".
qt_add_resources(mic-analyzer "amarok_data"
  PREFIX "/amarok"
  BASE data/amarok
  FILES data/amarok/dot.png data/amarok/wirl1.png data/amarok/wirl2.png
        data/amarok/wirl1-hd.png data/amarok/wirl2-hd.png
        data/amarok/wirl1-redrawn.png data/amarok/wirl2-redrawn.png
        data/amarok/ball.png data/amarok/grid.png
)

target_include_directories(mic-analyzer PRIVATE src src/shim src/analyzers)
target_compile_definitions(mic-analyzer PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(mic-analyzer PRIVATE Qt6::Widgets Qt6::Multimedia)

if(APPLE)
  # System audio via Core Audio process taps (used on macOS 14.2+).
  enable_language(OBJCXX)
  # The Touch Bar mirror (mactouchbar.mm).
  target_sources(mic-analyzer PRIVATE src/macsystemaudio.mm src/macsystemaudio.h
                                      src/mactouchbar.mm src/mactouchbar.h)
  set_source_files_properties(src/macsystemaudio.mm src/mactouchbar.mm
                              PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(mic-analyzer PRIVATE "-framework CoreAudio" "-framework Foundation"
                                             "-framework AppKit" "-framework QuartzCore")
  # The app icon: iconutil turns the iconset (drawn by tools/make-icon.py)
  # into an .icns inside the bundle's Resources.
  set(ICNS "${CMAKE_BINARY_DIR}/MicAnalyzer.icns")
  file(GLOB ICONSET_PNGS "${CMAKE_SOURCE_DIR}/icons/MicAnalyzer.iconset/*.png")
  add_custom_command(OUTPUT "${ICNS}"
    COMMAND iconutil -c icns -o "${ICNS}" "${CMAKE_SOURCE_DIR}/icons/MicAnalyzer.iconset"
    DEPENDS ${ICONSET_PNGS}
    COMMENT "Building MicAnalyzer.icns")
  target_sources(mic-analyzer PRIVATE "${ICNS}")
  set_source_files_properties("${ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(mic-analyzer PROPERTIES
    MACOSX_BUNDLE_ICON_FILE "MicAnalyzer"
    OUTPUT_NAME "Mic Analyzer"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/macos/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.jay-to-the-dee.micanalyzer"
    MACOSX_BUNDLE_BUNDLE_NAME "Mic Analyzer"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  )
endif()

install(TARGETS mic-analyzer BUNDLE DESTINATION . RUNTIME DESTINATION bin)

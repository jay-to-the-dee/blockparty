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

qt_add_executable(mic-analyzer MACOSX_BUNDLE
  src/main.cpp
  src/mainwindow.cpp src/mainwindow.h
  src/micengine.cpp  src/micengine.h
  src/levelmeter.cpp src/levelmeter.h
  ${ANALYZERS}
)

# The Rainbow analyzers load ":/nyancat.png" and ":/rainbowdash.png".
qt_add_resources(mic-analyzer "clementine_data"
  PREFIX "/"
  BASE data
  FILES data/nyancat.png data/rainbowdash.png
)

target_include_directories(mic-analyzer PRIVATE src src/shim src/analyzers)
target_compile_definitions(mic-analyzer PRIVATE APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(mic-analyzer PRIVATE Qt6::Widgets Qt6::Multimedia)

if(APPLE)
  # System audio via Core Audio process taps (used on macOS 14.2+).
  enable_language(OBJCXX)
  target_sources(mic-analyzer PRIVATE src/macsystemaudio.mm src/macsystemaudio.h)
  set_source_files_properties(src/macsystemaudio.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(mic-analyzer PRIVATE "-framework CoreAudio" "-framework Foundation")
  set_target_properties(mic-analyzer PROPERTIES
    OUTPUT_NAME "Mic Analyzer"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/macos/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.jay-to-the-dee.micanalyzer"
    MACOSX_BUNDLE_BUNDLE_NAME "Mic Analyzer"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  )
endif()

install(TARGETS mic-analyzer BUNDLE DESTINATION . RUNTIME DESTINATION bin)

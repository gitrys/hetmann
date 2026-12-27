cmake_minimum_required(VERSION 3.21)
project(Hetmann VERSION 0.2.9 LANGUAGES C CXX)

# Der Name steht nur hier. Wer den Starter übernimmt, ändert ihn an dieser einen Stelle.
set(STARTER_NAME "Hetmann" CACHE STRING "Name im Fenster, in der EXE und im Einstellungsordner")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Bilder und Schriften in die EXE packen
set(DEFAULT_SLINT_EMBED_RESOURCES embed-files CACHE STRING "")
find_package(Slint 1.19 REQUIRED)
# Das statische Slint nennt die Bibliotheken nicht, die es selbst braucht
if(WIN32)
    set(SLINT_BRAUCHT ws2_32 userenv ntdll bcrypt uxtheme dwmapi imm32 opengl32 gdi32 dwrite d2d1 windowscodecs propsys
        oleaut32 ole32 shell32 shlwapi advapi32 user32 kernel32 runtimeobject)
else()
    set(SLINT_BRAUCHT fontconfig ${CMAKE_DL_LIBS} m)
endif()
set_property(TARGET Slint::Slint APPEND PROPERTY INTERFACE_LINK_LIBRARIES ${SLINT_BRAUCHT})

set(SPIELE_JSON_DATEI ${CMAKE_CURRENT_SOURCE_DIR}/daten/spiele.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SPIELE_JSON_DATEI})
file(READ ${SPIELE_JSON_DATEI} SPIELE_JSON)
file(CONFIGURE OUTPUT spiele_json.h CONTENT [[
static const char SPIELE_JSON[] = R"SPIELE(@SPIELE_JSON@)SPIELE";
]] @ONLY)

set(VERLAUF_JSON_DATEI ${CMAKE_CURRENT_SOURCE_DIR}/daten/verlauf.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${VERLAUF_JSON_DATEI})
file(READ ${VERLAUF_JSON_DATEI} VERLAUF_JSON)
file(CONFIGURE OUTPUT verlauf_json.h CONTENT [[
static const char VERLAUF_JSON[] = R"VERLAUF(@VERLAUF_JSON@)VERLAUF";
]] @ONLY)

add_executable(starter src/main.cpp src/kern.cpp src/modzip.cpp src/start.cpp src/update.cpp src/verlauf.cpp drittes/miniz.c)
target_compile_definitions(starter PRIVATE MINIZ_NO_STDIO MINIZ_NO_TIME MINIZ_NO_DEFLATE_APIS MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
if(WIN32)
    configure_file(daten/starter.rc.in starter.rc @ONLY)
    enable_language(RC)
    target_sources(starter PRIVATE src/system_windows.cpp ${CMAKE_CURRENT_BINARY_DIR}/starter.rc)
    set_target_properties(starter PROPERTIES WIN32_EXECUTABLE ON)
    target_compile_definitions(starter PRIVATE UNICODE _UNICODE NOMINMAX)
    target_link_libraries(starter PRIVATE ole32 shell32 uuid advapi32 winhttp)
    if(MINGW)
        target_link_options(starter PRIVATE -static -s)
    endif()
else()
    target_sources(starter PRIVATE src/system_linux.cpp)
    find_package(Threads REQUIRED)
    target_link_libraries(starter PRIVATE Threads::Threads)
endif()
target_include_directories(starter PRIVATE drittes ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(starter PRIVATE STARTER_NAME="${STARTER_NAME}" STARTER_FASSUNG="${PROJECT_VERSION}")
set_target_properties(starter PROPERTIES OUTPUT_NAME ${STARTER_NAME})
slint_target_sources(starter ui/hetmann.slint)
target_link_libraries(starter PRIVATE Slint::Slint)

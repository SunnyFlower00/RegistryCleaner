cmake_minimum_required(VERSION 3.16)
project(RegistryCleaner LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR "RegistryCleaner работает только в Windows")
endif()

# чтобы windres нашёл app.manifest рядом с app.rc
set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -I${CMAKE_SOURCE_DIR}/src")

# Ядро: логика без интерфейса
add_library(core STATIC
    src/Utils.cpp
    src/RegistryScanner.cpp
    src/BackupManager.cpp
    src/RestorePointManager.cpp
    src/EntryRemover.cpp
    src/IgnoreList.cpp
    src/ActionLog.cpp
    src/ReportExporter.cpp
    src/RegistryReader.cpp
    src/AutorunScanner.cpp
    src/AppPathsScanner.cpp
)
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC advapi32)

# Кодировка только для C++ (иначе флаги попадут в компилятор ресурсов)
if(MSVC)
    target_compile_options(core PUBLIC $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
else()
    target_compile_options(core PUBLIC
        $<$<COMPILE_LANGUAGE:CXX>:-finput-charset=UTF-8>
        $<$<COMPILE_LANGUAGE:CXX>:-fexec-charset=UTF-8>)
endif()

# Консольная версия
add_executable(RegistryCleanerCLI src/main.cpp src/Console.cpp)
target_link_libraries(RegistryCleanerCLI PRIVATE core)

# Версия с окном
add_executable(RegistryCleaner WIN32
    src/gui_main.cpp
    src/MainWindow.cpp
    src/app.rc
)
target_link_libraries(RegistryCleaner PRIVATE core comctl32 comdlg32 shell32 user32 gdi32)

if(MINGW)
    target_link_options(RegistryCleaner PRIVATE -static)
    target_link_options(RegistryCleanerCLI PRIVATE -static)
endif()
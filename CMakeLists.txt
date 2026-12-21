cmake_minimum_required(VERSION 3.20)
project(CatCards LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8 /W4)
endif()
if(WIN32)
  add_executable(CatCards WIN32
    CatCards/CatCards.rc
    CatCards/CatCards.cpp
    CatCards/avatar_storage.cpp
    CatCards/diagnostics.cpp
    CatCards/drawing.cpp
    CatCards/screens.cpp
    CatCards/session.cpp
    CatCards/settings.cpp
    CatCards/storage.cpp
    CatCards/window.cpp
  )
  if(MSVC)
    set_property(TARGET CatCards PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
  target_include_directories(CatCards PRIVATE CatCards)
  target_link_libraries(CatCards PRIVATE gdiplus d3d11 ole32 comdlg32 gdi32 user32 advapi32 shell32 shlwapi uuid)
  set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT CatCards)
endif()
include(CTest)
if(BUILD_TESTING)
  find_package(Catch2 3 QUIET)
  if(NOT Catch2_FOUND)
    include(FetchContent)
    FetchContent_Declare(Catch2
      URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.7.1.tar.gz
    )
    FetchContent_MakeAvailable(Catch2)
  endif()

  add_executable(DeckTests tests/test.cpp)
  add_test(NAME GameLogic COMMAND DeckTests)
  add_executable(SessionTests tests/session_test.cpp CatCards/session.cpp)
  add_test(NAME SavedSessions COMMAND SessionTests)
  add_executable(AvatarTests tests/png_test.cpp)
  add_test(NAME AvatarPngHeader COMMAND AvatarTests)
  foreach(target IN ITEMS DeckTests SessionTests AvatarTests)
    target_include_directories(${target} PRIVATE CatCards)
    target_link_libraries(${target} PRIVATE Catch2::Catch2WithMain)
  endforeach()
  add_dependencies(DeckTests SessionTests AvatarTests)
endif()

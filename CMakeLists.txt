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
  target_include_directories(CatCards PRIVATE CatCards)
  target_link_libraries(CatCards PRIVATE gdiplus d3d11 ole32 comdlg32 gdi32 user32 advapi32 shell32 shlwapi uuid)
  set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT CatCards)
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(DeckTests tests/test.cpp)
  target_include_directories(DeckTests PRIVATE CatCards)
  add_test(NAME GameLogic COMMAND DeckTests)
  add_executable(SessionTests tests/session_test.cpp CatCards/session.cpp)
  target_include_directories(SessionTests PRIVATE CatCards)
  add_test(NAME SavedSessions COMMAND SessionTests)
  add_dependencies(DeckTests SessionTests)
endif()

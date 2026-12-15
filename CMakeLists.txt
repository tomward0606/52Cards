cmake_minimum_required(VERSION 3.16)
project(FiftyTwoCards VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(FC_BUILD_GAME  "Build the game (uses the bundled raylib)" ON)
option(FC_BUILD_TOOLS "Build the unit tests and the balance simulator" ON)

# ---------------------------------------------------------------------------
# Core rules: plain C++17, no graphics. Shared by the game, tests and tools.
add_library(fc_core STATIC
  src/core/rules.cpp
  src/core/format.cpp
  src/core/save.cpp
  src/core/facts.cpp
  src/core/stickers.cpp)
target_include_directories(fc_core PUBLIC src/core)
if(MSVC)
  target_compile_options(fc_core PRIVATE /W4)
else()
  target_compile_options(fc_core PRIVATE -Wall -Wextra)
endif()

if(FC_BUILD_TOOLS)
  enable_testing()
  add_executable(52cards_tests tests/test_core.cpp)
  target_link_libraries(52cards_tests PRIVATE fc_core)
  add_test(NAME core_rules COMMAND 52cards_tests)

  add_executable(52cards_sim tools/sim.cpp)
  target_link_libraries(52cards_sim PRIVATE fc_core)
endif()

# ---------------------------------------------------------------------------
# The game.
if(FC_BUILD_GAME)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
  add_subdirectory(external/raylib EXCLUDE_FROM_ALL)
  # Third-party code: keep its warnings out of the build log.
  foreach(fc_dep raylib glfw)
    if(TARGET ${fc_dep})
      target_compile_options(${fc_dep} PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)
    endif()
  endforeach()
  if(UNIX AND NOT APPLE)
    # GLFW opens libGL itself at run time and raylib loads every GL function
    # through it, so the game needs no link-time GL library. Dropping it keeps
    # release binaries free of libOpenGL.so.0 / libGLX.so.0, which minimal
    # installs can lack (and which as-needed linking does not always remove).
    get_target_property(FC_RAYLIB_LIBS raylib INTERFACE_LINK_LIBRARIES)
    if(FC_RAYLIB_LIBS)
      list(FILTER FC_RAYLIB_LIBS EXCLUDE REGEX "(^|/)lib(OpenGL|GLX|GL)\\.so|^(GL|OpenGL|GLX)$|^OpenGL::")
      set_target_properties(raylib PROPERTIES INTERFACE_LINK_LIBRARIES "${FC_RAYLIB_LIBS}")
    endif()
  endif()

  file(GLOB FC_GAME_SOURCES CONFIGURE_DEPENDS src/game/*.cpp)
  set(FC_PLATFORM_FILES "")
  if(WIN32)
    list(APPEND FC_PLATFORM_FILES assets/windows/52cards.rc)
  elseif(APPLE)
    list(APPEND FC_PLATFORM_FILES assets/52cards.icns)
    set_source_files_properties(assets/52cards.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  endif()

  add_executable(52cards WIN32 MACOSX_BUNDLE ${FC_GAME_SOURCES} ${FC_PLATFORM_FILES})
  set_target_properties(52cards PROPERTIES
    OUTPUT_NAME "52Cards"
    MACOSX_BUNDLE_BUNDLE_NAME "52 Cards"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.fiftytwocards.game"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_ICON_FILE 52cards.icns)
  target_link_libraries(52cards PRIVATE fc_core raylib)
  target_compile_definitions(52cards PRIVATE FC_VERSION="${PROJECT_VERSION}")
  if(MSVC)
    target_compile_options(52cards PRIVATE /W4)
    # Keep a normal main() with the WIN32 subsystem.
    target_link_options(52cards PRIVATE /ENTRY:mainCRTStartup)
  else()
    target_compile_options(52cards PRIVATE -Wall -Wextra)
  endif()
  if(MINGW)
    # One self-contained .exe: no MinGW runtime DLLs to ship, symbols stripped.
    target_link_options(52cards PRIVATE -static -static-libgcc -static-libstdc++ $<$<CONFIG:Release>:-s>)
  elseif(UNIX AND NOT APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Release builds carry their C++ runtime, so only glibc is needed. For
    # binaries that run on older distributions, see "Portable Linux build" in
    # README.md.
    target_link_options(52cards PRIVATE $<$<CONFIG:Release>:-static-libstdc++ -static-libgcc -s>)
  endif()

  # cmake --install: a normal Linux layout (with menu entry and icon), the
  # .exe alone on Windows, the .app bundle on macOS.
  include(GNUInstallDirs)
  install(TARGETS 52cards RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
  if(UNIX AND NOT APPLE)
    install(FILES assets/linux/52cards.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/icon-256.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME 52cards.png)
  endif()

  # The smoke test plays the real game from a script. It needs a display:
  # on Linux it uses xvfb-run when that is installed.
  if(FC_BUILD_TOOLS AND NOT CMAKE_CROSSCOMPILING)
    set(FC_SMOKE_XVFB "")
    if(UNIX AND NOT APPLE)
      find_program(FC_XVFB_RUN xvfb-run)
      set(FC_SMOKE_XVFB "${FC_XVFB_RUN}")
    endif()
    if(WIN32 OR APPLE OR FC_SMOKE_XVFB)
      add_test(NAME game_smoke COMMAND ${CMAKE_COMMAND}
        -DEXE=$<TARGET_FILE:52cards>
        -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.txt
        -DDATA=${CMAKE_CURRENT_BINARY_DIR}/smoke-data
        -DXVFB=${FC_SMOKE_XVFB}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_smoke.cmake)
      # The endgame: sealing decks, the Workshop, House Rules, the Collection.
      add_test(NAME game_endgame COMMAND ${CMAKE_COMMAND}
        -DEXE=$<TARGET_FILE:52cards>
        -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tests/endgame.txt
        -DDATA=${CMAKE_CURRENT_BINARY_DIR}/endgame-data
        -DXVFB=${FC_SMOKE_XVFB}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_smoke.cmake)
      # A longer session: every screen, many window sizes, extreme numbers.
      # Best run in a sanitizer build (see README).
      add_test(NAME game_soak COMMAND ${CMAKE_COMMAND}
        -DEXE=$<TARGET_FILE:52cards>
        -DSCRIPT=${CMAKE_CURRENT_SOURCE_DIR}/tests/soak.txt
        -DDATA=${CMAKE_CURRENT_BINARY_DIR}/soak-data
        -DSEED=7
        -DXVFB=${FC_SMOKE_XVFB}
        -DSCREEN=3840x2160
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_smoke.cmake)
      set_tests_properties(game_soak PROPERTIES LABELS soak TIMEOUT 1500)
    endif()
  endif()
endif()

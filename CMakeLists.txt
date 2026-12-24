cmake_minimum_required(VERSION 3.14)
project(UnrealisticVideoMaker VERSION 0.1.0 LANGUAGES CXX)

add_library(ue_video INTERFACE)
target_include_directories(ue_video INTERFACE include)
target_compile_features(ue_video INTERFACE cxx_std_17)

# Optional backends
option(HAVE_OPENEXR "Enable OpenEXR writer" OFF)
option(HAVE_JXL "Enable JPEG XL writer" OFF)
option(HAVE_STB_IMAGE_WRITE "Use stb_image_write for PNG" OFF)

if(HAVE_OPENEXR)
  find_package(OpenEXR REQUIRED)
  target_compile_definitions(ue_video INTERFACE HAVE_OPENEXR)
  target_link_libraries(ue_video INTERFACE OpenEXR::OpenEXR)
endif()

if(HAVE_JXL)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(JXL libjxl)
    if(JXL_FOUND)
      target_compile_definitions(ue_video INTERFACE HAVE_JXL)
      target_include_directories(ue_video INTERFACE ${JXL_INCLUDE_DIRS})
      target_link_libraries(ue_video INTERFACE ${JXL_LIBRARIES})
    endif()
  endif()
endif()

if(HAVE_STB_IMAGE_WRITE)
  target_compile_definitions(ue_video INTERFACE HAVE_STB_IMAGE_WRITE)
endif()

option(UE_BUILD_TESTS "Build tests and examples" ON)
if(UE_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)

  add_executable(ue_video_maker examples/video_maker.cpp)
  target_link_libraries(ue_video_maker ue_video Threads::Threads)
  if(NOT MSVC)
    target_compile_options(ue_video_maker PRIVATE -Wall -Wextra)
  endif()

  add_executable(test_color_roundtrip tests/test_color_roundtrip.cpp)
  target_link_libraries(test_color_roundtrip ue_video)
  add_test(NAME color_roundtrip COMMAND test_color_roundtrip)

  add_executable(test_color_grade tests/test_color_grade.cpp)
  target_link_libraries(test_color_grade ue_video)
  if(NOT MSVC)
    target_compile_options(test_color_grade PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME color_grade_contract COMMAND test_color_grade)

  add_executable(test_cube_lut tests/test_cube_lut.cpp)
  target_link_libraries(test_cube_lut ue_video)
  if(NOT MSVC)
    target_compile_options(test_cube_lut PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME cube_lut_contract COMMAND test_cube_lut)

  add_executable(test_color_pipeline tests/test_color_pipeline.cpp)
  target_link_libraries(test_color_pipeline ue_video Threads::Threads)
  if(NOT MSVC)
    target_compile_options(test_color_pipeline PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME color_pipeline_integration COMMAND test_color_pipeline)

  add_executable(test_meteor_shower_city tests/test_meteor_shower_city.cpp)
  target_link_libraries(test_meteor_shower_city ue_video Threads::Threads)
  if(NOT MSVC)
    target_compile_options(test_meteor_shower_city PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME meteor_shower_city_contract COMMAND test_meteor_shower_city)

  add_executable(test_quality tests/test_quality.cpp)
  target_link_libraries(test_quality ue_video)
  if(NOT MSVC)
    target_compile_options(test_quality PRIVATE -Wall -Wextra)
  endif()
  add_test(NAME video_quality COMMAND test_quality)

  add_executable(test_ffmpeg_evaluator tests/test_ffmpeg_evaluator.cpp)
  target_link_libraries(test_ffmpeg_evaluator ue_video)
  if(NOT MSVC)
    target_compile_options(test_ffmpeg_evaluator PRIVATE -Wall -Wextra)
  endif()
  add_test(NAME ffmpeg_evaluator_contract COMMAND test_ffmpeg_evaluator)

  add_executable(test_unified_render_contract tests/test_unified_render_contract.cpp)
  target_link_libraries(test_unified_render_contract ue_video Threads::Threads)
  if(NOT MSVC)
    target_compile_options(test_unified_render_contract PRIVATE -Wall -Wextra)
  endif()
  add_test(NAME unified_render_contract COMMAND test_unified_render_contract)

  # Optional C++20 consumer integration with the independent engine-cinema workspace.
  option(UE_ENABLE_ENGINE_CINEMA_ADAPTER
         "Build the engine-cinema consumer and exact-pixel adapter test" OFF)
  option(UE_ENGINE_CINEMA_ENABLE_SANITIZERS
         "Enable ASan and UBSan for the engine-cinema adapter consumer" OFF)
  set(UE_ENGINE_CINEMA_SOURCE_DIR "" CACHE PATH
      "Path to the engine-cinema workspace checkout")
  if(UE_ENABLE_ENGINE_CINEMA_ADAPTER)
    if(CMAKE_VERSION VERSION_LESS 3.20)
      message(FATAL_ERROR "The engine-cinema adapter requires CMake 3.20 or newer")
    endif()
    if(NOT UE_ENGINE_CINEMA_SOURCE_DIR OR
       NOT EXISTS "${UE_ENGINE_CINEMA_SOURCE_DIR}/CMakeLists.txt" OR
       NOT EXISTS "${UE_ENGINE_CINEMA_SOURCE_DIR}/engine-cinema/include/engine/cinema/cinema.hpp")
      message(FATAL_ERROR
        "UE_ENABLE_ENGINE_CINEMA_ADAPTER requires UE_ENGINE_CINEMA_SOURCE_DIR pointing to engine-cinema")
    endif()

    set(_ue_saved_engine_tests "${ENGINE_BUILD_TESTS}")
    set(_ue_saved_engine_samples "${ENGINE_BUILD_SAMPLES}")
    set(ENGINE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ENGINE_BUILD_SAMPLES ON CACHE BOOL "" FORCE)
    if(UE_ENGINE_CINEMA_ENABLE_SANITIZERS)
      set(ENGINE_ENABLE_ASAN ON CACHE BOOL "" FORCE)
      set(ENGINE_ENABLE_UBSAN ON CACHE BOOL "" FORCE)
    endif()
    add_subdirectory("${UE_ENGINE_CINEMA_SOURCE_DIR}"
      "${CMAKE_BINARY_DIR}/external-engine-cinema" EXCLUDE_FROM_ALL)
    set(ENGINE_BUILD_TESTS "${_ue_saved_engine_tests}" CACHE BOOL "" FORCE)
    set(ENGINE_BUILD_SAMPLES "${_ue_saved_engine_samples}" CACHE BOOL "" FORCE)

    add_executable(test_engine_cinema_adapter
      tests/test_engine_cinema_adapter.cpp)
    target_compile_features(test_engine_cinema_adapter PRIVATE cxx_std_20)
    target_link_libraries(test_engine_cinema_adapter PRIVATE ue_video Engine::Cinema)
    if(MSVC)
      target_compile_options(test_engine_cinema_adapter PRIVATE /W4 /WX /UNDEBUG)
    else()
      target_compile_options(test_engine_cinema_adapter PRIVATE
        -Wall -Wextra -Wpedantic -Werror -UNDEBUG)
    endif()
    if(UE_ENGINE_CINEMA_ENABLE_SANITIZERS AND NOT MSVC)
      target_compile_options(test_engine_cinema_adapter PRIVATE
        -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(test_engine_cinema_adapter PRIVATE
        -fsanitize=address,undefined)
    endif()
    add_test(NAME engine_cinema_adapter COMMAND test_engine_cinema_adapter)
  endif()

  # Optional integration with the independent header-only Unrealistic Engine.
  # Supply its include/ directory; the default C++17 build stays dependency-free.
  option(UE_ENABLE_UNREALISTIC_ENGINE_ADAPTER
         "Build the optional Unrealistic Engine adapter smoke test" OFF)
  set(UE_UNREALISTIC_ENGINE_INCLUDE_DIR "" CACHE PATH
      "Path to Unrealistic-Engine/include")
  if(UE_ENABLE_UNREALISTIC_ENGINE_ADAPTER)
    if(NOT UE_UNREALISTIC_ENGINE_INCLUDE_DIR OR
       NOT EXISTS "${UE_UNREALISTIC_ENGINE_INCLUDE_DIR}/eng/eng.hpp")
      message(FATAL_ERROR
        "UE_ENABLE_UNREALISTIC_ENGINE_ADAPTER requires UE_UNREALISTIC_ENGINE_INCLUDE_DIR containing eng/eng.hpp")
    endif()
    add_executable(test_unrealistic_engine_adapter
      tests/test_unrealistic_engine_adapter.cpp)
    target_include_directories(test_unrealistic_engine_adapter PRIVATE
      "${UE_UNREALISTIC_ENGINE_INCLUDE_DIR}")
    target_link_libraries(test_unrealistic_engine_adapter PRIVATE ue_video)
    if(NOT MSVC)
      target_compile_options(test_unrealistic_engine_adapter PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME unrealistic_engine_adapter
      COMMAND test_unrealistic_engine_adapter)
  endif()

  # Optional C++17 integration with procedural-anim. It exports the same
  # global eng namespace and include paths as Unrealistic-Engine, so the two
  # software-engine adapters are mutually exclusive in one build.
  option(UE_ENABLE_PROCEDURAL_ANIM_ADAPTER
         "Build the optional procedural-anim adapter and exact-pixel test" OFF)
  set(UE_PROCEDURAL_ANIM_INCLUDE_DIR "" CACHE PATH
      "Path to procedural-anim/include")
  if(UE_ENABLE_UNREALISTIC_ENGINE_ADAPTER AND UE_ENABLE_PROCEDURAL_ANIM_ADAPTER)
    message(FATAL_ERROR
      "procedural-anim and Unrealistic-Engine adapters are mutually exclusive: both export namespace eng and include path eng/eng.hpp")
  endif()
  if(UE_ENABLE_PROCEDURAL_ANIM_ADAPTER)
    if(NOT UE_PROCEDURAL_ANIM_INCLUDE_DIR OR
       NOT EXISTS "${UE_PROCEDURAL_ANIM_INCLUDE_DIR}/eng/eng.hpp")
      message(FATAL_ERROR
        "UE_ENABLE_PROCEDURAL_ANIM_ADAPTER requires UE_PROCEDURAL_ANIM_INCLUDE_DIR containing eng/eng.hpp")
    endif()
    add_executable(test_procedural_anim_adapter
      tests/test_procedural_anim_adapter.cpp)
    target_include_directories(test_procedural_anim_adapter PRIVATE
      "${UE_PROCEDURAL_ANIM_INCLUDE_DIR}")
    target_link_libraries(test_procedural_anim_adapter PRIVATE ue_video)
    if(NOT MSVC)
      target_compile_options(test_procedural_anim_adapter PRIVATE
        -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME procedural_anim_adapter
      COMMAND test_procedural_anim_adapter)
  endif()

  # Optional C++23 integration with the independent ParallaxForge CPU renderer.
  option(UE_ENABLE_PARALLAXFORGE_ADAPTER
         "Build the optional ParallaxForge adapter and exact-pixel test" OFF)
  set(UE_PARALLAXFORGE_SOURCE_DIR "" CACHE PATH
      "Path to the Parallaxforge source checkout")
  if(UE_ENABLE_PARALLAXFORGE_ADAPTER)
    if(CMAKE_VERSION VERSION_LESS 3.20)
      message(FATAL_ERROR
        "The ParallaxForge adapter requires CMake 3.20 or newer")
    endif()
    if(NOT UE_PARALLAXFORGE_SOURCE_DIR OR
       NOT EXISTS "${UE_PARALLAXFORGE_SOURCE_DIR}/CMakeLists.txt" OR
       NOT EXISTS "${UE_PARALLAXFORGE_SOURCE_DIR}/include/parallaxforge/renderer.hpp")
      message(FATAL_ERROR
        "UE_ENABLE_PARALLAXFORGE_ADAPTER requires UE_PARALLAXFORGE_SOURCE_DIR pointing to Parallaxforge")
    endif()
    set(PF_BUILD_TESTS OFF)
    add_subdirectory("${UE_PARALLAXFORGE_SOURCE_DIR}"
      "${CMAKE_BINARY_DIR}/parallaxforge" EXCLUDE_FROM_ALL)
    add_executable(test_parallaxforge_adapter
      tests/test_parallaxforge_adapter.cpp)
    target_compile_features(test_parallaxforge_adapter PRIVATE cxx_std_23)
    target_link_libraries(test_parallaxforge_adapter PRIVATE ue_video parallaxforge)
    if(NOT MSVC)
      target_compile_options(test_parallaxforge_adapter PRIVATE
        -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME parallaxforge_adapter
      COMMAND test_parallaxforge_adapter)
  endif()

  # ParallaxForge and V2 share namespace, headers, and target name. They
  # cannot be linked into one build; keep the optional integrations exclusive.
  option(UE_ENABLE_PARALLAXFORGE_V2_ADAPTER
         "Build the optional ParallaxForge-V2 adapter and exact-pixel test" OFF)
  set(UE_PARALLAXFORGE_V2_SOURCE_DIR "" CACHE PATH
      "Path to the ParallaxForge-V2 source checkout")
  if(UE_ENABLE_PARALLAXFORGE_ADAPTER AND
     UE_ENABLE_PARALLAXFORGE_V2_ADAPTER)
    message(FATAL_ERROR
      "ParallaxForge and ParallaxForge-V2 adapters are mutually exclusive: both export namespace pf and target parallaxforge")
  endif()
  if(UE_ENABLE_PARALLAXFORGE_V2_ADAPTER)
    if(CMAKE_VERSION VERSION_LESS 3.20)
      message(FATAL_ERROR
        "The ParallaxForge-V2 adapter requires CMake 3.20 or newer")
    endif()
    if(NOT UE_PARALLAXFORGE_V2_SOURCE_DIR OR
       NOT EXISTS "${UE_PARALLAXFORGE_V2_SOURCE_DIR}/CMakeLists.txt" OR
       NOT EXISTS "${UE_PARALLAXFORGE_V2_SOURCE_DIR}/include/parallaxforge/renderer.hpp")
      message(FATAL_ERROR
        "UE_ENABLE_PARALLAXFORGE_V2_ADAPTER requires UE_PARALLAXFORGE_V2_SOURCE_DIR pointing to ParallaxForge-V2")
    endif()
    set(PF_BUILD_TESTS OFF)
    add_subdirectory("${UE_PARALLAXFORGE_V2_SOURCE_DIR}"
      "${CMAKE_BINARY_DIR}/parallaxforge-v2" EXCLUDE_FROM_ALL)
    add_executable(test_parallaxforge_v2_adapter
      tests/test_parallaxforge_v2_adapter.cpp)
    target_compile_features(test_parallaxforge_v2_adapter PRIVATE cxx_std_23)
    target_link_libraries(test_parallaxforge_v2_adapter PRIVATE ue_video parallaxforge)
    if(NOT MSVC)
      target_compile_options(test_parallaxforge_v2_adapter PRIVATE
        -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME parallaxforge_v2_adapter
      COMMAND test_parallaxforge_v2_adapter)
  endif()
endif()

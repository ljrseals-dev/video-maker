cmake_minimum_required(VERSION 3.20)
project(Pr17RaymarchVerification LANGUAGES CXX)

enable_testing()
set(VIDEO_MAKER_SOURCE_DIR "\${CMAKE_CURRENT_LIST_DIR}/../../.." CACHE PATH
    "Path to the video-maker checkout")
set(PARALLAXFORGE_V2_SOURCE_DIR "" CACHE PATH
    "Path to the pinned ParallaxForge-V2 checkout")

if(NOT EXISTS "\${VIDEO_MAKER_SOURCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "VIDEO_MAKER_SOURCE_DIR must point to video-maker")
endif()
if(NOT EXISTS "\${PARALLAXFORGE_V2_SOURCE_DIR}/src/renderer3d.cpp")
  message(FATAL_ERROR "PARALLAXFORGE_V2_SOURCE_DIR must point to ParallaxForge-V2")
endif()

# Reuse the real PR #17 adapter and native exact-pixel test without editing
# the parent CMakeLists.txt or enabling unrelated adapters.
set(UE_BUILD_TESTS ON CACHE BOOL "" FORCE)
set(UE_ENABLE_PARALLAXFORGE_V2_ADAPTER ON CACHE BOOL "" FORCE)
set(UE_ENABLE_PARALLAXFORGE_ADAPTER OFF CACHE BOOL "" FORCE)
set(UE_PARALLAXFORGE_V2_SOURCE_DIR "\${PARALLAXFORGE_V2_SOURCE_DIR}"
    CACHE PATH "" FORCE)
add_subdirectory("\${VIDEO_MAKER_SOURCE_DIR}" video-maker)

add_executable(pr17_raymarch_consumer pr17_raymarch_consumer.cpp)
target_compile_features(pr17_raymarch_consumer PRIVATE cxx_std_23)
target_link_libraries(pr17_raymarch_consumer PRIVATE ue_video parallaxforge)
if(NOT MSVC)
  target_compile_options(pr17_raymarch_consumer PRIVATE
    -Wall -Wextra -Wpedantic)
endif()
add_test(NAME pr17_raymarch_consumer COMMAND pr17_raymarch_consumer)

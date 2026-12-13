cmake_minimum_required(VERSION 3.20)
project(VideoMakerWasm LANGUAGES CXX)
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Configure with emcmake; this is not a native target.")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_executable(video_maker_wasm src/bridge.cpp)
target_include_directories(video_maker_wasm PRIVATE ../include)
target_compile_options(video_maker_wasm PRIVATE -O3 -flto -Wall -Wextra -Wno-unused-function -Wno-unused-parameter)
target_link_options(video_maker_wasm PRIVATE
  -O3 -flto -sEXPORT_ES6=1 -sENVIRONMENT=worker -sMODULARIZE=1
  -sEXPORT_NAME=createVideoMakerModule -sALLOW_MEMORY_GROWTH=1
  -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=1073741824 -sSTACK_SIZE=5242880
  -sEXPORTED_FUNCTIONS=_vm_init,_vm_render_next_frame,_vm_total_frames,_vm_frame_width,_vm_frame_height,_vm_frame_bytes
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 --no-entry)
set_target_properties(video_maker_wasm PROPERTIES SUFFIX ".js")
add_custom_command(TARGET video_maker_wasm POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/../web/public"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:video_maker_wasm>" "${CMAKE_CURRENT_SOURCE_DIR}/../web/public/video_maker.js"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE_DIR:video_maker_wasm>/video_maker_wasm.wasm" "${CMAKE_CURRENT_SOURCE_DIR}/../web/public/video_maker_wasm.wasm"
  VERBATIM)

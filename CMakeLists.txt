cmake_minimum_required(VERSION 3.16)

if(VOICEFX_BUILD_GENERATOR_ONLY)
  project(voicefx_embed LANGUAGES CXX)
  add_executable(voicefx_embed_bgm tools/embed_bgm.cpp)
  return()
endif()

project(voicefx LANGUAGES C CXX)

set(VOICEFX_VERSION "" CACHE STRING "Library version string (defaults to the first 7 characters of the Git commit hash)")
if(NOT VOICEFX_VERSION)
  set(VOICEFX_VERSION "unknown")
  find_package(Git QUIET)
  if(GIT_FOUND)
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      OUTPUT_VARIABLE VOICEFX_GIT_COMMIT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    string(TOLOWER "${VOICEFX_GIT_COMMIT}" VOICEFX_GIT_COMMIT)
    string(LENGTH "${VOICEFX_GIT_COMMIT}" VOICEFX_GIT_COMMIT_LENGTH)
    if(VOICEFX_GIT_COMMIT_LENGTH GREATER_EQUAL 7 AND VOICEFX_GIT_COMMIT MATCHES "^[0-9a-f]+$")
      string(SUBSTRING "${VOICEFX_GIT_COMMIT}" 0 7 VOICEFX_VERSION)
    endif()
  endif()
endif()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/include/voicefx_version.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/generated/voicefx_version.h"
  @ONLY
)

option(BUILD_SHARED_LIBS "Build voicefx as a shared library" OFF)
option(VOICEFX_STATIC_RUNTIME "Link the C/C++ runtime statically into shared libraries and executables" OFF)
if(VOICEFX_STATIC_RUNTIME)
  if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE AND NOT EMSCRIPTEN AND NOT ANDROID)
    add_link_options(-static-libstdc++ -static-libgcc)
  endif()
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(VOICEFX_SOURCES
  src/dsp_echo.cpp
  src/dsp_flange.cpp
  src/dsp_chorus.cpp
  src/dsp_distortion.cpp
  src/dsp_normalize.cpp
  src/dsp_limiter.cpp
  src/dsp_param_eq.cpp
  src/dsp_pitch_shift.cpp
  src/dsp_compressor.cpp
  src/dsp_reverb.cpp
  src/dsp_low_pass.cpp
  src/dsp_high_pass.cpp
  src/dsp_tremolo.cpp
  src/dsp_multiband_eq.cpp
  src/dsp_convolution_reverb.cpp
  src/dsp_custom.cpp
  src/music_scores.cpp
  src/presets.cpp
  src/builtin_bgm.cpp
  src/engine.cpp
  src/sdk.cpp
)

set(VOICEFX_BGM_ARGS)
set(VOICEFX_BGM_FILES)
foreach(track track_01:44100 track_02:44100 track_03:44100 track_04:44100 track_05:44100
              track_06:44100 track_07:44100 track_08:44100 track_09:48000)
  string(REPLACE ":" ";" parts "${track}")
  list(GET parts 0 name)
  list(GET parts 1 rate)
  set(pcm "${CMAKE_CURRENT_SOURCE_DIR}/resources/bgm/${name}.pcm")
  list(APPEND VOICEFX_BGM_ARGS ${name} ${rate} ${pcm})
  list(APPEND VOICEFX_BGM_FILES ${pcm})
endforeach()

if(CMAKE_CROSSCOMPILING)
  if(NOT VOICEFX_EMBED_BGM_TOOL)
    set(VOICEFX_HOST_TOOLS_DIR "${CMAKE_BINARY_DIR}/host-tools")
    file(REMOVE_RECURSE "${VOICEFX_HOST_TOOLS_DIR}")
    find_program(VOICEFX_HOST_CXX NAMES g++ clang++ c++ x86_64-w64-mingw32-g++)
    set(VOICEFX_HOST_COMPILER_ARGS)
    if(VOICEFX_HOST_CXX)
      list(APPEND VOICEFX_HOST_COMPILER_ARGS "-DCMAKE_CXX_COMPILER=${VOICEFX_HOST_CXX}")
    endif()
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_SOURCE_DIR}" -B "${VOICEFX_HOST_TOOLS_DIR}"
              -G "${CMAKE_GENERATOR}" ${VOICEFX_HOST_COMPILER_ARGS}
              -DVOICEFX_BUILD_GENERATOR_ONLY=ON -DCMAKE_BUILD_TYPE=Release
      RESULT_VARIABLE VOICEFX_HOST_CFG_RESULT
      OUTPUT_QUIET)
    execute_process(
      COMMAND "${CMAKE_COMMAND}" --build "${VOICEFX_HOST_TOOLS_DIR}" --target voicefx_embed_bgm
      RESULT_VARIABLE VOICEFX_HOST_BUILD_RESULT
      OUTPUT_QUIET)
    if(NOT VOICEFX_HOST_CFG_RESULT EQUAL 0 OR NOT VOICEFX_HOST_BUILD_RESULT EQUAL 0)
      message(FATAL_ERROR
        "Failed to build host tool voicefx_embed_bgm. Configure it with "
        "-DVOICEFX_BUILD_GENERATOR_ONLY=ON and pass -DVOICEFX_EMBED_BGM_TOOL=<path>.")
    endif()
    if(CMAKE_HOST_WIN32)
      set(VOICEFX_EMBED_BGM_TOOL "${VOICEFX_HOST_TOOLS_DIR}/voicefx_embed_bgm.exe")
    else()
      set(VOICEFX_EMBED_BGM_TOOL "${VOICEFX_HOST_TOOLS_DIR}/voicefx_embed_bgm")
    endif()
  endif()
  set(VOICEFX_EMBED_CMD "${VOICEFX_EMBED_BGM_TOOL}")
  set(VOICEFX_EMBED_DEPENDS ${VOICEFX_EMBED_BGM_TOOL} ${VOICEFX_BGM_FILES})
else()
  add_executable(voicefx_embed_bgm tools/embed_bgm.cpp)
  set(VOICEFX_EMBED_CMD voicefx_embed_bgm)
  set(VOICEFX_EMBED_DEPENDS voicefx_embed_bgm ${VOICEFX_BGM_FILES})
endif()

set(VOICEFX_BGM_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated/bgm_tracks_data.cpp")
add_custom_command(
  OUTPUT ${VOICEFX_BGM_GENERATED}
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
  COMMAND ${VOICEFX_EMBED_CMD} ${VOICEFX_BGM_GENERATED} ${VOICEFX_BGM_ARGS}
  DEPENDS ${VOICEFX_EMBED_DEPENDS}
  COMMENT "Embedding built-in bgm tracks"
  VERBATIM
)
list(APPEND VOICEFX_SOURCES ${VOICEFX_BGM_GENERATED})
if(EMSCRIPTEN)
  add_library(voicefx STATIC ${VOICEFX_SOURCES})
else()
  add_library(voicefx ${VOICEFX_SOURCES})
endif()
if(BUILD_SHARED_LIBS AND NOT EMSCRIPTEN)
  target_compile_definitions(voicefx PUBLIC VOICEFX_SHARED PRIVATE VOICEFX_EXPORTS)
  set(VOICEFX_LIB_VERSION "${VOICEFX_VERSION}")
  if(NOT VOICEFX_LIB_VERSION MATCHES "^[0-9]+(\\.[0-9]+)*$")
    set(VOICEFX_LIB_VERSION "")
  else()
    string(REPLACE "." ";" VOICEFX_LIB_VERSION_PARTS "${VOICEFX_LIB_VERSION}")
    list(LENGTH VOICEFX_LIB_VERSION_PARTS VOICEFX_LIB_VERSION_COUNT)
    if(VOICEFX_LIB_VERSION_COUNT GREATER 4)
      set(VOICEFX_LIB_VERSION "")
    else()
      foreach(VOICEFX_LIB_VERSION_PART IN LISTS VOICEFX_LIB_VERSION_PARTS)
        if(VOICEFX_LIB_VERSION_PART GREATER 65535)
          set(VOICEFX_LIB_VERSION "")
        endif()
      endforeach()
    endif()
  endif()
  set_target_properties(voicefx PROPERTIES
    SOVERSION 1
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
  if(VOICEFX_LIB_VERSION)
    set_target_properties(voicefx PROPERTIES VERSION ${VOICEFX_LIB_VERSION})
  endif()
endif()
install(TARGETS voicefx
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)
install(FILES
  include/voicefx.h
  ${CMAKE_CURRENT_BINARY_DIR}/generated/voicefx_version.h
  DESTINATION include
)
target_include_directories(voicefx PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_BINARY_DIR}/generated
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)
if(MSVC)
  target_compile_options(voicefx PRIVATE /W3 /fp:precise)
else()
  target_compile_options(voicefx PRIVATE -Wall -Wextra -ffp-contract=off)
endif()

add_executable(voicefx_cli tools/voicefx_cli.cpp)
target_link_libraries(voicefx_cli PRIVATE voicefx)
install(TARGETS voicefx_cli RUNTIME DESTINATION bin)

enable_testing()
add_executable(test_voicefx tests/test_voicefx.cpp)
target_link_libraries(test_voicefx PRIVATE voicefx)
add_test(NAME test_voicefx COMMAND test_voicefx)

option(VOICEFX_BUILD_EXAMPLES "Build example programs" ON)
if(VOICEFX_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(WIN32 AND BUILD_SHARED_LIBS AND NOT EMSCRIPTEN)
  foreach(voicefx_exe voicefx_cli test_voicefx)
    add_custom_command(TARGET ${voicefx_exe} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:voicefx>" "$<TARGET_FILE_DIR:${voicefx_exe}>/"
    )
  endforeach()
endif()

if(EMSCRIPTEN)
  add_executable(voicefx_wasm tools/wasm_api.c)
  target_link_libraries(voicefx_wasm PRIVATE voicefx)
  set_target_properties(voicefx_wasm PROPERTIES SUFFIX ".js" OUTPUT_NAME "voicefx")
  target_link_options(voicefx_wasm PRIVATE
    "-sEXPORTED_FUNCTIONS=_main,_malloc,_free,_voicefx_version,_voicefx_error_string,_voicefx_create,_voicefx_destroy,_voicefx_set_effect,_voicefx_set_bgm,_voicefx_set_ir,_voicefx_reset_ir,_voicefx_render,_voicefx_process,_voicefx_free,_voicefx_effect_count,_voicefx_effect_id_at,_voicefx_effect_info_at,_voicefx_effect_name,_voicefx_effect_channels,_voicefx_effect_pad_seconds,_voicefx_effect_is_reverse,_voicefx_effect_is_music,_voicefx_effect_bgm"
    "-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,HEAPF32,HEAPU8,HEAP32"
    "-sALLOW_MEMORY_GROWTH=1"
    "-sMODULARIZE=1"
    "-sEXPORT_NAME=createVoicefx"
    "-sENVIRONMENT=web,node,worker"
  )
  add_custom_command(TARGET voicefx_wasm POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/web"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/examples/web/index.html" "${CMAKE_CURRENT_BINARY_DIR}/web/index.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:voicefx_wasm>" "${CMAKE_CURRENT_BINARY_DIR}/web/voicefx.js"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/voicefx.wasm" "${CMAKE_CURRENT_BINARY_DIR}/web/voicefx.wasm"
  )
endif()

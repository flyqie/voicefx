add_executable(voicefx_quick_start quick_start.c)
target_link_libraries(voicefx_quick_start PRIVATE voicefx)
set_target_properties(voicefx_quick_start PROPERTIES LINKER_LANGUAGE CXX)

add_executable(voicefx_streaming streaming.c)
target_link_libraries(voicefx_streaming PRIVATE voicefx)
set_target_properties(voicefx_streaming PROPERTIES LINKER_LANGUAGE CXX)

if(WIN32 AND BUILD_SHARED_LIBS AND NOT EMSCRIPTEN)
  foreach(voicefx_example voicefx_quick_start voicefx_streaming)
    add_custom_command(TARGET ${voicefx_example} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:voicefx>" "$<TARGET_FILE_DIR:${voicefx_example}>/"
    )
  endforeach()
endif()

get_target_property(cycles_includes cycles INCLUDE_DIRECTORIES)
get_directory_property(cycles_defines DIRECTORY "${CMAKE_SOURCE_DIR}/src/app" COMPILE_DEFINITIONS)
get_target_property(cycles_libraries cycles LINK_LIBRARIES)
add_executable(cinecycles_worker
  "${CMAKE_CURRENT_LIST_DIR}/main.cpp" "${CMAKE_CURRENT_LIST_DIR}/pass_buffer.cpp" "${CMAKE_SOURCE_DIR}/src/app/cycles_xml.cpp")
target_include_directories(cinecycles_worker PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/.." ${cycles_includes})
if(cycles_defines)
  target_compile_definitions(cinecycles_worker PRIVATE ${cycles_defines})
endif()
if(WIN32)
  target_compile_definitions(cinecycles_worker PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
target_compile_features(cinecycles_worker PRIVATE cxx_std_20)
target_link_libraries(cinecycles_worker PRIVATE ${cycles_libraries})
# V2 volume grids (VolumeDesc=1): same OpenVDB/NanoVDB targets Cycles uses, so WITH_* and includes match.
if(WITH_CYCLES_OPENVDB AND WITH_CYCLES_NANOVDB)
  target_link_libraries(cinecycles_worker PRIVATE bf::dependencies::optional::openvdb bf::dependencies::optional::nanovdb)
endif()
set_target_properties(cinecycles_worker PROPERTIES
  OUTPUT_NAME cyclex_worker
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cinecycles-worker")
install(TARGETS cinecycles_worker DESTINATION "${CMAKE_INSTALL_PREFIX}")
# The precompiled libraries of Cycles 5.3 add a shared KTX library beside OpenImageIO, which the
# standalone Cycles install does not bundle. Put it where the other runtime libraries go.
if(WIN32 AND EXISTS "${CMAKE_SOURCE_DIR}/lib/windows_x64/ktx/bin/ktx.dll")
  install(FILES "${CMAKE_SOURCE_DIR}/lib/windows_x64/ktx/bin/ktx.dll" DESTINATION "${CMAKE_INSTALL_PREFIX}")
elseif(APPLE AND EXISTS "${CMAKE_SOURCE_DIR}/lib/macos_arm64/ktx/lib/libktx.dylib")
  install(FILES "${CMAKE_SOURCE_DIR}/lib/macos_arm64/ktx/lib/libktx.dylib" DESTINATION "${CMAKE_INSTALL_PREFIX}/lib")
endif()

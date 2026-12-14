set(src "${deps}/Gridrunner")
set(app GridrunnerRevolutionVR)
add_library(${app} SHARED "${src}/d3d9_proxy.cpp" "${src}/d3d9_proxy.def")
set_target_properties(${app} PROPERTIES OUTPUT_NAME d3d9
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
target_compile_features(${app} PRIVATE cxx_std_17)
target_include_directories(${app} PRIVATE "${SG_VULKAN_INCLUDE}" "${CMAKE_CURRENT_SOURCE_DIR}" "${src}")
target_compile_options(${app} PRIVATE /utf-8)
target_compile_definitions(${app} PRIVATE _CRT_SECURE_NO_WARNINGS GRIDRUNNER_REV)
target_link_libraries(${app} PRIVATE openxr_loader winmm ole32 dxguid uuid)
option(VR_CHECK "Scripted inputs and diagnostic captures only" OFF)
if(VR_CHECK)
    target_compile_definitions(${app} PRIVATE VR_CHECK)
else()
    install(TARGETS ${app} RUNTIME DESTINATION ${app} COMPONENT Frame EXCLUDE_FROM_ALL)
    install(PROGRAMS "${src}/launch.sh" "${src}/probe-audio.py" DESTINATION ${app} COMPONENT Frame EXCLUDE_FROM_ALL)
    install(FILES "${src}/LICENSE" DESTINATION ${app} COMPONENT Frame EXCLUDE_FROM_ALL)
endif()

foreach(stage vs ps)
  set(out "${CMAKE_BINARY_DIR}/points_${stage}.h")
  add_custom_command(OUTPUT "${out}"
    COMMAND "${FXC}" /nologo /T ${stage}_3_0 /E ${stage}Main /O3
        /Fh "${out}" /Vn "points_${stage}" "${CMAKE_CURRENT_SOURCE_DIR}/points.hlsl"
    DEPENDS points.hlsl VERBATIM)
  target_sources(GridrunnerRevolutionVR PRIVATE "${out}")
endforeach()
target_include_directories(GridrunnerRevolutionVR PRIVATE "${CMAKE_BINARY_DIR}")
foreach(shader fieldPS shellVS shellPS)
  set(profile ps_3_0)
  if(shader MATCHES "VS$")
    set(profile vs_3_0)
  endif()
  set(out "${CMAKE_BINARY_DIR}/${shader}.h")
  add_custom_command(OUTPUT "${out}"
    COMMAND "${FXC}" /nologo /T ${profile} /E ${shader} /O3
        /Fh "${out}" /Vn "${shader}" "${CMAKE_CURRENT_SOURCE_DIR}/relief.hlsl"
    DEPENDS relief.hlsl VERBATIM)
  list(APPEND shaders "${out}")
endforeach()
add_custom_target(ReliefShaders DEPENDS ${shaders})
add_dependencies(GridrunnerRevolutionVR ReliefShaders)

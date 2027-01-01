add_executable(kit_pixels tests/Pixels.cpp)
target_link_libraries(kit_pixels PRIVATE kit_mesh)
kit_shaders_for(kit_pixels)
add_executable(kit_showcase examples/showcase/Main.cpp examples/showcase/Showcase.cpp examples/showcase/Gallery.cpp
    examples/showcase/Sculpture.cpp tests/ShowcaseProbe.cpp tests/PlatformProbe.cpp)
target_include_directories(kit_showcase PRIVATE examples/showcase)
target_link_libraries(kit_showcase PRIVATE kit_mesh kit_host InlayKit::Timeline InlayKit::Workspace)
if(MSVC)
    target_compile_options(kit_showcase PRIVATE /utf-8 /W4 /permissive-)
    target_compile_definitions(kit_showcase PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(kit_showcase PRIVATE imm32 psapi)
endif()
if(MSVC AND KIT_TESTS)
    add_test(NAME showcase_boundaries COMMAND ${CMAKE_COMMAND} "-DLINKER=${CMAKE_LINKER}"
        "-DEXE=$<TARGET_FILE:kit_showcase>" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/Boundaries.cmake")
endif()
kit_shaders_for(kit_showcase)
kit_theme_for(kit_showcase)
set(assets "${CMAKE_CURRENT_SOURCE_DIR}/examples/showcase")
add_custom_target(kit_styles
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:kit_showcase>/notices"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${notices}"
        "$<TARGET_FILE_DIR:kit_showcase>/notices"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${assets}/Showcase.rml" "${assets}/Showcase.rcss"
            "${CMAKE_CURRENT_SOURCE_DIR}/extensions/workspace/Workspace.rcss" "${assets}/Gallery.rcss" "${assets}/Studio.rcss"
            "$<TARGET_FILE_DIR:kit_showcase>"
    COMMAND ${CMAKE_COMMAND} "-DFILE=$<TARGET_FILE_DIR:kit_showcase>/Custom.rcss"
            "-DSOURCE=${assets}/Custom.rcss" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CustomStyle.cmake"
    VERBATIM)
add_dependencies(kit_showcase kit_styles)
if(NOT KIT_TESTS)
    return()
endif()
foreach(driver direct3d12 vulkan)
    add_test(NAME quality_ui_${driver} COMMAND kit_showcase ${driver} --quality)
    set_tests_properties(quality_ui_${driver} PROPERTIES RUN_SERIAL TRUE TIMEOUT 60)
    add_test(NAME pixels_${driver} COMMAND kit_pixels ${driver})
    add_test(NAME showcase_${driver} COMMAND kit_showcase ${driver} --test)
    add_test(NAME gallery_${driver} COMMAND kit_showcase ${driver} --gallery-test)
    set_tests_properties(showcase_${driver} gallery_${driver} PROPERTIES RUN_SERIAL TRUE TIMEOUT 60)
endforeach()

function(kit_example target)
    target_link_libraries(${target} PRIVATE InlayKit::Host)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8 /W4 /permissive-)
        target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    kit_theme_for(${target})
    add_custom_target(${target}_resources
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ARGN} "$<TARGET_FILE_DIR:${target}>"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${notices}" "$<TARGET_FILE_DIR:${target}>/notices"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
    add_dependencies(${target} ${target}_resources)
    if(WIN32 AND TARGET SDL3::SDL3-shared)
        add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:${target}>" VERBATIM)
    endif()
    if(MSVC AND KIT_TESTS)
        add_test(NAME ${target}_boundaries COMMAND ${CMAKE_COMMAND} "-DLINKER=${CMAKE_LINKER}"
            "-DEXE=$<TARGET_FILE:${target}>" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/Boundaries.cmake")
    endif()
endfunction()
add_executable(kit_gallery examples/showcase/GalleryMain.cpp examples/showcase/Gallery.cpp
    examples/showcase/Showcase.cpp examples/showcase/Pattern.cpp)
target_compile_definitions(kit_gallery PRIVATE KIT_PATTERN_PREVIEW)
target_link_libraries(kit_gallery PRIVATE InlayKit::Timeline InlayKit::Workspace)
kit_example(kit_gallery extensions/workspace/Workspace.rcss examples/showcase/Showcase.rml examples/showcase/Gallery.rcss
    examples/showcase/Showcase.rcss examples/showcase/Studio.rcss)
add_custom_command(TARGET kit_gallery_resources POST_BUILD
    COMMAND ${CMAKE_COMMAND} "-DFILE=$<TARGET_FILE_DIR:kit_gallery>/Custom.rcss"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/showcase/Custom.rcss"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CustomStyle.cmake" VERBATIM)
add_executable(kit_catalog_demo examples/catalog/Main.cpp)
kit_example(kit_catalog_demo examples/catalog/Catalog.rml examples/catalog/Catalog.rcss)

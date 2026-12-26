function(kit_theme_for target)
    get_target_property(styles EditorKit::Widgets KIT_STYLE_DIR)
    if(NOT styles)
        message(FATAL_ERROR "EditorKit styles unavailable")
    endif()
    add_custom_target(${target}_theme
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${styles}/Tokens.rcss"
            "${styles}/Widgets.rcss" "$<TARGET_FILE_DIR:${target}>" VERBATIM)
    add_dependencies(${target} ${target}_theme)
endfunction()

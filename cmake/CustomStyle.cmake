if(NOT EXISTS "${FILE}")
    configure_file("${SOURCE}" "${FILE}" COPYONLY)
endif()

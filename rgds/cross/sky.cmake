# Skydream ecf814f resets SOURCES when SKSE is off, dropping F3DAudio.c.
function(rgds_archive)
    get_target_property(inputs lb_runtime SOURCES)
    if(NOT "${PORT}/third_party/f3daudio/F3DAudio.c" IN_LIST inputs)
        target_sources(lb_runtime PRIVATE "${PORT}/third_party/f3daudio/F3DAudio.c")
    endif()
    add_library(sky_runtime STATIC $<TARGET_OBJECTS:lb_runtime>)
endfunction()
cmake_language(DEFER CALL rgds_archive)

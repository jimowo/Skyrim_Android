add_library(SDL2::SDL2 SHARED IMPORTED)
set_target_properties(SDL2::SDL2 PROPERTIES IMPORTED_LOCATION "${SDK}/sysroot/lib/libSDL2.so"
    INTERFACE_INCLUDE_DIRECTORIES "${SDK}/sysroot/include/SDL2")

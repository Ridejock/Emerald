# In-tree games. Each game is its own subdirectory and follows the sandbox's CMake
# pattern: link Emerald::Emerald, compile engine shaders, and call emerald_set_warnings.
# A Nation Unborn's simulation library is the exception: it stays zero-SDL and does not
# link Emerald::Emerald (see games/NationUnborn/CMakeLists.txt).

add_subdirectory(Graveweight)

if(EMERALD_BUILD_NATION_UNBORN)
    add_subdirectory(NationUnborn)
endif()

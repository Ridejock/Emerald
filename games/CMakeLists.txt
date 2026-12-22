# In-tree games. Each game is its own subdirectory and follows the sandbox's CMake
# pattern: link Emerald::Emerald, compile engine shaders, and call emerald_set_warnings.

add_subdirectory(Graveweight)

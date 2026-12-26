set( CMAKE_FOLDER "External" )


add_subdirectory( glad )
add_subdirectory( nlohmann_json )
add_subdirectory( pcre )
add_subdirectory( SDL2 )
add_subdirectory( semver.c )
set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(RMLUI_LUA_BINDINGS ON CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN ON CACHE BOOL "" FORCE)
# lunasvg is only used by rmlui_core; keep it static so it is folded into the
# shared RmlUi runtime instead of adding another deployed library.
set(BUILD_SHARED_LIBS OFF)
add_subdirectory( lunasvg )
if (WIN32)
    add_subdirectory( windows/luajit )
    add_subdirectory( windows )
    set(LUA_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/external/windows/luajit/include" CACHE PATH "" FORCE)
else()
    add_subdirectory( linux/luajit )
    set(LUA_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/external/linux/luajit/include" CACHE PATH "" FORCE)
endif()
set(LUA_LIBRARIES "LuaJIT::LuaJIT" CACHE PATH "" FORCE)

set(RMLUI_LUA_BINDINGS_LIBRARY "lua" CACHE STRING "" FORCE)

# RmlUi must be one shared runtime: both client.so and rocketui.so use the same
# Rml::Context objects and the RmlUi Lua plugin is a process-wide singleton.
set(BUILD_SHARED_LIBS ON)
add_subdirectory( RmlUi )
unset(BUILD_SHARED_LIBS)

if( UNIX AND NOT APPLE )
    foreach( _rml_target rmlui_core rmlui_debugger rmlui_lua )
        if( TARGET ${_rml_target} )
            set_target_properties( ${_rml_target} PROPERTIES
                SKIP_BUILD_RPATH FALSE
                BUILD_WITH_INSTALL_RPATH TRUE
                INSTALL_RPATH "$ORIGIN"
            )
        endif()
    endforeach()
endif()

set( SDL2_INCLUDE_FILES "${SDL2_INCLUDE_FILES}" PARENT_SCOPE )

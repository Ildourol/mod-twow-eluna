# mod-twow-eluna stays opt-in at build time: core's module loop defaults every
# module to the build's MODULES linkage, so only an explicit
# -DMODULE_MOD_TWOW_ELUNA=static (recommended, isolated target) or
# -DMODULE_MOD_TWOW_ELUNA=dynamic builds Eluna. A default (unset "default")
# module value disables it here, which keeps Eluna and lualib out of normal
# server builds entirely.
if(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "DISCOVERY")
  if(NOT "${MODULE_MOD_TWOW_ELUNA}" STREQUAL "static" AND NOT "${MODULE_MOD_TWOW_ELUNA}" STREQUAL "dynamic")
    set(MODULE_LINKAGE "disabled")
    message(STATUS "mod-twow-eluna: disabled (pass -DMODULE_MOD_TWOW_ELUNA=static, or dynamic on Linux/POSIX, to build it)")
    return()
  endif()

  if(NOT TARGET lualib AND NOT TARGET lualib_static)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/dep/lualib" "${CMAKE_BINARY_DIR}/dep/lualib")
  endif()

  if(TARGET lualib AND NOT LUA_VERSION MATCHES "luajit")
    target_compile_definitions(lualib PRIVATE LUA_COMPAT_MODULE)
  elseif(TARGET lualib_static AND NOT LUA_VERSION MATCHES "luajit")
    target_compile_definitions(lualib_static PRIVATE LUA_COMPAT_MODULE)
  endif()

  if("${MODULE_MOD_TWOW_ELUNA}" STREQUAL "static")
    # Do not let core collect this module's sources, headers or include
    # directories into the shared `modules` target. A non-existent source pop
    # makes CollectModuleSourceFiles/CollectModuleIncludeDirectories return
    # empty while the module loader still registers Addmod_twow_elunaScripts.
    set(MODULE_SOURCE_PATH "${CMAKE_CURRENT_BINARY_DIR}/mod-twow-eluna-isolated-sources")
  endif()
elseif(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "POST_TARGETS")
  if("${MODULE_MOD_TWOW_ELUNA}" STREQUAL "static")
    set(_ELUNA_ISOLATED_TARGET "mod_twow_eluna")

    if(NOT TARGET ${_ELUNA_ISOLATED_TARGET})
      file(GLOB_RECURSE _ELUNA_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")

      add_library(${_ELUNA_ISOLATED_TARGET} STATIC ${_ELUNA_SOURCES})

      target_include_directories(${_ELUNA_ISOLATED_TARGET} PRIVATE
        ${MODULES_COMMON_INCLUDES}
        "${CMAKE_BINARY_DIR}/generated"
        "${CMAKE_CURRENT_LIST_DIR}/src"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/hooks"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods/VMangos")

      target_compile_definitions(${_ELUNA_ISOLATED_TARGET} PRIVATE
        ENABLE_ELUNA
        ELUNA_EXPANSION=0
        ELUNA_VMANGOS
        ELUNA_USE_CUSTOM_METHODS)

      if((TARGET lualib OR TARGET lualib_static) AND NOT LUA_VERSION MATCHES "luajit")
        target_compile_definitions(${_ELUNA_ISOLATED_TARGET} PRIVATE LUA_COMPAT_MODULE)
      endif()

      if(MSVC)
        target_compile_options(${_ELUNA_ISOLATED_TARGET} PRIVATE /bigobj /MP)
      endif()

      if(TARGET lualib)
        target_link_libraries(${_ELUNA_ISOLATED_TARGET} PRIVATE lualib game)
      elseif(TARGET lualib_static)
        target_link_libraries(${_ELUNA_ISOLATED_TARGET} PRIVATE lualib_static game)
      else()
        target_link_libraries(${_ELUNA_ISOLATED_TARGET} PRIVATE game)
      endif()

      set_target_properties(${_ELUNA_ISOLATED_TARGET} PROPERTIES
        FOLDER "modules")

      # Only this isolated archive links lualib; the shared modules target and
      # mangosd never inherit its headers, definitions or link interface.
      if(TARGET modules)
        target_link_libraries(modules PRIVATE ${_ELUNA_ISOLATED_TARGET})
      endif()

      set(_ELUNA_EXTENSIONS_SRC "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/extensions")
      if(EXISTS "${_ELUNA_EXTENSIONS_SRC}")
        if(WIN32 AND CMAKE_RUNTIME_OUTPUT_DIRECTORY)
          set(_ELUNA_EXTENSIONS_OUT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/lua_scripts/extensions")
        else()
          set(_ELUNA_EXTENSIONS_OUT "${CMAKE_BINARY_DIR}/bin/lua_scripts/extensions")
        endif()

        add_custom_command(TARGET ${_ELUNA_ISOLATED_TARGET} POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E make_directory "${_ELUNA_EXTENSIONS_OUT}"
          COMMAND ${CMAKE_COMMAND} -E copy_directory "${_ELUNA_EXTENSIONS_SRC}" "${_ELUNA_EXTENSIONS_OUT}"
          COMMENT "Copying mod-twow-eluna Lua extensions to ${_ELUNA_EXTENSIONS_OUT}")

        if(WIN32)
          install(DIRECTORY "${_ELUNA_EXTENSIONS_SRC}"
            DESTINATION "${CMAKE_INSTALL_PREFIX}/lua_scripts")
        else()
          install(DIRECTORY "${_ELUNA_EXTENSIONS_SRC}"
            DESTINATION "${BIN_DIR}/lua_scripts")
        endif()
      endif()
    endif()
  elseif("${MODULE_MOD_TWOW_ELUNA}" STREQUAL "dynamic")
    GetModuleProjectName("mod-twow-eluna" _ELUNA_TARGET)
    if(TARGET ${_ELUNA_TARGET})
      if(TARGET lualib)
        target_link_libraries(${_ELUNA_TARGET} PUBLIC lualib)
      elseif(TARGET lualib_static)
        target_link_libraries(${_ELUNA_TARGET} PUBLIC lualib_static)
      endif()

      target_include_directories(${_ELUNA_TARGET}
        PUBLIC
          "${CMAKE_CURRENT_LIST_DIR}/src"
          "${CMAKE_CURRENT_LIST_DIR}/src/Eluna"
          "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/hooks"
          "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods"
          "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods/VMangos")

      target_compile_definitions(${_ELUNA_TARGET} PRIVATE
        ENABLE_ELUNA
        ELUNA_EXPANSION=0
        ELUNA_VMANGOS
        ELUNA_USE_CUSTOM_METHODS)
      if((TARGET lualib OR TARGET lualib_static) AND NOT LUA_VERSION MATCHES "luajit")
        target_compile_definitions(${_ELUNA_TARGET} PRIVATE LUA_COMPAT_MODULE)
      endif()

      set(_ELUNA_EXTENSIONS_SRC "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/extensions")
      if(EXISTS "${_ELUNA_EXTENSIONS_SRC}")
        if(WIN32 AND CMAKE_RUNTIME_OUTPUT_DIRECTORY)
          set(_ELUNA_EXTENSIONS_OUT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/lua_scripts/extensions")
        else()
          set(_ELUNA_EXTENSIONS_OUT "${CMAKE_BINARY_DIR}/bin/lua_scripts/extensions")
        endif()

        add_custom_command(TARGET ${_ELUNA_TARGET} POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E make_directory "${_ELUNA_EXTENSIONS_OUT}"
          COMMAND ${CMAKE_COMMAND} -E copy_directory "${_ELUNA_EXTENSIONS_SRC}" "${_ELUNA_EXTENSIONS_OUT}"
          COMMENT "Copying mod-twow-eluna Lua extensions to ${_ELUNA_EXTENSIONS_OUT}")

        if(WIN32)
          install(DIRECTORY "${_ELUNA_EXTENSIONS_SRC}"
            DESTINATION "${CMAKE_INSTALL_PREFIX}/lua_scripts")
        else()
          install(DIRECTORY "${_ELUNA_EXTENSIONS_SRC}"
            DESTINATION "${BIN_DIR}/lua_scripts")
        endif()
      endif()
    endif()
  endif()
endif()

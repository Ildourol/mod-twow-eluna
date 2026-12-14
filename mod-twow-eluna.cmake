if(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "DISCOVERY")
  if(NOT TARGET lualib AND NOT TARGET lualib_static)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/dep/lualib" "${CMAKE_BINARY_DIR}/dep/lualib")
  endif()
elseif(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "POST_TARGETS")
  if(TORTOISE_CURRENT_MODULE_LINKAGE STREQUAL "static")
    set(_ELUNA_TARGET modules)
  else()
    GetModuleProjectName("${TORTOISE_CURRENT_MODULE}" _ELUNA_TARGET)
  endif()

  if(TARGET ${_ELUNA_TARGET})
    if(TARGET lualib)
      if(NOT LUA_VERSION MATCHES "luajit")
        target_compile_definitions(lualib PRIVATE LUA_COMPAT_MODULE)
      endif()
      target_link_libraries(${_ELUNA_TARGET} PUBLIC lualib)
    elseif(TARGET lualib_static)
      if(NOT LUA_VERSION MATCHES "luajit")
        target_compile_definitions(lualib_static PRIVATE LUA_COMPAT_MODULE)
      endif()
      target_link_libraries(${_ELUNA_TARGET} PUBLIC lualib_static)
    endif()

    target_include_directories(${_ELUNA_TARGET}
      PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}/src"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/hooks"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods"
        "${CMAKE_CURRENT_LIST_DIR}/src/Eluna/methods/VMangos")

    file(GLOB_RECURSE _ELUNA_SOURCES CONFIGURE_DEPENDS
      "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
    set(_ELUNA_COMPILE_DEFINITIONS
      ENABLE_ELUNA
      ELUNA_EXPANSION=0
      ELUNA_VMANGOS
      ELUNA_USE_CUSTOM_METHODS)
    if((TARGET lualib OR TARGET lualib_static) AND NOT LUA_VERSION MATCHES "luajit")
      list(APPEND _ELUNA_COMPILE_DEFINITIONS LUA_COMPAT_MODULE)
    endif()
    set_property(SOURCE ${_ELUNA_SOURCES} APPEND PROPERTY
      COMPILE_DEFINITIONS ${_ELUNA_COMPILE_DEFINITIONS})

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

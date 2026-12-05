set(GAME_FACTORIES_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/GameFactories.h.in")

function(generate_game_factories game_dir output)
    if(CMAKE_SCRIPT_MODE_FILE)
        file(GLOB entries RELATIVE "${game_dir}" "${game_dir}/*/Entry.h")
    else()
        file(GLOB entries CONFIGURE_DEPENDS RELATIVE "${game_dir}" "${game_dir}/*/Entry.h")
    endif()

    list(LENGTH entries count)
    set(includes "")
    set(factories "")
    set(priority_defaults "")
    foreach(entry IN LISTS entries)
        get_filename_component(id "${entry}" DIRECTORY)
        if(NOT id MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
            message(FATAL_ERROR "Game folder '${id}' must be a C++ identifier (${entry})")
        endif()
        string(APPEND includes "#include \"${entry}\"\n")
        string(APPEND priority_defaults "namespace game_entry::${id} { using namespace toy::launcher_defaults; }\n")
        string(APPEND factories
            "        {\"${id}\", game_entry::${id}::DisplayName,\n"
            "         CreateGame<game_entry::${id}::Application>, game_entry::${id}::ListPriority},\n"
        )
    endforeach()

    configure_file("${GAME_FACTORIES_TEMPLATE}" "${output}" @ONLY)
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    generate_game_factories("${GAME_SOURCE_DIR}" "${GAME_FACTORIES_HEADER}")
endif()

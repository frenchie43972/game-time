find_package(Qt6 REQUIRED COMPONENTS Test)

# A minimal fake libretro core used to exercise the loader and session.
add_library(dummy_core SHARED dummy_core/dummy_core.c)
target_link_libraries(dummy_core PRIVATE libretro_api)
set_target_properties(dummy_core PROPERTIES PREFIX "" OUTPUT_NAME "dummy_libretro")

# Same core with retro_run left out, to check that incomplete cores are rejected.
add_library(incomplete_core SHARED dummy_core/dummy_core.c)
target_link_libraries(incomplete_core PRIVATE libretro_api)
target_compile_definitions(incomplete_core PRIVATE DUMMY_OMIT_RUN)
set_target_properties(incomplete_core PROPERTIES PREFIX "" OUTPUT_NAME "incomplete_libretro")

function(gametime_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test gametime_core)
    target_compile_definitions(${name} PRIVATE
        DUMMY_CORE_PATH="$<TARGET_FILE:dummy_core>"
        INCOMPLETE_CORE_PATH="$<TARGET_FILE:incomplete_core>")
    add_dependencies(${name} dummy_core incomplete_core)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
endfunction()

gametime_add_test(tst_libretrocore)
gametime_add_test(tst_emulationsession)
gametime_add_test(tst_library)
target_link_libraries(tst_library PRIVATE gametime_library)
gametime_add_test(tst_cheats)
target_link_libraries(tst_cheats PRIVATE gametime_cheats)
gametime_add_test(tst_rewind)
gametime_add_test(tst_input)
target_link_libraries(tst_input PRIVATE gametime_input)

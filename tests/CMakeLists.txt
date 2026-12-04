find_package(Qt6 REQUIRED COMPONENTS Test)

# A minimal fake libretro core used to exercise the loader.
add_library(dummy_core SHARED dummy_core/dummy_core.c)
target_link_libraries(dummy_core PRIVATE libretro_api)
set_target_properties(dummy_core PROPERTIES PREFIX "" OUTPUT_NAME "dummy_libretro")

# Same core with retro_run left out, to check that incomplete cores are rejected.
add_library(incomplete_core SHARED dummy_core/dummy_core.c)
target_link_libraries(incomplete_core PRIVATE libretro_api)
target_compile_definitions(incomplete_core PRIVATE DUMMY_OMIT_RUN)
set_target_properties(incomplete_core PROPERTIES PREFIX "" OUTPUT_NAME "incomplete_libretro")

qt_add_executable(tst_libretrocore tst_libretrocore.cpp)
target_link_libraries(tst_libretrocore PRIVATE Qt6::Test gametime_core)
target_compile_definitions(tst_libretrocore PRIVATE
    DUMMY_CORE_PATH="$<TARGET_FILE:dummy_core>"
    INCOMPLETE_CORE_PATH="$<TARGET_FILE:incomplete_core>")
add_dependencies(tst_libretrocore dummy_core incomplete_core)

add_test(NAME libretro_core COMMAND tst_libretrocore)
set_tests_properties(libretro_core PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")

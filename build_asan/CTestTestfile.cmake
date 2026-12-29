# CMake generated Testfile for 
# Source directory: /home/slinky/gta5_mod_menu
# Build directory: /home/slinky/gta5_mod_menu/build_asan
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(nova_tests "/home/slinky/gta5_mod_menu/build_asan/nova_tests")
set_tests_properties(nova_tests PROPERTIES  ENVIRONMENT "LSAN_OPTIONS=suppressions=/home/slinky/gta5_mod_menu/lsan.supp" WORKING_DIRECTORY "/home/slinky/gta5_mod_menu" _CMAKE_TEST_BUILD_DEPENDS "/home/slinky/gta5_mod_menu/build_asan/nova_tests" _BACKTRACE_TRIPLES "/home/slinky/gta5_mod_menu/CMakeLists.txt;182;add_test;/home/slinky/gta5_mod_menu/CMakeLists.txt;0;")

# C++ test placeholder (wired into CMake). Real tests added alongside features.
cmake_minimum_required(VERSION 3.24)

add_executable(towel_common_ui_smoke smoke.cpp)
target_link_libraries(towel_common_ui_smoke PRIVATE towel_common_ui Qt6::Widgets)
toweloffice_deploy_ffi(towel_common_ui_smoke)
add_test(NAME towel_common_ui_smoke COMMAND towel_common_ui_smoke)

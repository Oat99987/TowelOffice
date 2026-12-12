qt_add_executable(towel-launcher
  src/main.cpp
  src/launcher_window.cpp
)

target_include_directories(towel-launcher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(towel-launcher PRIVATE towel_common_ui Qt6::Widgets)
set_target_properties(towel-launcher PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-launcher RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-launcher)

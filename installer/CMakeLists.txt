qt_add_executable(towel-installer
  src/main.cpp
)

target_link_libraries(towel-installer PRIVATE towel_common_ui Qt6::Widgets Qt6::Network)
set_target_properties(towel-installer PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-installer RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-installer)

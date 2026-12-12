qt_add_executable(towel-desktop-publishing
  src/main.cpp
)

target_link_libraries(towel-desktop-publishing PRIVATE towel_common_ui Qt6::Widgets Qt6::PrintSupport)
set_target_properties(towel-desktop-publishing PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-desktop-publishing RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-desktop-publishing)

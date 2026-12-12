qt_add_executable(towel-database
  src/main.cpp
)

target_link_libraries(towel-database PRIVATE towel_common_ui Qt6::Widgets Qt6::PrintSupport)
set_target_properties(towel-database PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-database RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-database)

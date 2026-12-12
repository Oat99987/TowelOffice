qt_add_executable(towel-spreadsheet
  src/main.cpp
)

target_link_libraries(towel-spreadsheet PRIVATE towel_common_ui Qt6::Widgets Qt6::PrintSupport)
set_target_properties(towel-spreadsheet PROPERTIES WIN32_EXECUTABLE TRUE MACOSX_BUNDLE FALSE)
install(TARGETS towel-spreadsheet RUNTIME DESTINATION bin)
toweloffice_deploy_ffi(towel-spreadsheet)
